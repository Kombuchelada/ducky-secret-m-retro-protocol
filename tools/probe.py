#!/usr/bin/env python3
"""Send packets to a USB HID device's vendor interface and log what comes back.

Each --send is one packet, given as hex bytes and padded with zeros to the report size. After
each packet the script logs every report the device sends on any of its interfaces for --wait
seconds (pointer movement on the mouse interface is skipped). Timestamps are Eastern time.

    probe.py --send "12 20" --send "12 00" [--wait 0.6] [--id 3233:000b] [--interface 1]
             [--size 64] [--log probe.log] [--note "why"]
"""

import argparse
import os
import selectors
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from listen import find_nodes, stamp  # noqa: E402


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--id", default="3233:000b", help="vendor:product in hex")
    parser.add_argument("--interface", type=int, default=1, help="interface to write to")
    parser.add_argument("--size", type=int, default=64, help="output report size in bytes")
    parser.add_argument("--send", action="append", default=[], help="packet as hex bytes")
    parser.add_argument("--wait", type=float, default=0.6, help="seconds to listen after each")
    parser.add_argument("--log", default="probe.log", help="file to append the log to")
    parser.add_argument("--note", default="", help="a line written to the log first")
    parser.add_argument("--mouse-interface", type=int, default=0)
    args = parser.parse_args()
    vendor, product = (int(part, 16) for part in args.id.split(":"))

    packets = []
    for text in args.send:
        data = bytes.fromhex(text.replace(",", " "))
        if len(data) > args.size:
            sys.exit(f"packet longer than {args.size} bytes: {text}")
        packets.append(data.ljust(args.size, b"\x00"))

    nodes = find_nodes(vendor, product)
    if args.interface not in nodes:
        sys.exit(f"interface {args.interface} of {args.id} not found (have {sorted(nodes)})")

    log = open(args.log, "a", buffering=1)

    def emit(text):
        line = f"{stamp()}  {text}"
        print(line, flush=True)
        log.write(line + "\n")

    if args.note:
        emit(f"# {args.note}")

    selector = selectors.DefaultSelector()
    write_fd = None
    for interface, path in sorted(nodes.items()):
        writing = interface == args.interface
        fd = os.open(path, (os.O_RDWR if writing else os.O_RDONLY) | os.O_NONBLOCK)
        selector.register(fd, selectors.EVENT_READ, interface)
        if writing:
            write_fd = fd

    last_buttons = None

    def listen(seconds):
        nonlocal last_buttons
        got = 0
        deadline = time.monotonic() + seconds
        while (remaining := deadline - time.monotonic()) > 0:
            for key, _ in selector.select(timeout=remaining):
                try:
                    data = os.read(key.fd, 4096)
                except BlockingIOError:
                    continue
                if not data:
                    continue
                if key.data == args.mouse_interface and len(data) >= 7:
                    buttons, wheel = data[0:2], data[6]
                    if buttons == last_buttons and wheel == 0:
                        continue
                    if last_buttons is None and buttons == b"\x00\x00" and wheel == 0:
                        last_buttons = buttons
                        continue
                    last_buttons = buttons
                emit(f"  <- interface {key.data}: {len(data)} bytes  {data.hex(' ')}")
                got += 1
        return got

    listen(0.2)  # drain anything already queued
    for packet in packets:
        shown = packet.rstrip(b"\x00").hex(" ") or "(all zeros)"
        emit(f"-> interface {args.interface}: {shown}")
        try:
            os.write(write_fd, b"\x00" + packet)  # leading 0 = no report ID
        except OSError as error:
            emit(f"  write failed: {error}")
            break
        if listen(args.wait) == 0:
            emit("  (no reply)")
        if not os.path.exists(nodes[args.interface]):
            emit("  device node is gone: the mouse disconnected")
            break


if __name__ == "__main__":
    main()
