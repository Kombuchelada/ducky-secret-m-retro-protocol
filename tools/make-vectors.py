#!/usr/bin/env python3
"""Build the files in vectors/ from captures/probe.log. Reads files only; no device involved.

    tools/make-vectors.py            write vectors/all-exchanges.txt and vectors/protocol-vectors.txt
    tools/make-vectors.py --check    exit 1 if either file differs from what the log gives

Nothing in the output is typed in by hand. Every request and reply is copied from a line of the
log, and each output line says which log line that was. The only thing this script adds is the
session state (idle, config or paint), which it works out from the 41 xx commands the log shows
being accepted, starting from idle.
"""

import argparse
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOG = os.path.join(REPO, "captures", "probe.log")
ALL = os.path.join(REPO, "vectors", "all-exchanges.txt")
NAMED = os.path.join(REPO, "vectors", "protocol-vectors.txt")
REPORT_SIZE = 64

DPI_TABLE = "07 03 07 0b 0f 17 1f 31 03 07 0b 0f 17 1f 31 00 00 00 00 00 00 00 00 04 0a 10"

# name, state the mouse was in, request, start of the reply (None: whatever came back first).
# The script finds the first exchange in the log that fits and copies its bytes.
NAMED_VECTORS = [
    # What the mouse says about itself.
    ("read-firmware-version", "idle", "12 20", None),
    ("read-device-info", "idle", "12 00", None),
    # Sessions.
    ("enter-config", "idle", "41 01", None),
    ("enter-config-again", "config", "41 01", None),
    ("enter-paint", "idle", "41 02", None),
    ("enter-paint-from-config", "config", "41 02", None),
    ("leave-config", "config", "41 00", None),
    ("leave-paint", "paint", "41 00", None),
    # Lighting mode.
    ("read-mode-breathe", "idle", "52 28", "52 28 00 00 01"),
    ("read-mode-static", "idle", "52 28", "52 28 00 00 03"),
    ("read-mode-static-unsaved", "config", "52 28", "52 28 00 00 03"),
    ("read-mode-off-unsaved", "config", "52 28", "52 28 00 00 04"),
    ("read-mode-in-paint", "paint", "52 28", None),
    ("set-mode-color-cycle", "config", "51 28 00 00 00", None),
    ("set-mode-breathe", "config", "51 28 00 00 01", None),
    ("set-mode-interactive", "config", "51 28 00 00 02", None),
    ("set-mode-static", "config", "51 28 00 00 03", None),
    ("set-mode-off", "config", "51 28 00 00 04", None),
    ("set-mode-refused-without-session", "idle", "51 28 00 00 03", None),
    ("set-mode-05-refused", "config", "51 28 00 00 05", None),
    ("set-mode-06-refused", "config", "51 28 00 00 06", None),
    ("set-mode-b0-refused", "config", "51 28 00 00 b0", None),
    ("set-mode-fe-refused", "config", "51 28 00 00 fe", None),
    ("save", "config", "50 55", None),
    # DPI.
    ("read-dpi", "idle", "52 40", None),
    ("read-dpi-unsaved", "config", "52 40", None),
    ("write-dpi-step-0", "config", "51 40 00 00 00 " + DPI_TABLE, None),
    ("write-dpi-step-1", "config", "51 40 00 00 01 " + DPI_TABLE, None),
    ("write-dpi-step-2", "config", "51 40 00 00 02 " + DPI_TABLE, None),
    ("write-dpi-step-3", "config", "51 40 00 00 03 " + DPI_TABLE, None),
    ("write-dpi-step-4", "config", "51 40 00 00 04 " + DPI_TABLE, None),
    ("write-dpi-step-5", "config", "51 40 00 00 05 " + DPI_TABLE, None),
    ("write-dpi-step-6", "config", "51 40 00 00 06 " + DPI_TABLE, None),
    # Painting.
    ("paint-show-at-once", "paint", "c0 f0 00 00 01", None),
    ("paint-show-at-once-refused-without-session", "idle", "c0 f0 00 00 01", None),
    ("paint-fill-white", "paint", "c0 00 00 00 ff ff ff", None),
    ("paint-fill-blue", "paint", "c0 00 00 00 00 00 ff", None),
    ("paint-fill-green", "paint", "c0 00 00 00 00 ff 00", None),
    ("paint-fill-black", "paint", "c0 00 00 00 00 00 00", None),
    ("paint-no-lights", "paint", "c0 01 00 00", None),
    ("paint-no-lights-refused-without-session", "idle", "c0 01 00 00", None),
    ("paint-no-lights-refused-in-config", "config", "c0 01 00 00", None),
    ("paint-two-lights", "paint", "c0 01 02 00 00 00 00 ff 01 00 ff 00", None),
    ("paint-light-00-white", "paint", "c0 01 01 00 00 ff ff ff", None),
    ("paint-light-07-white", "paint", "c0 01 01 00 07 ff ff ff", None),
    ("paint-light-08-white", "paint", "c0 01 01 00 08 ff ff ff", None),
    ("paint-light-09-white", "paint", "c0 01 01 00 09 ff ff ff", None),
    ("paint-light-10-white", "paint", "c0 01 01 00 0a ff ff ff", None),
] + [
    (f"paint-light-{index:02d}-blue", "paint", f"c0 01 01 00 {index:02x} 00 00 ff", None) for index in range(22)
] + [
    ("paint-light-22-white", "paint", "c0 01 01 00 16 ff ff ff", None),
    ("paint-light-23-white", "paint", "c0 01 01 00 17 ff ff ff", None),
    # What OpenRGB's Ducky One Series keyboard driver sends that the mouse refuses.
    ("keyboard-effect-entry-refused", "config", "51 2b 02 00 03 31 00 ff ff ff 00 00 ff", None),
    ("keyboard-config-header-refused", "config", "51 29 01 00 03", None),
    ("keyboard-commit-refused", "config", "51 30", None),
    ("keyboard-layer-upload-refused", "config", "51 a8 00 00 00 00 ff 00 00 ff 00 00 ff 00 00 ff 00 00 ff 00 00 ff 00 00 ff", None),
    ("keyboard-read-config-header-refused", "config", "52 29", None),
    ("keyboard-read-effect-entry-refused", "config", "52 2b 02", None),
    # 51 00: the reply holds the value the 51 00 before it wrote.
    ("write-00-first", "config", "51 00 00 00 01", "51 00 00 00 00"),
    ("write-00-second", "config", "51 00 00 00 02", "51 00 00 00 01"),
    ("write-00-third", "config", "51 00 00 00 03", "51 00 00 00 02"),
    ("write-00-fourth", "config", "51 00 00 00 00", "51 00 00 00 03"),
    # Readable, not understood.
    ("read-52-00", "any", "52 00", None),
    ("read-52-01", "any", "52 01", None),
    ("read-52-10", "any", "52 10", None),
    ("read-52-18", "any", "52 18", None),
    ("read-52-19", "any", "52 19", None),
    ("read-52-20", "any", "52 20", None),
    ("read-52-21", "any", "52 21", None),
    ("read-52-22", "any", "52 22", None),
    ("read-52-f0", "any", "52 f0", None),
    ("read-52-40-index-1", "any", "52 40 01", None),
    ("read-12-01", "any", "12 01", None),
    ("read-12-02", "any", "12 02", None),
    ("read-12-21", "any", "12 21", None),
    ("read-12-22", "any", "12 22", None),
    ("read-12-23", "any", "12 23", None),
    ("read-12-24", "any", "12 24", None),
    ("read-12-25", "any", "12 25", None),
    ("read-12-26", "any", "12 26", None),
    ("read-12-27", "any", "12 27", None),
    ("read-40-00", "any", "40 00", None),
    ("read-40-01", "any", "40 01", None),
    ("read-40-20", "any", "40 20", None),
    ("read-40-60", "any", "40 60", None),
    ("read-40-61", "any", "40 61", None),
    ("read-40-62", "any", "40 62", None),
    ("read-40-63", "any", "40 63", None),
    # Writable, not understood: accepted, and nothing seen to change.
    ("write-01", "config", "51 01 00 00 00 00 ff 00 00 00 ff", None),
    ("write-10", "config", "51 10 00 00 01", None),
    ("write-18", "config", "51 18 00 00 ff ff", None),
    ("write-19", "config", "51 19 00 00 01", None),
    ("write-20", "config", "51 20 00 00 ff", None),
    ("write-21-zero", "config", "51 21", None),
    ("write-21-ff", "config", "51 21 00 00 ff", None),
    ("write-22", "config", "51 22 00 00 c0 c0", None),
    # An example of a read the mouse does not have.
    ("read-refused", "any", "52 02", None),
]


def from_hex(text):
    return bytes.fromhex(text.replace(" ", ""))


def read_exchanges(path):
    """Every request in the log with the reply it got: dicts of line, state, request, reply.

    The log has two layouts. probe.py writes the request on one line and each report that came
    back on the lines after it. camshots.py writes request and reply on one line and drops the
    reply's trailing zeros.
    """
    exchanges = []
    waiting = None
    state = "idle"

    def finish(exchange):
        nonlocal state
        exchange["state"] = state
        accepted = exchange["reply"][:2] != b"\xff\xaa"
        if accepted and exchange["request"][0] == 0x41:
            state = {0x00: "idle", 0x01: "config", 0x02: "paint"}[exchange["request"][1]]
        exchanges.append(exchange)

    with open(path) as log:
        for number, line in enumerate(log, 1):
            line = line.rstrip("\n")
            sent = re.match(r"^\S+ ET  -> interface 1: (.*)$", line)
            if sent:
                if waiting is not None:
                    sys.exit(f"{path}:{waiting['line']}: no reply before the next request")
                request = b"" if sent.group(1) == "(all zeros)" else from_hex(sent.group(1))
                waiting = {"line": number, "request": request.ljust(REPORT_SIZE, b"\0")}
                continue
            came = re.match(r"^\S+ ET    <- interface 1: 64 bytes  (.*)$", line)
            if came:
                if waiting is None:
                    sys.exit(f"{path}:{number}: a report nothing asked for")
                waiting["reply"] = from_hex(came.group(1))
                finish(waiting)
                waiting = None
                continue
            both = re.match(r"^\S+ ET  -> ([0-9a-f ]+?)   (?:ok|REJECTED)  <- ([0-9a-f ]*)$", line)
            if both:
                finish(
                    {
                        "line": number,
                        "request": from_hex(both.group(1)).ljust(REPORT_SIZE, b"\0"),
                        "reply": from_hex(both.group(2)).ljust(REPORT_SIZE, b"\0"),
                    }
                )
    if waiting is not None:
        sys.exit(f"{path}:{waiting['line']}: the log ends before the reply")
    for exchange in exchanges:
        if len(exchange["request"]) != REPORT_SIZE or len(exchange["reply"]) != REPORT_SIZE:
            sys.exit(f"{path}:{exchange['line']}: not {REPORT_SIZE} bytes each way")
    return exchanges


def all_exchanges_text(exchanges):
    seen = {}
    for exchange in exchanges:
        key = (exchange["state"], exchange["request"], exchange["reply"])
        if key in seen:
            seen[key]["times"] += 1
        else:
            seen[key] = {"line": exchange["line"], "times": 1}
    lines = [
        "# Every different exchange in captures/probe.log: what was sent, in which session state,",
        "# and what the mouse (Ducky Secret M Retro, 3233:000b, firmware V1.00.07) answered.",
        "# Generated by tools/make-vectors.py. Don't edit by hand.",
        "#",
        "# <state> <first line in probe.log> <times seen> <request, 64 bytes hex> <reply, 64 bytes hex>",
    ]
    for (state, request, reply), found in seen.items():
        lines.append(f"{state} {found['line']} {found['times']} {request.hex()} {reply.hex()}")
    return "\n".join(lines) + "\n"


def named_vectors_text(exchanges):
    lines = [
        "# Named exchanges from captures/probe.log, for implementations to check against.",
        "# The mouse is a Ducky Secret M Retro, 3233:000b, firmware V1.00.07.",
        "# Generated by tools/make-vectors.py. Don't edit by hand.",
        "#",
        "# <name> <state> <line in probe.log> <request, 64 bytes hex> <reply, 64 bytes hex>",
    ]
    names = set()
    for name, state, request_text, reply_start in NAMED_VECTORS:
        if name in names:
            sys.exit(f"two vectors are named {name}")
        names.add(name)
        request = from_hex(request_text).ljust(REPORT_SIZE, b"\0")
        start = from_hex(reply_start) if reply_start else b""
        for exchange in exchanges:
            if (
                exchange["request"] == request
                and state in ("any", exchange["state"])
                and exchange["reply"].startswith(start)
            ):
                lines.append(
                    f"{name} {exchange['state']} {exchange['line']} {exchange['request'].hex()} {exchange['reply'].hex()}"
                )
                break
        else:
            sys.exit(f"nothing in the log fits the vector {name}")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare instead of writing")
    args = parser.parse_args()

    exchanges = read_exchanges(LOG)
    wanted = {ALL: all_exchanges_text(exchanges), NAMED: named_vectors_text(exchanges)}

    if args.check:
        stale = []
        for path, text in wanted.items():
            with open(path) as existing:
                if existing.read() != text:
                    stale.append(os.path.relpath(path, REPO))
        if stale:
            sys.exit("out of date, run tools/make-vectors.py: " + ", ".join(stale))
        print(f"ok: {len(exchanges)} exchanges in the log; both vector files are what the log gives")
        return

    for path, text in wanted.items():
        with open(path, "w") as output:
            output.write(text)
        print(f"wrote {os.path.relpath(path, REPO)}: {text.count(chr(10)) - 5} lines")


if __name__ == "__main__":
    main()
