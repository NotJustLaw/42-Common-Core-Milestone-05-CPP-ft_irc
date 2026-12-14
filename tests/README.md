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
verify interoperability with Irssi, WeeChat, HexChat, or other full clients.

Add a test when a change introduces or fixes externally visible behavior. Use
unique nicknames and channel names, assert protocol replies rather than log
output, and ensure the test closes every client it opens.
