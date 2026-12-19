# IRC commands

## Purpose

This segment turns complete IRC lines into protocol behavior. It handles
registration, private and channel messages, membership changes, and channel
settings while leaving socket reads and writes to the server runtime.

## Files and responsibilities

- `CommandParser.cpp` tokenizes a line, normalizes the command name, enforces
  the registration gate, and dispatches supported commands.
- `Registration.cpp` validates nicknames and implements `PASS`, `NICK`, `USER`,
  `PING` requests and `PONG` replies, welcome replies, and nickname-change
  broadcasts.
- `Messaging.cpp` implements private and channel `PRIVMSG`, rejecting empty
  text and checking all recipient queues before delivery.
- `MembershipCommands.cpp` implements `JOIN`, `PART`, `KICK`, `INVITE`, and
  `QUIT`.
- `ChannelSettings.cpp` implements `TOPIC` and channel `MODE` options `i`, `t`,
  `k`, `o`, and `l`. It validates mode arguments before applying changes and
  answers Irssi's ban-list query with an empty list.
- `include/Server.hpp` declares the handler methods. The handlers are grouped
  into source files by responsibility, but are methods on the same `Server`
  class so they can work with shared server state.

## Execution flow

The runtime passes each complete line to `Server::processLine`. The parser
separates the command and arguments, preserves a trailing `:parameter`, and
rejects ordinary commands from unregistered clients. It calls the corresponding
handler, which checks its arguments and permissions, updates `Client` or
`Channel` state, and queues numeric replies or broadcasts through `sendTo`.
The runtime sends those queued replies later when the socket is writable.

## Connections and maintenance

Handlers depend on the server for client/channel lookup, reply queues and
broadcasting. `Client` and `Channel` hold the data being changed; their design
is documented in [`../state/README.md`](../state/README.md).

To add a command, add its declaration to `include/Server.hpp`, dispatch it in
`CommandParser.cpp`, and implement it in the source file whose responsibility
best matches the behavior. Return IRC numeric errors for invalid input instead
of silently ignoring it. Keep mode changes fully validated before mutating
channel state.
