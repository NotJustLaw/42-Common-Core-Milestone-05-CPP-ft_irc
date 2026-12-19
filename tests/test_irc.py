#!/usr/bin/env python3

import pathlib
import json
import os
import signal
import socket
import subprocess
import sys
import threading
import time
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]
SERVER = ROOT / "ircserv"
PASSWORD = "test-password"


class IRCClient:
    def __init__(self, port):
        self.socket = socket.create_connection(("127.0.0.1", port), timeout=2)
        self.socket.settimeout(0.1)
        self.buffer = b""
        self.lines = []
        self.nickname = None

    def send(self, message):
        self.socket.sendall(message.encode("ascii"))

    def expect(self, text, timeout=2):
        deadline = time.monotonic() + timeout
        while True:
            for index, line in enumerate(self.lines):
                if text in line:
                    return self.lines.pop(index)

            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise AssertionError(
                    "Timed out waiting for {!r}; received: {}".format(
                        text, self.lines
                    )
                )

            self.socket.settimeout(min(0.1, remaining))
            try:
                chunk = self.socket.recv(4096)
            except socket.timeout:
                continue
            if not chunk:
                raise AssertionError(
                    "Connection closed while waiting for {!r}".format(text)
                )

            self.buffer += chunk
            while b"\r\n" in self.buffer:
                line, self.buffer = self.buffer.split(b"\r\n", 1)
                self.lines.append(line.decode("ascii", errors="replace"))

    def close(self):
        self.socket.close()


class IRCServerTests(unittest.TestCase):
    _next_identity = 0

    @classmethod
    def setUpClass(cls):
        if not SERVER.is_file():
            raise RuntimeError("Server executable missing; run `make` first")

        probe = socket.socket()
        probe.bind(("127.0.0.1", 0))
        cls.port = probe.getsockname()[1]
        probe.close()

        cls.process = subprocess.Popen(
            [str(SERVER), str(cls.port), PASSWORD],
            cwd=str(ROOT),
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            if cls.process.poll() is not None:
                raise RuntimeError("IRC server exited during startup")
            try:
                probe = socket.create_connection(
                    ("127.0.0.1", cls.port), timeout=0.2
                )
                probe.close()
                return
            except OSError:
                time.sleep(0.05)
        cls.process.terminate()
        cls.process.wait(timeout=2)
        raise RuntimeError("IRC server did not start listening")

    @classmethod
    def tearDownClass(cls):
        if cls.process.poll() is None:
            cls.process.terminate()
            try:
                cls.process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                cls.process.kill()
                cls.process.wait()

    def setUp(self):
        self.clients = []

    def tearDown(self):
        for client in self.clients:
            client.close()

    def new_client(self, register=True):
        client = IRCClient(self.port)
        self.clients.append(client)
        if register:
            IRCServerTests._next_identity += 1
            nickname = "u{}".format(IRCServerTests._next_identity)
            client.nickname = nickname
            client.send(
                "PASS {}\r\nNICK {}\r\nUSER {} 0 * :Test User\r\n".format(
                    PASSWORD, nickname, nickname
                )
            )
            client.expect(" 001 ")
        return client

    def new_channel(self):
        IRCServerTests._next_identity += 1
        return "#t{}".format(IRCServerTests._next_identity)

    def join(self, client, channel):
        client.send("JOIN {}\r\n".format(channel))
        client.expect(" 366 ")

    def sync(self, client):
        client.send("PING :sync\r\n")
        client.expect("PONG ircserv :sync")

    def test_cli_help_and_invalid_argument_feedback(self):
        help_process = subprocess.Popen(
            [str(SERVER), "--help"],
            cwd=str(ROOT),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        help_stdout, help_stderr = help_process.communicate(timeout=2)
        self.assertEqual(help_process.returncode, 0)
        self.assertIn(b"USAGE", help_stdout)
        self.assertEqual(help_stderr, b"")
        self.assertNotIn(b"\033", help_stdout + help_stderr)

        invalid_process = subprocess.Popen(
            [str(SERVER), "not-a-port", PASSWORD],
            cwd=str(ROOT),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        invalid_stdout, invalid_stderr = invalid_process.communicate(timeout=2)
        self.assertEqual(invalid_process.returncode, 1)
        self.assertIn(b"Port must be a decimal number", invalid_stderr)
        self.assertNotIn(b"\033", invalid_stdout + invalid_stderr)

        collision_process = subprocess.Popen(
            [str(SERVER), str(self.port), PASSWORD],
            cwd=str(ROOT),
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        collision_stdout, collision_stderr = collision_process.communicate(
            timeout=2
        )
        self.assertEqual(collision_process.returncode, 1)
        self.assertIn(b"bind failed", collision_stderr)
        self.assertNotIn(b"\033", collision_stdout + collision_stderr)

    def test_registration_gate_and_fragmented_input(self):
        client = self.new_client(register=False)
        channel = self.new_channel()
        client.send("JOIN {}\r\n".format(channel))
        client.expect(" 451 ")

        client.send("NI")
        client.send("CK slow\r\nUSER slow 0 * :Slow User\r\n")
        client.send("PASS {}\r\n".format(PASSWORD))
        client.expect(" 001 slow ")

    def test_private_message_nickname_broadcast_and_part(self):
        sender = self.new_client()
        recipient = self.new_client()
        channel = self.new_channel()
        self.join(sender, channel)
        self.join(recipient, channel)
        sender.expect(" JOIN :{}".format(channel))

        sender.send("PRIVMSG {} :queued delivery\r\n".format(recipient.nickname))
        recipient.expect("PRIVMSG {} :queued delivery".format(recipient.nickname))

        sender.send("NICK renamed\r\n")
        sender.expect(" NICK :renamed")
        recipient.expect(" NICK :renamed")

        recipient.send("PART {} :finished\r\n".format(channel))
        recipient.expect(" PART {} :finished".format(channel))
        sender.expect(" PART {} :finished".format(channel))

    def test_channel_permissions_invites_keys_and_modes(self):
        operator = self.new_client()
        member = self.new_client()
        invited = self.new_client()
        channel = self.new_channel()
        self.join(operator, channel)
        self.join(member, channel)
        operator.expect(" JOIN :{}".format(channel))

        for mode in ("b", "+b"):
            member.send("MODE {} {}\r\n".format(channel, mode))
            member.expect(" 368 ")

        operator.send("MODE {} +itlz 3\r\n".format(channel))
        operator.expect(" 472 ")
        operator.send("MODE {}\r\n".format(channel))
        modes = operator.expect(" 324 ")
        self.assertNotIn("+i", modes)
        self.assertNotIn("+t", modes)

        operator.send("MODE {} +it\r\n".format(channel))
        member.expect(" MODE {} +it".format(channel))
        member.send("TOPIC {} :not allowed\r\n".format(channel))
        member.expect(" 482 ")
        operator.send("TOPIC {} :project topic\r\n".format(channel))
        member.expect(" TOPIC {} :project topic".format(channel))

        member.send(
            "INVITE {} {}\r\n".format(invited.nickname, channel)
        )
        member.expect(" 482 ")

        operator.send("MODE {} +k swordfish\r\n".format(channel))
        member.expect(" MODE {} +k swordfish".format(channel))

        operator.send(
            "INVITE {} {}\r\n".format(invited.nickname, channel)
        )
        operator.expect(" 341 ")
        invited.expect(" INVITE ")
        invited.send("JOIN {}\r\n".format(channel))
        invited.expect(" 475 ")
        invited.send("JOIN {} swordfish\r\n".format(channel))
        invited.expect(" 366 ")

        limit_channel = self.new_channel()
        self.join(operator, limit_channel)
        operator.send("MODE {} +l 1\r\n".format(limit_channel))
        member.send("JOIN {}\r\n".format(limit_channel))
        member.expect(" 471 ")
        operator.send("MODE {} -l\r\n".format(limit_channel))
        member.send("JOIN {}\r\n".format(limit_channel))
        member.expect(" 366 ")

    def test_kick_and_operator_user_mode(self):
        operator = self.new_client()
        member = self.new_client()
        channel = self.new_channel()
        self.join(operator, channel)
        self.join(member, channel)
        operator.expect(" JOIN :{}".format(channel))

        operator.send(
            "MODE {} +o {}\r\n".format(channel, member.nickname)
        )
        member.expect(" MODE {} +o ".format(channel))
        operator.send(
            "KICK {} {} :test kick\r\n".format(
                channel, member.nickname
            )
        )
        member.expect(" KICK {} ".format(channel))

    def test_graceful_and_unexpected_disconnect_notifications(self):
        observer = self.new_client()
        graceful = self.new_client()
        channel = self.new_channel()
        self.join(observer, channel)
        self.join(graceful, channel)
        observer.expect(" JOIN :{}".format(channel))

        graceful.send("QUIT :leaving now\r\n")
        observer.expect("QUIT :leaving now")
        graceful.close()

        unexpected = self.new_client()
        self.join(unexpected, channel)
        observer.expect(" JOIN :{}".format(channel))
        unexpected.close()
        observer.expect("QUIT :Client Quit")

        observer.send("PING :still-alive\r\n")
        observer.expect("PONG ircserv :still-alive")

    def test_case_insensitive_names_and_channel_cleanup(self):
        owner = self.new_client()
        member = self.new_client()
        owner.send("NICK [Owner]\r\n")
        owner.expect(" NICK :[Owner]")
        member.send("NICK {OWNER}\r\n")
        member.expect(" 433 ")
        owner.send("NICK [OWNER]\r\n")
        owner.expect(" NICK :[OWNER]")
        member.send("PRIVMSG {owner} :case match\r\n")
        owner.expect("PRIVMSG [OWNER] :case match")

        channel = self.new_channel()
        self.join(owner, channel)
        self.join(member, channel.upper())
        names = member.expect(" 353 ")
        self.assertIn("@[OWNER]", names)
        member.send("PART {}\r\n".format(channel.upper()))
        owner.expect(" PART " + channel)
        owner.send("PART {}\r\n".format(channel.upper()))
        owner.expect(" PART " + channel)

        self.join(member, channel.upper())
        self.assertIn("@" + member.nickname, member.expect(" 353 "))
        self.join(owner, channel)
        member.send("KICK {} {{owner}} :cleanup\r\n".format(channel))
        owner.expect(" KICK ")
        member.send("PART {}\r\n".format(channel))
        member.expect(" PART ")
        self.join(owner, channel)
        self.assertIn("@[OWNER]", owner.expect(" 353 "))

    def test_invalid_channels_and_message_octets(self):
        client = self.new_client()
        for channel in ("#bad name", "#bad\a", "#bad:name", "#" + "x" * 200):
            client.send("JOIN :{}\r\n".format(channel))
            client.expect(" 403 ")

        for octet in ("\x00", "\r", "\n"):
            sender = self.new_client()
            self.sync(sender)
            sender.send("PRIVMSG {} :bad{}text\r\n".format(client.nickname, octet))
            sender.socket.settimeout(2)
            self.assertEqual(sender.socket.recv(4096), b"")
        self.sync(client)
        self.assertFalse(any(" PRIVMSG " in line for line in client.lines))

    def test_outgoing_line_limits_and_complete_names(self):
        channel = self.new_channel()
        members = []
        for _ in range(55):
            member = self.new_client()
            IRCServerTests._next_identity += 1
            nickname = "n{:08d}".format(IRCServerTests._next_identity)
            member.send("NICK {}\r\n".format(nickname))
            member.expect(" NICK :" + nickname)
            member.nickname = nickname
            self.join(member, channel)
            members.append(member)

        names = [line for line in members[-1].lines if " 353 " in line]
        self.assertGreater(len(names), 1)
        listed = set()
        for line in names:
            self.assertLessEqual(len(line.encode("ascii")) + 2, 512)
            listed.update(name.lstrip("@") for name in line.split(" :", 1)[1].split())
        self.assertEqual(listed, set(member.nickname for member in members))

        prefix = "PRIVMSG {} :".format(members[-1].nickname)
        members[0].send(prefix + "X" * (510 - len(prefix)) + "\r\n")
        message = members[-1].expect(" PRIVMSG ")
        self.assertEqual(len(message.encode("ascii")) + 2, 512)

    def test_part_and_quit_notifications_are_not_duplicated(self):
        sender, observer = self.new_client(), self.new_client()
        channel = self.new_channel()
        self.join(sender, channel)
        self.join(observer, channel)
        sender.send("PART {} :once\r\n".format(channel))
        sender.expect(" PART ")
        self.sync(sender)
        self.assertFalse(any(" PART " in line for line in sender.lines))
        self.join(sender, channel)
        other = self.new_channel()
        self.join(sender, other)
        self.join(observer, other)
        sender.send("QUIT :once\r\n")
        observer.expect(" QUIT :once")
        self.sync(observer)
        self.assertFalse(any(" QUIT :once" in line for line in observer.lines))

    def test_quit_stops_following_commands(self):
        sender, observer = self.new_client(), self.new_client()
        channel = self.new_channel()
        self.join(sender, channel)
        self.join(observer, channel)
        sender.send("QUIT :bye\r\nPRIVMSG {} :after-quit\r\n".format(observer.nickname))
        observer.expect(" QUIT :bye")
        self.sync(observer)
        self.assertFalse(any("after-quit" in line for line in observer.lines))

    def test_empty_privmsg_is_rejected(self):
        sender, recipient = self.new_client(), self.new_client()
        sender.send("PRIVMSG {} :\r\n".format(recipient.nickname))
        sender.expect(" 412 ")
        self.sync(recipient)
        self.assertFalse(any(" PRIVMSG " in line for line in recipient.lines))

    def exercise_paused_reader(self, use_channel, duplicate_target=False):
        observer = self.new_client()
        sender = self.new_client()
        channel = self.new_channel() if use_channel else "-"
        if use_channel:
            self.join(sender, channel)
        IRCServerTests._next_identity += 1
        nickname = "r{}".format(IRCServerTests._next_identity)
        count = int(os.environ.get("IRC_PAUSED_MESSAGES", "20000"))
        child = subprocess.Popen(
            [sys.executable, str(ROOT / "tests/paused_reader.py"),
             str(self.port), PASSWORD, nickname, channel, str(count),
             "2" if duplicate_target else "1"],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        errors = []
        target = channel if use_channel else nickname
        if duplicate_target:
            target = target + "," + target
        payload = "".join("PRIVMSG {} :seq-{}-{}\r\n".format(
            target, i, "x" * 430) for i in range(count))

        def flood():
            try:
                sender.socket.settimeout(45)
                sender.send(payload)
                self.sync(sender)
            except Exception as error:
                errors.append(error)

        worker = threading.Thread(target=flood, daemon=True)
        try:
            self.assertEqual(child.stdout.readline().strip(), "ready")
            os.kill(child.pid, signal.SIGSTOP)
            _, status = os.waitpid(child.pid, os.WUNTRACED)
            self.assertTrue(os.WIFSTOPPED(status))
            worker.start()
            time.sleep(0.3)
            self.assertTrue(worker.is_alive(), "Flood must exceed TCP buffering")
            for _ in range(3):
                self.sync(observer)
            probe = self.new_client()
            self.sync(probe)
            self.assertIsNone(self.process.poll())
            os.kill(child.pid, signal.SIGCONT)
            output, error = child.communicate(timeout=50)
            worker.join(timeout=5)
            self.assertEqual(child.returncode, 0, error)
            self.assertEqual(json.loads(output), {
                "received": count * (2 if duplicate_target else 1), "ordered": True})
            self.assertFalse(worker.is_alive())
            self.assertEqual(errors, [])
            self.sync(observer)
        finally:
            if child.poll() is None:
                os.kill(child.pid, signal.SIGCONT)
                child.kill()
            child.communicate()
            if worker.is_alive():
                sender.socket.shutdown(socket.SHUT_RDWR)
                worker.join(timeout=3)

    def test_paused_private_recipient_recovers_every_message(self):
        self.exercise_paused_reader(False)

    def test_paused_channel_recipient_recovers_every_message(self):
        self.exercise_paused_reader(True)

    def test_paused_multitarget_delivery_is_atomic(self):
        self.exercise_paused_reader(False, duplicate_target=True)


if __name__ == "__main__":
    unittest.main(verbosity=2)
