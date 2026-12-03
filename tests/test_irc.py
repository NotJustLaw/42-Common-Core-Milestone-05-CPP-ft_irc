#!/usr/bin/env python3

import pathlib
import socket
import subprocess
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


if __name__ == "__main__":
    unittest.main(verbosity=2)
