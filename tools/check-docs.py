#!/usr/bin/env python3
"""Check the example exchanges in the documents against the capture. Reads files only.

    tools/check-docs.py              check PROTOCOL.md, OPENRGB.md and the READMEs
    tools/check-docs.py FILE...      check these files instead

An example exchange in a document is two lines inside a code block:

    config  -> 51 28 00 00 03
            <- 51 28

The first word is the session state the mouse was in: idle (no session), config or paint. The
request and the reply are each padded with zeros to 64 bytes. A reply that ends in `ff..` is
padded with FF instead. The check passes if vectors/all-exchanges.txt has that request, in that
state, with that reply: that is, if the mouse really gave that answer. `tools/make-vectors.py
--check` is what ties all-exchanges.txt to captures/probe.log.

Exit status 1 if any example is not in the capture, or if a file that should have examples has
none.
"""

import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ALL = os.path.join(REPO, "vectors", "all-exchanges.txt")
DEFAULT_FILES = ["PROTOCOL.md", "OPENRGB.md", "README.md", "openrgb-sample/README.md"]
MUST_HAVE_EXAMPLES = ["PROTOCOL.md"]
REPORT_SIZE = 64

REQUEST = re.compile(r"^(idle|config|paint)\s+->\s+((?:[0-9a-f]{2}\s*)+)$")
REPLY = re.compile(r"^\s+<-\s+((?:[0-9a-f]{2}\s+)*[0-9a-f]{2})(\s+ff\.\.)?\s*$")


def pad(text, fill):
    data = bytes.fromhex(text)
    if len(data) > REPORT_SIZE:
        raise ValueError("more than 64 bytes")
    return (data + bytes([fill]) * (REPORT_SIZE - len(data))).hex()


def load_capture():
    seen = set()
    with open(ALL) as handle:
        for line in handle:
            if line.startswith("#") or not line.strip():
                continue
            state, _line, _times, request, reply = line.split()
            seen.add((state, request, reply))
    return seen


def examples(path):
    """Yield (line number, state, request hex, reply hex) for each example in the file."""
    with open(path) as handle:
        lines = handle.read().split("\n")
    in_block = False
    index = 0
    while index < len(lines):
        line = lines[index]
        if line.lstrip().startswith("```"):
            in_block = not in_block
        elif in_block:
            request = REQUEST.match(line)
            if request:
                reply = REPLY.match(lines[index + 1]) if index + 1 < len(lines) else None
                if not reply:
                    raise ValueError("%s:%d: a request with no reply line under it" % (path, index + 1))
                yield (
                    index + 1,
                    request.group(1),
                    pad(request.group(2), 0x00),
                    pad(reply.group(1), 0xFF if reply.group(2) else 0x00),
                )
                index += 1
            elif "->" in line or "<-" in line:
                if re.match(r"^\s*(idle|config|paint)?\s*(->|<-)", line):
                    raise ValueError("%s:%d: looks like an example but does not parse" % (path, index + 1))
        index += 1


def main():
    files = sys.argv[1:]
    given = bool(files)
    if not given:
        files = [os.path.join(REPO, name) for name in DEFAULT_FILES]
    capture = load_capture()
    failures = 0
    total = 0
    for path in files:
        if not os.path.exists(path):
            if given:
                print("FAIL: no such file: %s" % path)
                failures += 1
            continue
        count = 0
        for number, state, request, reply in examples(path):
            count += 1
            if (state, request, reply) not in capture:
                failures += 1
                print("FAIL: %s:%d: not in the capture" % (os.path.relpath(path, REPO), number))
                print("    state   %s" % state)
                print("    request %s" % request)
                print("    reply   %s" % reply)
                for other_state, other_request, other_reply in sorted(capture):
                    if other_request == request:
                        print("    the capture has, in state %s: %s" % (other_state, other_reply))
        name = os.path.relpath(path, REPO)
        if count == 0 and name in MUST_HAVE_EXAMPLES:
            print("FAIL: %s has no example exchanges; the pattern may have stopped matching" % name)
            failures += 1
        print("%-28s %3d example exchanges" % (name, count))
        total += count
    if failures:
        print("FAILED: %d problem(s)" % failures)
        return 1
    print("ok: all %d example exchanges are in the capture" % total)
    return 0


if __name__ == "__main__":
    sys.exit(main())
