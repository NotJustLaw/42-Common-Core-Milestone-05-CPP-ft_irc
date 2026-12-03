# Client and channel state

## Purpose

This segment stores the per-connection and per-channel data that IRC commands
read and update. It does not open sockets or send network data.

## Files and responsibilities

- `Client.cpp` implements `Client`, including nickname and user details,
  registration flags, input/output buffers, quit reason, and joined-channel
  names.
- `Channel.cpp` implements `Channel`, including its topic, key, modes, member
  file descriptors, operators, and outstanding invitations.
- `include/Client.hpp` and `include/Channel.hpp` declare the public operations
  for those state objects.

## Execution flow

The server creates a `Client` after accepting a connection and owns it until
that connection closes. Registration handlers fill in its identity and
registration state. Channel commands create `Channel` objects as users join,
update membership and modes, and remove empty channels. The server coordinates
these objects and frees them during cleanup.

## Connections and maintenance

Command handlers use these classes but do not own their lifetimes. The
relationship between state and command handling is described in
[`../commands/README.md`](../commands/README.md).

Keep both sides of membership consistent: joining or leaving a channel changes
the `Client` channel list and the `Channel` member list. Removing a member must
also remove their operator status. Invitations are stored by client socket
descriptor and must be cleared when that client disconnects.
