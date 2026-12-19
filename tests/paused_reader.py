#!/usr/bin/env python3
"""Child client that the integration tests suspend with SIGSTOP."""

import json
import socket
import sys

port, password, nickname, channel, count, repeats = sys.argv[1:]
repeats = int(repeats)
sock = socket.socket()
# Set this before connecting to negotiate a suitably small receive window.
sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
sock.settimeout(45)
sock.connect(("127.0.0.1", int(port)))
sock.sendall(("PASS {}\r\nNICK {}\r\nUSER reader 0 * :Paused reader\r\n"
              .format(password, nickname)).encode())
buffer = b""


def line():
    global buffer
    while b"\r\n" not in buffer:
        chunk = sock.recv(16384)
        if not chunk:
            raise RuntimeError("Recipient disconnected before all messages arrived")
        buffer += chunk
    result, buffer = buffer.split(b"\r\n", 1)
    return result.decode("ascii")


while " 376 " not in line():
    pass
if channel != "-":
    sock.sendall(("JOIN " + channel + "\r\n").encode())
    while " 366 " not in line():
        pass
print("ready", flush=True)
received = 0
while received < int(count) * repeats:
    message = line()
    if " PRIVMSG " not in message:
        continue
    body = message.split(" :", 1)[1]
    expected = "seq-{}-{}".format(received // repeats, "x" * 430)
    if body != expected:
        raise AssertionError((received, body[:60]))
    received += 1
sock.sendall(b"PING :resumed\r\n")
while "PONG ircserv :resumed" not in line():
    pass
print(json.dumps({"received": received, "ordered": True}), flush=True)
sock.close()
