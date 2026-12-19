#!/usr/bin/env python3
"""Listen to a USB HID device's raw input reports. Sends nothing to the device.

Finds every hidraw node of the device by vendor:product ID, opens each one read-only and logs
what the device sends, with Eastern-time timestamps. On the mouse interface it logs button and
wheel changes only, not pointer movement.

    listen.py [--id 3233:000b] [--seconds 600] [--log listen.log] [--mouse-interface 0]
"""

import argparse
import datetime
import glob
import os
import re
import selectors
import sys
import time
import zoneinfo

ET = zoneinfo.ZoneInfo("America/New_York")


def find_nodes(vendor, product):
    """Return {interface number: /dev/hidrawN} for the device."""
    want = f"0003:{vendor:08X}:{product:08X}"
    nodes = {}
    for sys_path in sorted(glob.glob("/sys/class/hidraw/hidraw*")):
        with open(os.path.join(sys_path, "device", "uevent")) as f:
            uevent = dict(line.strip().split("=", 1) for line in f if "=" in line)
        if uevent.get("HID_ID", "").upper() != want:
            continue
        match = re.search(r"/input(\d+)$", uevent.get("HID_PHYS", ""))
        interface = int(match.group(1)) if match else len(nodes)
        nodes[interface] = "/dev/" + os.path.basename(sys_path)
    return nodes


def stamp():
    return datetime.datetime.now(ET).strftime("%H:%M:%S.%f")[:-3] + " ET"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--id", default="3233:000b", help="vendor:product in hex")
    parser.add_argument("--seconds", type=float, default=600, help="how long to listen")
    parser.add_argument("--log", default="listen.log", help="file to append the log to")
    parser.add_argument(
        "--mouse-interface",
        type=int,
        default=0,
        help="interface whose reports start with 16 button bits; motion there is not logged",
    )
    args = parser.parse_args()
    vendor, product = (int(part, 16) for part in args.id.split(":"))

    nodes = find_nodes(vendor, product)
    if not nodes:
        sys.exit(f"no hidraw node found for {args.id}")

    log = open(args.log, "a", buffering=1)

    def emit(text):
        line = f"{stamp()}  {text}"
        print(line, flush=True)
        log.write(line + "\n")

    selector = selectors.DefaultSelector()
    for interface, path in sorted(nodes.items()):
        try:
            fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
        except OSError as error:
            sys.exit(f"cannot open {path} (interface {interface}): {error}")
        selector.register(fd, selectors.EVENT_READ, interface)
        emit(f"listening on interface {interface} ({path})")

    counts = {interface: 0 for interface in nodes}
    last_buttons = 0
    deadline = time.monotonic() + args.seconds
    while (remaining := deadline - time.monotonic()) > 0:
        for key, _ in selector.select(timeout=min(remaining, 1.0)):
            interface = key.data
            try:
                data = os.read(key.fd, 4096)
            except BlockingIOError:
                continue
            except OSError as error:
                emit(f"interface {interface}: read failed ({error}); device unplugged?")
                selector.unregister(key.fd)
                continue
            if not data:
                continue
            if interface == args.mouse_interface and len(data) >= 7:
                buttons = int.from_bytes(data[0:2], "little")
                wheel = int.from_bytes(data[6:7], "little", signed=True)
                if buttons == last_buttons and wheel == 0:
                    continue  # pointer movement only
                held = [str(bit + 1) for bit in range(16) if buttons >> bit & 1]
                emit(
                    f"interface {interface}: buttons held [{' '.join(held) or 'none'}]"
                    f" wheel {wheel:+d}  raw {data.hex(' ')}"
                )
                last_buttons = buttons
            else:
                emit(f"interface {interface}: {len(data)} bytes  {data.hex(' ')}")
            counts[interface] += 1

    emit("done; reports logged per interface: " + ", ".join(f"{i}: {n}" for i, n in sorted(counts.items())))


if __name__ == "__main__":
    main()
