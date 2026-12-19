#!/usr/bin/env python3
"""Print a HID report descriptor item by item. Reads a file; no device involved.

    tools/decode-report-descriptor.py device/interface-1-report-descriptor.bin

On Linux the kernel keeps each interface's descriptor in
/sys/class/hidraw/hidrawN/device/report_descriptor, readable without opening the device.
Only the item names and the few usage pages these descriptors use are spelled out.
"""

import sys

MAIN = {0x8: "Input", 0x9: "Output", 0xB: "Feature", 0xA: "Collection", 0xC: "End Collection"}
GLOBAL = {
    0x0: "Usage Page", 0x1: "Logical Minimum", 0x2: "Logical Maximum", 0x3: "Physical Minimum",
    0x4: "Physical Maximum", 0x5: "Unit Exponent", 0x6: "Unit", 0x7: "Report Size",
    0x8: "Report ID", 0x9: "Report Count", 0xA: "Push", 0xB: "Pop",
}
LOCAL = {0x0: "Usage", 0x1: "Usage Minimum", 0x2: "Usage Maximum"}
PAGES = {0x01: "Generic Desktop", 0x07: "Keyboard", 0x09: "Button", 0x0C: "Consumer"}
COLLECTIONS = {0x00: "Physical", 0x01: "Application", 0x02: "Logical"}
SIGNED = {"Logical Minimum", "Logical Maximum", "Physical Minimum", "Physical Maximum"}


def data_flags(value):
    parts = ["Constant" if value & 1 else "Data", "Variable" if value & 2 else "Array", "Relative" if value & 4 else "Absolute"]
    return ", ".join(parts)


def decode(data):
    lines, depth, at = [], 0, 0
    while at < len(data):
        prefix = data[at]
        size = (0, 1, 2, 4)[prefix & 3]
        kind, tag = (prefix >> 2) & 3, prefix >> 4
        raw = data[at + 1:at + 1 + size]
        value = int.from_bytes(raw, "little")
        name = (MAIN, GLOBAL, LOCAL)[kind].get(tag, f"item {prefix:#04x}") if kind < 3 else f"item {prefix:#04x}"
        if name in SIGNED:
            value = int.from_bytes(raw, "little", signed=True)
        if name == "End Collection":
            depth -= 1
        if name == "Usage Page":
            detail = f"({PAGES.get(value, 'Vendor' if value >= 0xFF00 else 'page')} {value:#06x})"
        elif name == "Collection":
            detail = f"({COLLECTIONS.get(value, value)})"
        elif name in ("Input", "Output", "Feature"):
            detail = f"({data_flags(value)})"
        elif name == "End Collection":
            detail = ""
        elif name.startswith("Usage") or name == "Report ID":
            detail = f"({value:#04x})"
        else:
            detail = f"({value})"
        hex_bytes = data[at:at + 1 + size].hex(" ")
        lines.append(f"  {hex_bytes:<12} {'  ' * depth}{name} {detail}".rstrip())
        if name == "Collection":
            depth += 1
        at += 1 + size
    return lines


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__.strip())
    with open(sys.argv[1], "rb") as descriptor:
        data = descriptor.read()
    print(f"{sys.argv[1]}: {len(data)} bytes")
    print("\n".join(decode(data)))


if __name__ == "__main__":
    main()
