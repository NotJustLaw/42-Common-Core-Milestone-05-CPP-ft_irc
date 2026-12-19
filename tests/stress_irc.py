#!/usr/bin/env python3
"""Protocol edge cases and bounded, reproducible TCP stress tests."""

import argparse
import asyncio
import collections
import contextlib
import itertools
import os
import pathlib
import random
import select
import socket
import struct
import subprocess
import sys
import tempfile
import time
import traceback
import unittest

sys.dont_write_bytecode = True
import test_irc as base


TEST_DESCRIPTIONS = {
    "test_case_insensitive_names_and_channel_cleanup":
        "nombres sin distinguir mayúsculas y limpieza de canales",
    "test_channel_permissions_invites_keys_and_modes":
        "permisos, invitaciones, claves y límites de canales",
    "test_cli_help_and_invalid_argument_feedback":
        "arranque: ayuda, argumentos incorrectos y puerto ocupado",
    "test_empty_privmsg_is_rejected":
        "rechazo de mensajes privados vacíos (412)",
    "test_exact_input_limit_and_split_crlf":
        "límite de 512 bytes y comandos con CRLF fragmentado",
    "test_graceful_and_unexpected_disconnect_notifications":
        "desconexiones normales e inesperadas y avisos QUIT",
    "test_invalid_channels_and_message_octets":
        "canales inválidos y bytes malformados",
    "test_invitation_is_not_inherited_by_reused_connection":
        "limpieza de invitaciones al reutilizar una conexión",
    "test_kick_and_operator_user_mode":
        "KICK y asignación de operadores con +o/-o",
    "test_long_mode_preserves_other_connections":
        "MODE demasiado largo y respuesta de los demás clientes",
    "test_long_username_preserves_other_connections":
        "USER largo sin afectar las demás conexiones",
    "test_missing_parameters_and_invalid_nicknames":
        "parámetros incompletos, apodos inválidos y comandos desconocidos",
    "test_mode_query_includes_parameters":
        "consulta de MODE y ocultación de la clave a usuarios externos",
    "test_modes_restrictions_and_invitation_consumption":
        "modos +i/-i, +t/-t, +k/-k, +o/-o y uso de invitaciones",
    "test_outgoing_line_limits_and_complete_names":
        "respuestas de hasta 512 bytes y lista NAMES completa",
    "test_part_and_quit_notifications_are_not_duplicated":
        "avisos PART y QUIT sin duplicados",
    "test_password_must_fit_in_a_pass_command":
        "límite de longitud de la contraseña",
    "test_paused_channel_recipient_recovers_every_message":
        "cliente pausado: SIGSTOP, flood del canal y recuperación en orden",
    "test_paused_multitarget_delivery_is_atomic":
        "cliente pausado: destinatario repetido y entregas exactas",
    "test_paused_private_recipient_recovers_every_message":
        "cliente pausado: flood privado y recuperación de todos los mensajes",
    "test_port_zero_reports_the_assigned_port":
        "puerto automático y contraseña de longitud máxima válida",
    "test_private_message_nickname_broadcast_and_part":
        "mensajes privados, cambio de apodo y salida del canal",
    "test_quit_stops_following_commands":
        "QUIT: no ejecutar comandos posteriores al cierre",
    "test_registration_gate_and_fragmented_input":
        "registro obligatorio y recepción de comandos por partes",
    "test_registration_orders_and_wrong_password":
        "órdenes de PASS/NICK/USER y rechazo de contraseña incorrecta",
}


class ProgressResult(unittest.TextTestResult):
    """Keep unittest tracebacks while showing each check in plain language."""

    def __init__(self, total, *args):
        super().__init__(*args)
        self.total = total
        self.started = None

    def startTest(self, test):
        super().startTest(test)
        self.started = time.monotonic()
        name = getattr(test, "_testMethodName", str(test))
        description = TEST_DESCRIPTIONS.get(name, name.replace("_", " "))
        self.stream.writeln("[{}/{}] Testeando {}...".format(
            self.testsRun, self.total, description))
        self.stream.flush()

    def addSuccess(self, test):
        super().addSuccess(test)
        self.stream.writeln("  [OK] ({:.2f} s)".format(
            time.monotonic() - self.started))
        self.stream.flush()

    def addFailure(self, test, err):
        super().addFailure(test, err)
        self.stream.writeln("  [ERROR] {}".format(err[1]))
        self.stream.flush()

    def addError(self, test, err):
        super().addError(test, err)
        self.stream.writeln("  [ERROR] {}: {}".format(test, err[1]))
        self.stream.flush()

    def addSubTest(self, test, subtest, err):
        super().addSubTest(test, subtest, err)
        if err is not None:
            self.stream.writeln("  [ERROR] {}: {}".format(subtest, err[1]))
            self.stream.flush()

    def addSkip(self, test, reason):
        super().addSkip(test, reason)
        self.stream.writeln("  [OMITIDO] {}".format(reason))
        self.stream.flush()


@contextlib.contextmanager
def stage(description):
    print("\nTesteando {}...".format(description), flush=True)
    started = time.monotonic()
    try:
        yield
    except Exception as error:
        print("  [ERROR] {}: {}".format(
            description, str(error) or type(error).__name__), flush=True)
        raise
    else:
        print("  [OK] ({:.2f} s)".format(time.monotonic() - started), flush=True)


class ProtocolEdges(base.IRCServerTests):
    def test_registration_orders_and_wrong_password(self):
        for order in itertools.permutations(("PASS", "NICK", "USER")):
            client = self.new_client(register=False)
            base.IRCServerTests._next_identity += 1
            nickname = "e{}".format(base.IRCServerTests._next_identity)
            commands = {
                "PASS": "PASS " + base.PASSWORD,
                "NICK": "NICK " + nickname,
                "USER": "USER user 0 * :Example User",
            }
            for name in order:
                client.send(commands[name] + "\r\n")
            client.expect(" 001 " + nickname + " ")
        client = self.new_client(register=False)
        client.send("PASS wrong\r\nNICK wrongpass\r\nUSER user 0 * :User\r\n")
        client.expect(" 464 ")
        client.send("JOIN #forbidden\r\n")
        client.expect(" 451 ")
        client.send("PASS " + base.PASSWORD + "\r\n")
        client.expect(" 001 wrongpass ")

    def test_exact_input_limit_and_split_crlf(self):
        client = self.new_client()
        self.sync(client)
        client.send("PING :" + "x" * 504)
        client.send("\r")
        client.socket.settimeout(0.05)
        with self.assertRaises(socket.timeout):
            client.socket.recv(4096)
        client.send("\n")
        line = client.expect("PONG ircserv :")
        self.assertEqual(len(line.encode("ascii")) + 2, 512)
        client.send("y" * 511)
        client.socket.settimeout(2)
        self.assertEqual(client.socket.recv(4096), b"")

    def test_missing_parameters_and_invalid_nicknames(self):
        client = self.new_client()
        for command in ("JOIN", "PART", "KICK", "INVITE", "TOPIC", "MODE"):
            client.send(command + "\r\n")
            client.expect(" 461 ")
        client.send("PRIVMSG\r\nPRIVMSG nobody\r\nNICK\r\n")
        client.expect(" 411 ")
        client.expect(" 412 ")
        client.expect(" 431 ")
        for name in ("123", "0123456789", "bad@nick", "bad.nick"):
            client.send("NICK " + name + "\r\n")
            client.expect(" 432 ")
        client.send("UNKNOWNCOMMAND\r\n")
        client.expect(" 421 ")

    def test_modes_restrictions_and_invitation_consumption(self):
        operator, member, outsider = self.new_client(), self.new_client(), self.new_client()
        channel = self.new_channel()
        self.join(operator, channel)
        self.join(member, channel)
        for command in ("MODE {} +i", "KICK {} " + operator.nickname,
                        "INVITE " + outsider.nickname + " {}"):
            member.send(command.format(channel) + "\r\n")
            member.expect(" 482 ")
        operator.send("MODE {} +itk secret\r\n".format(channel))
        operator.expect(" MODE ")
        member.send("TOPIC {} :blocked\r\n".format(channel))
        member.expect(" 482 ")
        operator.send("MODE {} -t\r\n".format(channel))
        member.expect(" MODE {} -t".format(channel))
        member.send("TOPIC {} :allowed\r\n".format(channel))
        operator.expect(" TOPIC {} :allowed".format(channel))
        outsider.send("JOIN {} secret\r\n".format(channel))
        outsider.expect(" 473 ")
        operator.send("INVITE {} {}\r\n".format(outsider.nickname, channel))
        outsider.expect(" INVITE ")
        outsider.send("JOIN {} secret\r\n".format(channel))
        outsider.expect(" 366 ")
        outsider.send("PART {}\r\nJOIN {} secret\r\n".format(channel, channel))
        outsider.expect(" 473 ")
        operator.send("MODE {} +o {}\r\n".format(channel, member.nickname))
        member.expect(" MODE {} +o".format(channel))
        member.send("MODE {} -k secret\r\n".format(channel))
        member.expect(" MODE {} -k".format(channel))
        operator.send("MODE {} -o {}\r\n".format(channel, member.nickname))
        member.expect(" MODE {} -o".format(channel))
        member.send("MODE {} -i\r\n".format(channel))
        member.expect(" 482 ")

    def test_mode_query_includes_parameters(self):
        operator = self.new_client()
        channel = self.new_channel()
        self.join(operator, channel)
        operator.send("MODE {} +kl secret 3\r\n".format(channel))
        operator.expect(" MODE ")
        operator.send("MODE {}\r\n".format(channel))
        line = operator.expect(" 324 ")
        self.assertIn("+kl secret 3", line)
        outsider = self.new_client()
        outsider.send("MODE {}\r\n".format(channel))
        self.assertNotIn("secret", outsider.expect(" 324 "))

    def test_long_username_preserves_other_connections(self):
        observer = self.new_client()
        channel = self.new_channel()
        self.join(observer, channel)
        sender = self.new_client(register=False)
        command = "USER " + "x" * 498 + " 0 * :X\r\n"
        self.assertEqual(len(command), 512)
        sender.send("PASS {}\r\nNICK longuser\r\n".format(base.PASSWORD) + command)
        sender.expect(" 001 longuser ")
        self.join(sender, channel)
        self.sync(observer)

    def test_long_mode_preserves_other_connections(self):
        operator, observer = self.new_client(), self.new_client()
        channel = self.new_channel()
        self.join(operator, channel)
        self.join(observer, channel)
        command = "MODE {} {}\r\n".format(channel, "+i" * 245)
        self.assertLessEqual(len(command), 512)
        operator.send(command)
        self.sync(operator)
        self.sync(observer)
        self.assertTrue(any(" 461 " in line for line in operator.lines))
        operator.send("MODE {}\r\n".format(channel))
        self.assertNotIn("+i", operator.expect(" 324 "))

    def test_password_must_fit_in_a_pass_command(self):
        for length in (506, 512):
            with self.subTest(length=length):
                result = subprocess.run([str(base.SERVER), "0", "x" * length],
                    capture_output=True, timeout=2)
                self.assertEqual(result.returncode, 1)

    def test_port_zero_reports_the_assigned_port(self):
        password = "x" * 505
        process = subprocess.Popen([str(base.SERVER), "0", password],
                                   stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        try:
            self.assertTrue(select.select([process.stdout], [], [], 5)[0], "Startup timed out")
            line = process.stdout.readline().decode()
            port = int(line.split("port ", 1)[1].split(".", 1)[0])
            self.assertGreater(port, 0)
            client = base.IRCClient(port)
            try:
                client.send("PASS {}\r\nNICK boundary\r\nUSER user 0 * :User\r\n".format(password))
                client.expect(" 001 boundary ")
                client.send("PING :assigned-port\r\n")
                client.expect("PONG ircserv :assigned-port")
            finally:
                client.close()
        finally:
            process.terminate()
            process.communicate(timeout=5)

    def test_invitation_is_not_inherited_by_reused_connection(self):
        operator, invited = self.new_client(), self.new_client()
        channel = self.new_channel()
        self.join(operator, channel)
        operator.send("MODE {} +i\r\nINVITE {} {}\r\n".format(channel, invited.nickname, channel))
        invited.expect(" INVITE ")
        self.sync(invited)
        invited.send("QUIT :bye\r\n")
        invited.socket.settimeout(2)
        self.assertEqual(invited.socket.recv(4096), b"")
        replacement = self.new_client()
        replacement.send("JOIN {}\r\n".format(channel))
        replacement.expect(" 473 ")


def metrics(pid):
    result = {"fds": len(list(pathlib.Path("/proc/{}/fd".format(pid)).iterdir()))}
    for line in pathlib.Path("/proc/{}/status".format(pid)).read_text().splitlines():
        if line.startswith(("VmRSS:", "VmHWM:")):
            key, value, _ = line.split()
            result[key.rstrip(":") + "_MiB"] = round(int(value) / 1024, 2)
    return result


class Peer:
    def __init__(self, reader, writer, nickname):
        self.reader, self.writer, self.nickname = reader, writer, nickname
        self.messages = collections.Counter()
        self.next_sequences = {}
        self.errors = []
        self.waiters = {}
        self.registered = asyncio.Event()
        self.closing = False
        self.failure = None
        self.received_bytes = 0
        self.sequence = 0
        self.task = asyncio.create_task(self.read())

    async def read(self):
        try:
            while True:
                line = await self.reader.readuntil(b"\r\n")
                assert len(line) <= 512, (self.nickname, "oversized output", len(line))
                self.received_bytes += len(line)
                if b" PRIVMSG " in line:
                    body = line.split(b" :", 1)[1][:-2].decode("ascii")
                    kind, source, sequence = body.split(":")
                    key = (kind, source)
                    assert int(sequence) == self.next_sequences.get(key, 0), (self.nickname, "out-of-order message", body)
                    self.next_sequences[key] = int(sequence) + 1
                    self.messages[key] += 1
                elif line.startswith(b"PONG ircserv :"):
                    token = line.split(b" :", 1)[1][:-2].decode()
                    future = self.waiters.pop(token, None)
                    if future is not None and not future.done():
                        future.set_result(None)
                else:
                    fields = line.split(b" ", 3)
                    if len(fields) > 1 and fields[1] == b"001":
                        self.registered.set()
                    if len(fields) > 1 and fields[1].isdigit() and int(fields[1]) >= 400:
                        self.errors.append(line.decode(errors="replace").strip())
        except asyncio.IncompleteReadError:
            if not self.closing:
                self.failure = "unexpected EOF"
        except Exception as error:
            self.failure = repr(error)
        finally:
            if self.failure:
                for future in self.waiters.values():
                    if not future.done():
                        future.set_exception(AssertionError(self.failure))

    async def send(self, command):
        assert self.failure is None, (self.nickname, self.failure)
        self.writer.write(command.encode("ascii"))
        await asyncio.wait_for(self.writer.drain(), 15)

    async def sync(self):
        self.sequence += 1
        token = self.nickname + "-" + str(self.sequence)
        future = asyncio.get_running_loop().create_future()
        self.waiters[token] = future
        await self.send("PING :" + token + "\r\n")
        await asyncio.wait_for(future, 15)

    async def close(self):
        self.closing = True
        self.writer.close()
        with contextlib.suppress(Exception):
            await asyncio.wait_for(self.writer.wait_closed(), 2)
        with contextlib.suppress(Exception):
            await asyncio.wait_for(self.task, 2)


async def connect_peer(port, index):
    reader, writer = await asyncio.wait_for(
        asyncio.open_connection("127.0.0.1", port), 15)
    peer = Peer(reader, writer, "s{:07d}".format(index))
    await peer.send("PASS {}\r\nNICK {}\r\nUSER user 0 * :Stress User\r\n".format(base.PASSWORD, peer.nickname))
    await asyncio.wait_for(peer.registered.wait(), 15)
    return peer


async def wait_fd_count(process, maximum, observer=None):
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        if observer is not None:
            await observer.sync()
        if metrics(process.pid)["fds"] <= maximum:
            return
        await asyncio.sleep(0.02)
    raise AssertionError("Descriptors not released: {} > {}".format(metrics(process.pid), maximum))


async def load(options):
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        port = probe.getsockname()[1]
    with tempfile.TemporaryFile() as logs:
        process = subprocess.Popen(
            [str(base.SERVER), str(port), base.PASSWORD], stdout=logs, stderr=logs)
        peers = []
        started = time.monotonic()
        report = {}
        try:
            with stage("arranque del servidor en un puerto temporal"):
                for _ in range(100):
                    try:
                        reader, writer = await asyncio.wait_for(
                            asyncio.open_connection("127.0.0.1", port), 1)
                        writer.close()
                        await writer.wait_closed()
                        break
                    except OSError:
                        assert process.poll() is None, "Server exited during startup"
                        await asyncio.sleep(0.05)
                else:
                    raise AssertionError("Server did not start")

            with stage("conexiones: {} clientes simultáneos".format(options.clients)):
                peers = await asyncio.gather(*(
                    connect_peer(port, i) for i in range(options.clients)))
                await asyncio.gather(*(peer.sync() for peer in peers))
                baseline = metrics(process.pid)["fds"]
                print("  {} clientes registrados; todos responden a PING".format(
                    len(peers)), flush=True)

            with stage("canales: JOIN y difusión a todos los miembros"):
                await asyncio.gather(*(peer.send("JOIN #stress\r\n") for peer in peers))
                await asyncio.gather(*(peer.sync() for peer in peers))
                for sequence in range(options.messages):
                    await asyncio.gather(*(peer.send(
                        "PRIVMSG #stress :C:{}:{}\r\n".format(i, sequence))
                        for i, peer in enumerate(peers)))
                    await asyncio.gather(*(peer.sync() for peer in peers))
                await asyncio.gather(*(peer.sync() for peer in peers))
                for i, peer in enumerate(peers):
                    expected = collections.Counter({("C", str(source)): options.messages
                        for source in range(len(peers)) if source != i})
                    assert peer.messages == expected, (
                        peer.nickname, "missing, duplicate or unexpected channel deliveries",
                        sum(peer.messages.values()), sum(expected.values()))
                channel_deliveries = len(peers) * (len(peers) - 1) * options.messages
                print("  {:,} entregas verificadas: en orden, sin pérdidas, duplicados ni eco al emisor".format(
                    channel_deliveries), flush=True)

            with stage("mensajes privados entre todos los clientes"):
                private_count = 64
                await asyncio.gather(*(peer.send("".join(
                    "PRIVMSG {} :P:{}:{}\r\n".format(
                        peers[(i + 1) % len(peers)].nickname, i, sequence)
                    for sequence in range(private_count))) for i, peer in enumerate(peers)))
                await asyncio.gather(*(peer.sync() for peer in peers))
                await asyncio.gather(*(peer.sync() for peer in peers))
                for i, peer in enumerate(peers):
                    private = {key: count for key, count in peer.messages.items() if key[0] == "P"}
                    expected = {("P", str((i - 1) % len(peers))): private_count}
                    assert private == expected, (peer.nickname, "incorrect private delivery")
                    assert not peer.errors and peer.failure is None, (
                        peer.nickname, peer.errors, peer.failure)
                print("  {:,} entregas privadas verificadas, una sola vez y en orden".format(
                    len(peers) * private_count), flush=True)

            with stage("pico de conexiones: 512 conexiones adicionales"):
                spike = await asyncio.wait_for(asyncio.gather(*(
                    asyncio.open_connection("127.0.0.1", port) for _ in range(512))), 30)
                try:
                    for _, writer in spike:
                        writer.write(b"PING :spike\r\n")
                    responses = await asyncio.wait_for(asyncio.gather(*(
                        reader.readuntil(b"\r\n") for reader, _ in spike)), 30)
                    assert all(response == b"PONG ircserv :spike\r\n" for response in responses)
                    report["peak_connections"] = len(peers) + len(spike)
                finally:
                    for _, writer in spike:
                        writer.close()
                    await asyncio.gather(*(
                        writer.wait_closed() for _, writer in spike), return_exceptions=True)
                await wait_fd_count(process, baseline, peers[0])
                print("  {} conexiones simultáneas respondieron; descriptores liberados".format(
                    report["peak_connections"]), flush=True)

            with stage("datos malformados y cierres abruptos: {} conexiones".format(options.churn)):
                generator = random.Random(options.seed)
                for offset in range(0, options.churn, 50):
                    connections = await asyncio.wait_for(asyncio.gather(*(
                        asyncio.open_connection("127.0.0.1", port)
                        for _ in range(min(50, options.churn - offset)))), 15)
                    for _, writer in connections:
                        payload = bytes(generator.randrange(256)
                            for _ in range(generator.randrange(1, 1500)))
                        writer.write(payload + b"\r\n")
                        raw = writer.get_extra_info("socket")
                        raw.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
                        writer.transport.abort()
                    await asyncio.gather(*(
                        writer.wait_closed() for _, writer in connections), return_exceptions=True)
                    await peers[0].sync()
                await wait_fd_count(process, baseline, peers[0])
                print("  Servidor operativo; descriptores de las conexiones cerradas liberados", flush=True)

            with stage("respuesta y nuevas conexiones después del flood"):
                await asyncio.gather(*(peer.sync() for peer in peers))
                assert all(not peer.errors and peer.failure is None for peer in peers)
                newcomer = await connect_peer(port, options.clients)
                try:
                    await newcomer.sync()
                finally:
                    await newcomer.close()
                await wait_fd_count(process, baseline, peers[0])
                report.update(metrics(process.pid))
                report.update(clients=len(peers), channel_deliveries=channel_deliveries,
                              private_deliveries=len(peers) * private_count,
                              malformed_connections=options.churn,
                              received_MiB=round(sum(peer.received_bytes for peer in peers) / 1024 ** 2, 2),
                              seed=options.seed)

            with stage("limpieza: cerrar todos los clientes y comprobar descriptores"):
                await asyncio.gather(*(peer.close() for peer in peers))
                expected_fds = baseline - len(peers)
                await wait_fd_count(process, expected_fds)
                report["fds_after_cleanup"] = metrics(process.pid)["fds"]
                report["fds_baseline"] = expected_fds
                print("  Descriptores al terminar: {} (base sin clientes: {})".format(
                    report["fds_after_cleanup"], expected_fds), flush=True)
        finally:
            await asyncio.gather(*(peer.close() for peer in peers), return_exceptions=True)
            with stage("apagado limpio del servidor con SIGTERM"):
                if process.poll() is None:
                    process.terminate()
                try:
                    process.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
                    raise AssertionError("Server did not stop after SIGTERM")
                logs.seek(0)
                output = logs.read().decode(errors="replace")
                assert process.returncode == 0, (process.returncode, output[-5000:])
        report["elapsed_seconds"] = round(time.monotonic() - started, 2)
        return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=pathlib.Path, default=base.SERVER)
    parser.add_argument("--clients", type=int, default=128)
    parser.add_argument("--messages", type=int, default=32)
    parser.add_argument("--churn", type=int, default=1000)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--skip-protocol", action="store_true")
    parser.add_argument("--skip-load", action="store_true")
    options = parser.parse_args()
    if not 2 <= options.clients <= 512 or options.messages < 1 or options.churn < 0:
        parser.error("Use 2-512 clients, positive messages and nonnegative churn")
    if options.skip_protocol and options.skip_load:
        parser.error("No se pueden omitir todas las pruebas")
    base.SERVER = options.binary.resolve()
    if not base.SERVER.is_file() or not os.access(base.SERVER, os.X_OK):
        parser.error("No se encuentra un ejecutable válido: {}".format(base.SERVER))

    print("STRESS TEST IRC", flush=True)
    print("Ejecutable: {}".format(base.SERVER), flush=True)
    print("Configuración: {} clientes | {} mensajes de canal por cliente | {} cierres abruptos | semilla {}".format(
        options.clients, options.messages, options.churn, options.seed), flush=True)
    started = time.monotonic()
    result = None
    report = None
    success = True
    if not options.skip_protocol:
        suite = unittest.defaultTestLoader.loadTestsFromTestCase(ProtocolEdges)
        total = suite.countTestCases()
        print("\nPRUEBAS DE PROTOCOLO: {} comprobaciones".format(total), flush=True)
        print("Cliente pausado: {} comandos por caso (privado, canal y destinatario repetido)".format(
            os.environ.get("IRC_PAUSED_MESSAGES", "20000")), flush=True)
        runner = unittest.TextTestRunner(stream=sys.stdout, verbosity=0,
            resultclass=lambda *args: ProgressResult(total, *args))
        result = runner.run(suite)
        success = result.wasSuccessful()
    if not options.skip_load:
        print("\nPRUEBAS DE CARGA CONCURRENTE", flush=True)
        try:
            report = asyncio.run(load(options))
        except Exception:
            success = False
            traceback.print_exc(file=sys.stdout)

    print("\nRESUMEN: {}".format("OK" if success else "ERROR"), flush=True)
    if result is not None:
        print("  Protocolo: {} pruebas ejecutadas, {} fallos, {} errores, {} omitidas".format(
            result.testsRun, len(result.failures), len(result.errors), len(result.skipped)), flush=True)
    if report is not None:
        print("  Conexiones: {} clientes activos; pico de {} conexiones".format(
            report["clients"], report["peak_connections"]), flush=True)
        print("  Mensajes verificados: {:,} de canal + {:,} privados".format(
            report["channel_deliveries"], report["private_deliveries"]), flush=True)
        print("  Descriptores al finalizar: {} (esperados: {})".format(
            report["fds_after_cleanup"], report["fds_baseline"]), flush=True)
        print("  Memoria del servidor: {:.2f} MiB RSS; máximo {:.2f} MiB".format(
            report["VmRSS_MiB"], report["VmHWM_MiB"]), flush=True)
        print("  Datos recibidos: {:.2f} MiB; carga: {:.2f} s".format(
            report["received_MiB"], report["elapsed_seconds"]), flush=True)
    elif not options.skip_load:
        print("  Carga: ERROR (ver el detalle de la etapa que falló)", flush=True)
    print("  Duración total: {:.2f} s".format(time.monotonic() - started), flush=True)
    return 0 if success else 1


if __name__ == "__main__":
    raise SystemExit(main())
