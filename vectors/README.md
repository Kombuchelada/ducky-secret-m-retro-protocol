# Vectors

Requests and the mouse's replies, as plain text a test can read. Every byte is copied from
[captures/probe.log](../captures/probe.log) by `tools/make-vectors.py`. None was typed in,
and none comes from a program's idea of what the mouse should say.

| File | What it is |
| --- | --- |
| [protocol-vectors.txt](protocol-vectors.txt) | 117 named exchanges: one for each thing [PROTOCOL.md](../PROTOCOL.md) describes |
| [all-exchanges.txt](all-exchanges.txt) | Every different exchange in the log, 937 of them. Most are the scans: each sub-command of `12`, `40` and `52`, nearly all refused |

## Format

Lines starting with `#` are comments. Every other line is fields separated by one space.
Requests and replies are 64 bytes as 128 hex digits, with no report ID in front.

`protocol-vectors.txt`:

```
<name> <state> <line in probe.log> <request> <reply>
```

`all-exchanges.txt`:

```
<state> <first line in probe.log> <times seen> <request> <reply>
```

- **state** is the session the mouse was in when the request was sent: `idle` (no session),
  `config` (after `41 01`) or `paint` (after `41 02`). The log does not record it. The script
  works it out from the `41` commands the log shows being accepted, starting from `idle`.
  Every refusal and acceptance in the log agrees with the states worked out this way.
- **line** is where the request is in probe.log, so each vector can be looked up.
- A reply that starts `ff aa` is a refusal.

In `all-exchanges.txt` the same request in the same state can appear with more than one
reply. That happens for `52 28` (the lighting mode had changed in between) and for `51 00`
(its reply holds the value written the time before).

## What the vectors cover, and don't

- They are what one mouse with firmware V1.00.07 did on one day.
- A per-light paint command in the log names one light or two. No report in the log names
  more, so there is no vector for painting all ten lights at once.
- The only colors painted were white, blue, green and black.
- `51 40` was only ever sent the DPI table it had just read, with a different step.
- Nothing was sent from paint mode except paint commands, reads and `41 00`.

## Checking

```sh
tools/make-vectors.py --check    # both files are exactly what the log gives
```
