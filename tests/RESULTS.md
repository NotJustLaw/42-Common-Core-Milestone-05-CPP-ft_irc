# Validation results — 2026-12-19, after removing WHO

## Current implementation

`WHO` was removed from command dispatch, server/client declarations, client
state, the event loop, the build and the protocol tests. `Queries.cpp` and its
object file were deleted. A registered client's `WHO` request now receives the
normal `421 Unknown command` reply; a following PING still works.

The empty-PRIVMSG fix, bounded message backpressure, operator commands, empty
ban-list query and reliable shutdown remain in place.

## Stress-test output

`make stress` now describes each check in Spanish before executing it, then
prints `[OK]` or `[ERROR]`. Its 25 protocol checks include registration,
fragmented input, invalid arguments, channel permissions and modes,
disconnects, empty messages and actual paused-client recovery.

Load stages show concurrent connections, channel broadcasts, private
messages, a connection spike, malformed traffic and TCP resets, recovery and
new connections after the flood, closing all clients, descriptor cleanup and
shutdown. The summary shows actual verified deliveries, peak connections,
server RSS/high-water memory, elapsed time and remaining descriptors.

## Results

All final checks below passed on Linux. Counts refer to received messages,
checked for order and unintended duplication, not just sends.

| Check | Result |
| --- | --- |
| Build | C++98, `-Wall -Wextra -Werror`, no errors |
| `make stress` protocol checks | 25/25, zero failures, errors or skipped tests |
| Default load | 128 active clients; 520,192 channel and 8,192 private deliveries; peak 640 connections; 1,000 malformed connections/resets |
| Default load memory | 4.88 MiB RSS/high-water mark; total test duration 4.53 seconds |
| Larger load | 512 clients; 8,372,224 channel and 32,768 private deliveries; peak 1,024 connections; 3,000 malformed connections/resets |
| Larger load memory | 17.86 MiB RSS/high-water mark; 14.04 seconds, seed 42 |
| Descriptor cleanup | Both loads returned to 4 descriptors after all clients closed, matching the baseline without clients |
| Paused-client recovery | Three real SIGSTOP/SIGCONT cases: 20,000 commands per case; 80,000 deliveries recovered across private, channel and repeated-target cases |
| AddressSanitizer + UndefinedBehaviorSanitizer | 25/25 protocol tests; 256 clients; 2,088,960 channel and 16,384 private deliveries; 2,000 resets; no diagnostics |
| Valgrind Memcheck | 25/25 protocol tests; all 7 server processes reported zero errors and zero heap bytes at exit; no socket descriptors left open |
| Failure reporting | A failing server produces `RESUMEN: ERROR` and exit code 1; a deliberately failed protocol test remains ERROR even when the subsequent load passes |
| Invalid test selection | Skipping both protocol and load is rejected with exit code 2 |
| WHO removal smoke check | Registered client received 421; subsequent PING received PONG |

The paused-client tests confirm that the child is stopped before flooding.
They require the producer to remain blocked, then check unrelated PINGs and
new registrations before resuming the child. After resuming, they verify
every numbered delivery and the producer's eventual PONG.

RSS excludes kernel TCP buffers and memory belonging to the Python test
processes. RSS readings alone do not prove absence of memory leaks; Valgrind
and the sanitizers provide separate checks.

## Reproduce

```sh
make stress
python3 tests/stress_irc.py --clients 512 --messages 32 --churn 3000
IRC_PAUSED_MESSAGES=100000 make stress
```

For a separate sanitizer executable without replacing the normal build:

```sh
c++ -Wall -Wextra -Werror -std=c++98 -g -O1 \
    -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie \
    -Iinclude src/*.cpp src/server/*.cpp src/state/*.cpp src/commands/*.cpp \
    -o /tmp/ircserv-asan
python3 tests/stress_irc.py --binary /tmp/ircserv-asan \
    --clients 256 --messages 32 --churn 2000
```

For Valgrind, pass an executable wrapper through `--binary` with `--skip-load`.
The run used `--leak-check=full --show-leak-kinds=all
--errors-for-leak-kinds=all --track-fds=yes --error-exitcode=99` and one log per
PID. Logs and temporary scripts from this session are in
`/tmp/ft-irc-no-who-2gkoy0ii/`.

These checks cover the tested workloads, not complete IRC conformance or a
guaranteed evaluation grade. Irssi remains the reference client; optional
WHO and user-mode requests can produce warnings. The TCP suite does not
launch Irssi. Backpressure protects PRIVMSG delivery; an unbounded flood of
control replies can still trigger the existing 64 KiB safety disconnect.
