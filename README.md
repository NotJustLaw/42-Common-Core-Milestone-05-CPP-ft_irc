_This project has been created as part of the 42 curriculum by miovu and skuhlcke._

# ft_irc

## Overview

`ft_irc` is a small Internet Relay Chat (IRC) server written in C++98. IRC
clients connect to it over TCP, register with a password and nickname, then
exchange private messages or talk in channels.

The server uses non-blocking sockets and one `poll()` loop to handle multiple
clients in a single process. It does not create a process or thread for each
connection.

## Features

- Password, nickname and user registration (`PASS`, `NICK`, `USER`).
- Client keep-alive requests (`PING`) receive `PONG` replies.
- Channel membership and messages (`JOIN`, `PART`, `PRIVMSG`).
- Channel administration (`KICK`, `INVITE`, `TOPIC`).
- Channel modes: invite-only (`i`), operator-only topic (`t`), key (`k`),
  operator assignment (`o`) and user limit (`l`).
- Graceful and unexpected client disconnect handling.
- Queued, non-blocking output for clients.
- Output queues are limited to 64 KiB per client. `PRIVMSG` waits for space
  before delivery: a slow reader pauses its message producers until it drains.
  Other connections remain responsive. Outgoing lines fit within 512 bytes,
  including CRLF. Unbounded control-reply floods still trigger disconnection.
- Usernames are stored with at most 32 bytes to bound generated message prefixes.

This server implements the commands listed above. It does not currently
implement every command or capability used by modern IRC clients, such as
`CAP`, `WHO`, `LIST` or user modes. Irssi 1.4.5 is the reference client; connect
without TLS or capability negotiation (`/connect -notls -nocap ...`). Its
optional automatic `MODE <nickname> +i` request can report `403 No such channel`;
registration and messaging still work. Automatic `WHO` queries receive an
unknown-command reply.

## Technology and prerequisites

- C++ compiler with C++98 support.
- `make`.
- POSIX sockets and `poll()` (tested on Linux).
- Python 3 for the automated socket tests. The tests use only the standard
  library; no Python packages need to be installed.

## Build and run

Build from the repository root:

```sh
make
```

See the command-line options:

```sh
./ircserv --help
```

Start the server with a port and password:

```sh
./ircserv 6667 mypassword
```

The server listens on all network interfaces. Connect an IRC client to
`127.0.0.1:6667` and use `mypassword` as the server password. For a basic
terminal connection, use:

```sh
nc -C 127.0.0.1 6667
```

Press `Ctrl+C` to stop the server. Startup and shutdown status is printed as
plain text, without terminal detection or ANSI color codes.

## Configuration

The only required configuration is passed as command-line arguments:

| Argument | Meaning |
| --- | --- |
| `port` | TCP port from 0 to 65535; 0 selects an available port, printed at startup |
| `password` | Non-empty password with no whitespace, up to 505 bytes to fit a `PASS` line |

There are no configuration files or environment variables for server behavior.

## Tests

Build and run the local socket tests with:

```sh
make test
```

The test runner starts the server on a temporary local port, exercises
registration, messaging, channel commands and disconnect handling, then stops
the server. See [tests/README.md](tests/README.md) for coverage and limitations.

Run the extended protocol checks and concurrent load test on Linux with:

```sh
make stress
```

## Project structure

```text
.
├── docs/
│   ├── bircd.tar.gz      Reference material
│   └── ft_irc.pdf        Project subject
├── include/
│   ├── Channel.hpp       Channel state interface
│   ├── Client.hpp        Client state interface
│   ├── IRC.hpp           Startup credentials
│   ├── Parsing.hpp       Command-line parser interface
│   ├── Server.hpp        Server and command-handler interface
│   └── Terminal.hpp      Plain-text status formatting
├── src/
│   ├── commands/
│   │   ├── ChannelSettings.cpp
│   │   ├── CommandParser.cpp
│   │   ├── MembershipCommands.cpp
│   │   ├── Messaging.cpp
│   │   ├── Registration.cpp
│   │   └── README.md
│   ├── server/
│   │   ├── Server.cpp
│   │   ├── ServerUtils.cpp
│   │   └── README.md
│   ├── state/
│   │   ├── Channel.cpp
│   │   ├── Client.cpp
│   │   └── README.md
│   ├── main.cpp          Program entry point
│   └── Parsing.cpp       Command-line validation
├── tests/
│   ├── test_irc.py       Python socket integration tests
│   ├── stress_irc.py     Extended protocol and concurrent load tests
│   └── README.md
├── Makefile              Build, clean and test targets
└── README.md             Project and architecture guide
```

The command, server and state folders have their own guides:

- [Server internals](src/server/README.md)
- [IRC commands](src/commands/README.md)
- [Client and channel state](src/state/README.md)
- [Test runner](tests/README.md)

## Architecture and execution flow

```mermaid
flowchart TD
    A[main.cpp] --> B[Parsing]
    B --> C[Server::start]
    C --> D[Non-blocking listener]
    D --> E[poll event loop]
    E --> F[Read and frame IRC lines]
    F --> G[Command parser and registration gate]
    G --> H[Command handlers]
    H --> I[Client and Channel state]
    H --> J[Per-client output queue]
    J --> K[poll enables POLLOUT]
    K --> L[Write queued replies to clients]
```

1. `main.cpp` handles `--help` and asks `Parsing` to validate the port and
   password.
2. `Server::start` creates a listening TCP socket and makes it non-blocking.
3. `Server::run` waits for socket readiness with `poll()`. New clients are
   accepted and registered as connections.
4. Incoming bytes are buffered until complete CRLF-terminated IRC commands are
   available.
5. The command parser checks registration requirements and calls the matching
   handler.
6. Handlers read or update `Client` and `Channel` objects, then queue protocol
   replies for the appropriate clients.
7. The event loop enables `POLLOUT` for clients with queued data and sends it
   when their sockets are writable.

`Server` owns the connection and channel collections. Command handlers are
implemented in separate source files but share that server state through the
private methods declared in `include/Server.hpp`. The state classes do not own
sockets; the server controls their lifetime.

## Troubleshooting

- **`make` fails:** check that a C++98-capable compiler and `make` are installed.
- **`Address already in use`:** choose another port or stop the other service
  using that port.
- **The client is not registered:** send the server password with `PASS`, then
  send `NICK` and `USER`. All three are needed before normal commands work.
- **A channel refuses a join:** check whether it requires an invitation, a key,
  or has reached its user limit.
- **A modern IRC client cannot connect:** it may expect commands not currently
  implemented by this server. Use the supported command list above or test with
  a simpler client such as `nc`.

## Resources

- [RFC 1459: Internet Relay Chat Protocol](https://www.rfc-editor.org/rfc/rfc1459)
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/)
- [poll(2) Linux manual page](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Irssi new-user guide](https://irssi.org/New-users/)

AI assistance was used to explain networking and IRC concepts, review the
project structure, help implement and reorganize server code, and suggest
socket-level checks. Generated suggestions were compiled and exercised with
automated socket tests; project contributors are responsible for understanding
and validating all submitted code.
