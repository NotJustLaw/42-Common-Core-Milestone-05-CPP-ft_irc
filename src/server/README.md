# Server runtime

## Purpose

The server runtime owns TCP connections, channel objects and the event loop.
It accepts non-blocking client sockets, receives commands, and delivers queued
replies without creating a thread or process for each client.

## Files and responsibilities

- `Server.cpp` defines `Server`, socket setup, the `poll()` loop, client input
  and output, line framing, signal handling, and disconnect cleanup.
- `ServerUtils.cpp` contains shared operations such as queueing a response,
  looking up clients and channels, building client prefixes, and broadcasting
  to channel members.
- `include/Server.hpp` declares server state and the methods implemented across
  the server and command source files.
- `include/Terminal.hpp` keeps startup and shutdown labels in plain text.

## Execution flow

`main.cpp` validates startup arguments, constructs `Server`, and calls
`Server::start`. The server installs signal handlers, creates a non-blocking
listener and enters `Server::run`. The loop waits for readiness with `poll`,
accepts new sockets, reads available bytes, processes complete IRC lines, and
writes queued output when a client socket is writable.

Client input is buffered until CRLF. Output is buffered per client; the poll
event list includes `POLLOUT` only while that output buffer has data. A
`PRIVMSG` that cannot fit a recipient's bounded output queue stays in the
sender's input buffer; `POLLIN` is disabled for that sender until there is room.
Every recipient is checked before any delivery, including repeated targets.
Unbounded control-reply floods still cause disconnection. On disconnect,
the server notifies other channel members and removes the client's
channel memberships and invitations.

Buffered commands resume without waiting for another socket read. Poll
interests are refreshed after all resumed commands, since a command can queue
output for an earlier connection. The single `poll()` has a one-second timeout
so a stop signal received immediately before the wait cannot strand shutdown.

## Connections and maintenance

The runtime owns `Client` and `Channel` objects; see
[`../state/README.md`](../state/README.md). It delegates IRC semantics to
[`../commands/README.md`](../commands/README.md). Command handlers use the
server's private helpers to find state and queue protocol replies.

When changing socket handling, preserve non-blocking behavior and keep poll
interests synchronized with each output buffer. When changing disconnect
cleanup, update both the channel membership and the client's channel list.
Runtime failures are raised as exceptions and reported by `main.cpp`.
