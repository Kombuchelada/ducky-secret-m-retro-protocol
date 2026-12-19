#!/usr/bin/env python3
"""Control the lighting of a Ducky Secret M Retro mouse (USB 3233:000b) on Linux.

    mouse-rgb.py color blue            # every light one color, by name ...
    mouse-rgb.py color FF4200          # ... or as RRGGBB
    mouse-rgb.py color blue --brightness 40
    mouse-rgb.py mode breathe          # cycle | breathe | interactive | static | off
    mouse-rgb.py info                  # firmware version, saved mode, DPI step
    mouse-rgb.py colors                # list the color names

"color" paints the lights directly. The mouse keeps the color until it loses power or you run
"mode"; it is not stored in the mouse. "mode" selects one of the mouse's own effects and saves
it in the mouse, exactly as the DPI + middle-click shortcut does.

Needs read/write access to the mouse's hidraw node (see 70-ducky-secret-m-retro.rules).
"""

import argparse
import glob
import os
import re
import select
import sys

VENDOR, PRODUCT = 0x3233, 0x000B
VENDOR_INTERFACE = 1
REPORT_SIZE = 64

MODES = {"cycle": 0, "breathe": 1, "interactive": 2, "static": 3, "off": 4}
COLORS = {
    "red": "FF0000", "orange": "FF4200", "yellow": "FFC800", "green": "00FF00",
    "cyan": "00FFFF", "blue": "0000FF", "purple": "8000FF", "pink": "FF0080",
    "white": "FFFFFF", "black": "000000",
}


class Rejected(Exception):
    pass


def find_node():
    want = f"0003:{VENDOR:08X}:{PRODUCT:08X}"
    for sys_path in sorted(glob.glob("/sys/class/hidraw/hidraw*")):
        with open(os.path.join(sys_path, "device", "uevent")) as f:
            uevent = dict(line.strip().split("=", 1) for line in f if "=" in line)
        if uevent.get("HID_ID", "").upper() != want:
            continue
        if re.search(rf"/input{VENDOR_INTERFACE}$", uevent.get("HID_PHYS", "")):
            return "/dev/" + os.path.basename(sys_path)
    sys.exit("Ducky Secret M Retro not found (is it plugged in?)")


class Mouse:
    def __init__(self):
        path = find_node()
        try:
            self.fd = os.open(path, os.O_RDWR | os.O_NONBLOCK)
        except PermissionError:
            sys.exit(f"no permission to open {path}: install 70-ducky-secret-m-retro.rules")

    def send(self, *data):
        """Send one command and return the mouse's 64-byte reply."""
        packet = bytes(data).ljust(REPORT_SIZE, b"\x00")
        while select.select([self.fd], [], [], 0)[0]:
            os.read(self.fd, 4096)
        os.write(self.fd, b"\x00" + packet)  # leading 0: the interface has no report IDs
        if not select.select([self.fd], [], [], 0.5)[0]:
            raise Rejected(f"no reply to {packet[:2].hex(' ')}")
        reply = os.read(self.fd, 4096)
        if reply[:2] == b"\xff\xaa":
            raise Rejected(f"the mouse rejected {packet[:8].hex(' ')}")
        return reply

    def paint(self, red, green, blue):
        self.send(0x41, 0x02)                    # paint mode (blanks the lights)
        self.send(0xC0, 0xF0, 0, 0, 0x01)        # show each paint command at once
        self.send(0xC0, 0x00, 0, 0, red, green, blue)  # fill every light

    def set_mode(self, mode):
        self.send(0x41, 0x01)                    # config session; settings writes need it
        self.send(0x51, 0x28, 0, 0, mode)        # lighting mode
        self.send(0x50, 0x55)                    # save to the mouse
        self.send(0x41, 0x00)                    # leave; the mouse reloads what is saved

    def info(self):
        version = self.send(0x12, 0x20)[8:40].decode("utf-16-le").split("\x00")[0]
        mode = self.send(0x52, 0x28)[4]
        dpi = self.send(0x52, 0x40)
        names = {number: name for name, number in MODES.items()}
        return version, names.get(mode, f"unknown ({mode})"), dpi[4] + 1, dpi[5]


def parse_color(text):
    value = COLORS.get(text.lower(), text).lstrip("#")
    if not re.fullmatch(r"[0-9a-fA-F]{6}", value):
        sys.exit(f"not a color name or RRGGBB: {text} (names: {', '.join(COLORS)})")
    return tuple(int(value[i:i + 2], 16) for i in (0, 2, 4))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    color = commands.add_parser("color", help="paint every light one color (not saved)")
    color.add_argument("color", help="a name from 'colors' or RRGGBB")
    color.add_argument("--brightness", type=int, default=100, help="percent, 0-100")
    mode = commands.add_parser("mode", help="select a built-in effect and save it")
    mode.add_argument("mode", choices=list(MODES))
    commands.add_parser("info", help="firmware version, saved mode and DPI step")
    commands.add_parser("colors", help="list the color names")
    args = parser.parse_args()

    if args.command == "colors":
        for name, value in COLORS.items():
            print(f"{name:8} {value}")
        return
    mouse = Mouse()
    try:
        if args.command == "color":
            if not 0 <= args.brightness <= 100:
                sys.exit("--brightness is a percentage from 0 to 100")
            red, green, blue = (c * args.brightness // 100 for c in parse_color(args.color))
            mouse.paint(red, green, blue)
            print(f"painted {red:02X}{green:02X}{blue:02X} (until the mouse loses power)")
        elif args.command == "mode":
            mouse.set_mode(MODES[args.mode])
            print(f"mode set to {args.mode} and saved in the mouse")
        elif args.command == "info":
            version, mode_name, step, steps = mouse.info()
            print(f"firmware {version}\nsaved lighting mode: {mode_name}\nDPI step {step} of {steps}")
    except Rejected as error:
        sys.exit(f"failed: {error}")


if __name__ == "__main__":
    main()
