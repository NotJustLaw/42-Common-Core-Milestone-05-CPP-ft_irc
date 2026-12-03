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

## Limitations and maintenance

These are focused socket integration checks, not a complete IRC conformance
suite. They do not measure throughput or slow-client behavior, and they do not
verify interoperability with Irssi, WeeChat, HexChat, or other full clients.

Add a test when a change introduces or fixes externally visible behavior. Use
unique nicknames and channel names, assert protocol replies rather than log
output, and ensure the test closes every client it opens.
