#!/usr/bin/env python3
"""Poll a Ducky device's readable settings and log every change. Sends read queries only.

Each query is a two-byte read command (for example "52 28"). The script asks all of them a few
times a second, prints each one's first value, then prints a line whenever a reply differs from
the last one, showing which bytes changed. It also logs button and wheel reports that reach the
computer on the mouse interface, so a shortcut the mouse swallows shows up as silence there.
Timestamps are Eastern time.

    watch.py [--seconds 900] [--every 0.25] [--log watch.log] [--query "52 28" ...]
"""

import argparse
import os
import select
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from listen import find_nodes, stamp  # noqa: E402

DEFAULT_QUERIES = [
    "52 00", "52 01", "52 10", "52 18", "52 19", "52 20", "52 21", "52 22", "52 28", "52 40",
    "52 f0", "12 01", "12 02", "12 22", "40 00", "40 20", "40 60", "40 61", "40 62", "40 63",
]


def trimmed(data):
    """Hex of the payload after the two echoed command bytes, without trailing zeros."""
    return data[2:].rstrip(b"\x00").hex(" ") or "(zeros)"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--id", default="3233:000b", help="vendor:product in hex")
    parser.add_argument("--interface", type=int, default=1)
    parser.add_argument("--mouse-interface", type=int, default=0, help="-1 to skip")
    parser.add_argument("--size", type=int, default=64)
    parser.add_argument("--seconds", type=float, default=900)
    parser.add_argument("--every", type=float, default=0.25, help="seconds between poll rounds")
    parser.add_argument("--log", default="watch.log")
    parser.add_argument("--query", action="append", help="read command; replaces the defaults")
    args = parser.parse_args()
    vendor, product = (int(part, 16) for part in args.id.split(":"))
    queries = [bytes.fromhex(q) for q in (args.query or DEFAULT_QUERIES)]

    nodes = find_nodes(vendor, product)
    if args.interface not in nodes:
        sys.exit(f"interface {args.interface} of {args.id} not found")
    fd = os.open(nodes[args.interface], os.O_RDWR | os.O_NONBLOCK)
    mouse_fd = None
    if args.mouse_interface in nodes:
        mouse_fd = os.open(nodes[args.mouse_interface], os.O_RDONLY | os.O_NONBLOCK)
    log = open(args.log, "a", buffering=1)

    def emit(text):
        line = f"{stamp()}  {text}"
        print(line, flush=True)
        log.write(line + "\n")

    def ask(query):
        while select.select([fd], [], [], 0)[0]:  # drop stale input
            os.read(fd, 4096)
        os.write(fd, b"\x00" + query.ljust(args.size, b"\x00"))
        deadline = time.monotonic() + 0.2
        while (remaining := deadline - time.monotonic()) > 0:
            if select.select([fd], [], [], remaining)[0]:
                data = os.read(fd, 4096)
                if data[:2] == query[:2] or data[:2] == b"\xff\xaa":
                    return data
        return None

    buttons_before = b"\x00\x00"

    def drain_mouse():
        nonlocal buttons_before
        while mouse_fd is not None and select.select([mouse_fd], [], [], 0)[0]:
            data = os.read(mouse_fd, 4096)
            if len(data) < 7:
                continue
            wheel = int.from_bytes(data[6:7], "little", signed=True)
            if data[0:2] == buttons_before and wheel == 0:
                continue
            buttons_before = data[0:2]
            held = [str(bit + 1) for bit in range(16) if int.from_bytes(data[0:2], "little") >> bit & 1]
            emit(f"mouse  buttons held [{' '.join(held) or 'none'}] wheel {wheel:+d}")

    last = {}
    deadline = time.monotonic() + args.seconds
    while time.monotonic() < deadline:
        for query in queries:
            try:
                reply = ask(query)
            except OSError as error:
                emit(f"stopped: {error}")
                return
            name = query.hex(" ")
            if reply is None:
                continue
            if query not in last:
                emit(f"{name}  start    {trimmed(reply)}")
            elif reply != last[query]:
                old = last[query]
                changes = ", ".join(
                    f"byte {i}: {old[i]:02x} -> {reply[i]:02x}"
                    for i in range(min(len(old), len(reply)))
                    if old[i] != reply[i]
                )
                emit(f"{name}  CHANGED  {changes}   now {trimmed(reply)}")
            last[query] = reply
            drain_mouse()
        pause_until = time.monotonic() + args.every
        while time.monotonic() < pause_until:
            drain_mouse()
            time.sleep(0.01)
    emit("done")


if __name__ == "__main__":
    main()
