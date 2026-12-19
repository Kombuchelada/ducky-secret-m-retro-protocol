#!/usr/bin/env python3
"""Measure what each DPI step really is, by counting what the mouse reports over a known distance.

For each of the seven steps: puts the mouse on that step, turns its lights white ("go"), counts
the movement of one slide, turns the lights dark ("wait"), and goes on. At the end the mouse is
put back on the step it was on, and leaves paint mode for its saved lighting mode.

Slide the mouse in a straight line over --distance-mm (against a ruler) each time the lights
turn white. This writes to the mouse and saves: each step change is a 51 40 and a 50 55.

    dpi-swipe.py [--distance-mm 100] [--wait 300]
"""

import argparse
import math
import os
import select
import struct
import time

from listen import find_nodes, stamp

QUIET = 0.8  # seconds without movement that end a slide
START = 40  # counts that begin one


def exchange(fd, *data):
    out = bytes(data).ljust(64, b"\0")
    while select.select([fd], [], [], 0)[0]:
        os.read(fd, 64)
    os.write(fd, b"\0" + out)
    deadline = time.monotonic() + 0.5
    while time.monotonic() < deadline:
        if select.select([fd], [], [], 0.5)[0]:
            reply = os.read(fd, 64)
            if reply[:2] == out[:2] or reply[:2] == b"\xff\xaa":
                if reply[:2] == b"\xff\xaa":
                    raise SystemExit(f"refused: {out[:8].hex(' ')}")
                return reply
    raise SystemExit(f"no answer to {out[:8].hex(' ')}")


def paint(fd, level):
    exchange(fd, 0xC0, 0x00, 0x00, 0x00, level, level, level)


def slide(mouse, wait):
    """Wait for one slide and return (net x, net y, path length, seconds)."""
    while select.select([mouse], [], [], 0)[0]:
        os.read(mouse, 64)
    x = y = 0
    path = 0.0
    started = last = None
    deadline = time.monotonic() + wait
    while True:
        now = time.monotonic()
        if started is None and now > deadline:
            raise TimeoutError
        if started is not None and now - last > QUIET:
            return x, y, path, last - started
        if not select.select([mouse], [], [], 0.05)[0]:
            continue
        report = os.read(mouse, 64)
        if len(report) < 6:
            continue
        dx, dy = struct.unpack_from("<hh", report, 2)
        if dx == 0 and dy == 0:
            continue
        x, y, path = x + dx, y + dy, path + math.hypot(dx, dy)
        if started is None and math.hypot(x, y) >= START:
            started = now
        if started is not None:
            last = now


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--distance-mm", type=float, default=100.0)
    parser.add_argument("--wait", type=float, default=300.0, help="seconds to wait for each slide")
    args = parser.parse_args()

    nodes = find_nodes(0x3233, 0x000B)
    command = os.open(nodes[1], os.O_RDWR)
    mouse = os.open(nodes[0], os.O_RDONLY)
    inches = args.distance_mm / 25.4

    block = bytearray(exchange(command, 0x52, 0x40)[4:])
    original_step = block[0]
    print(f"{stamp()}  table {block[2:9].hex(' ')}, on step index {original_step}", flush=True)
    results = []
    try:
        for step in range(7):
            block[0] = step
            exchange(command, 0x41, 0x01)
            exchange(command, 0x51, 0x40, 0, 0, *block)
            exchange(command, 0x50, 0x55)
            exchange(command, 0x41, 0x02)
            exchange(command, 0xC0, 0xF0, 0x00, 0x00, 0x01)
            paint(command, 0xFF)
            print(f"{stamp()}  step {step + 1}: lights white, waiting for a slide", flush=True)
            try:
                x, y, path, seconds = slide(mouse, args.wait)
            except TimeoutError:
                print(f"{stamp()}  step {step + 1}: no slide in {args.wait:.0f} s, stopping", flush=True)
                break
            paint(command, 0x00)
            net = math.hypot(x, y)
            stored = block[2 + step]
            results.append((step, stored, net, path, seconds))
            print(
                f"{stamp()}  step {step + 1}: stored {stored:#04x} -> net {net:.0f} counts (x {x}, y {y}), path {path:.0f}, "
                f"{seconds:.2f} s -> {net / inches:.0f} counts per inch",
                flush=True,
            )
            time.sleep(1.2)
    finally:
        block[0] = original_step
        exchange(command, 0x41, 0x01)
        exchange(command, 0x51, 0x40, 0, 0, *block)
        exchange(command, 0x50, 0x55)
        exchange(command, 0x41, 0x00)
        print(f"{stamp()}  put back on step index {original_step}", flush=True)

    print("\nstep  stored  (stored+1)x100  measured counts/inch")
    for step, stored, net, _path, _seconds in results:
        print(f"{step + 1:>4}  {stored:#06x}  {(stored + 1) * 100:>14}  {net / inches:>10.0f}")


if __name__ == "__main__":
    main()
