# Socket tests

## Purpose and setup

`test_irc.py` is a small integration tester for the running IRC server. It uses
Python 3's standard library and connects to the server over loopback TCP; no
test framework or third-party package needs to be installed.

From the repository root, run:

```sh
make test
```

The Makefile builds `ircserv` first. The test class selects a temporary local
port, starts the server as a child process, and stops it when the tests finish.
The tests do not connect to external services.

## Coverage

The current tests exercise:

- command-line help, invalid-port feedback and port-conflict reporting;
- registration gating, `PASS` arriving last, and fragmented input;
- private message delivery, nickname broadcasts, and `PART`;
- operator permissions, invitations, topics, key and user-limit modes;
- `KICK`, graceful `QUIT`, unexpected disconnects, and server responsiveness.
- case-insensitive identities, channel cleanup, malformed input, outgoing line
  limits, complete split name lists, duplicate notifications, and slow readers.
- empty `PRIVMSG` rejection and the empty ban-list query used by Irssi;
- actual `SIGSTOP`/`SIGCONT` of a separate client process during private,
  channel and repeated-target floods: all messages must arrive in order,
  without loss or unintended duplication, after resuming the client. The
  sender must experience backpressure while unrelated clients and new
  connections still work.

The paused-client cases send 20,000 commands each by default (80,000 deliveries
across the three cases). To increase this workload:

```sh
IRC_PAUSED_MESSAGES=100000 make test
```

## Stress tests

For the extended protocol checks and reproducible load test on Linux, run:

```sh
make stress
```

This adds registration permutations, framing boundaries, permissions, long
prefixes and mode commands, configuration limits, 128 active users, 528,384
message deliveries, a spike to 640 connections, and 1,000 malformed connections
and TCP resets. It verifies message counts, order, duplicates, line lengths and
descriptor cleanup. Every run prints its seed, duration and server memory use.

Terminal output is in Spanish, with a description before each check and
`[OK]` or `[ERROR]` afterwards. The protocol suite has 25 checks, including
the three actual paused-client cases. Load stages cover startup, concurrent
connections, channel broadcasts, private messages, a connection spike,
malformed traffic and TCP resets, new connections after the flood, descriptor
cleanup and graceful shutdown. For example:

```text
Testeando conexiones: 128 clientes simultáneos...
  128 clientes registrados; todos responden a PING
  [OK]

Testeando mensajes privados entre todos los clientes...
  8,192 entregas privadas verificadas, una sola vez y en orden
  [OK]

RESUMEN: OK
```

The final summary reports delivered messages, peak connections, server RSS
and high-water memory, elapsed time, and descriptors remaining after closing
all clients. Memory readings are observations, not a memory-leak detector.
Failures include diagnostics and return a nonzero exit status, so `make stress`
also fails. Failed protocol checks cannot be hidden by a successful load run.
The load checks have connection, response and drain timeouts.

For a larger run or a different executable:

```sh
python3 tests/stress_irc.py --clients 512 --messages 8 --churn 3000
python3 tests/stress_irc.py --binary /tmp/ircserv-asan
```

`--skip-load` runs only protocol checks; `--skip-protocol` runs only load.
The load monitor uses Linux `/proc`. These tests use separate local server
processes and temporary ports; they do not stop an existing server.

## Limitations and maintenance

These are focused socket integration checks, not a complete IRC conformance
suite. They do not measure throughput, and they do not
verify every feature of Irssi, WeeChat, HexChat, or other full clients. They
use raw TCP clients and do not launch Irssi. Irssi remains the reference
client; its optional automatic `WHO` requests receive an unknown-command
reply because `WHO` is intentionally unsupported.

Add a test when a change introduces or fixes externally visible behavior. Use
unique nicknames and channel names, assert protocol replies rather than log
output, and ensure the test closes every client it opens.
