# Captures

The raw logs from the session in which the protocol was worked out: 2026-12-19, 10:19 to
11:09 Eastern Time, one mouse (3233:000b, firmware V1.00.07), on Linux. Times in the logs
are Eastern Time. Nothing in them has been edited.

| File | What it is | Written by |
| --- | --- | --- |
| [probe.log](probe.log) | Every report sent to the mouse's command interface and every reply, 1,282 exchanges. Lines starting `#` say what each run was for | `tools/probe.py`, `tools/camshots.py` |
| [watch.log](watch.log) | The readable settings polled a few times a second while the mouse's own buttons and shortcuts were used. A line appears when a reply changes | `tools/watch.py` |
| [listen.log](listen.log) | All three interfaces listened to with nothing sent | `tools/listen.py` |

## Reading probe.log

Two layouts, because two tools wrote to it.

`probe.py` writes the request, then each report that came back, in full:

```
10:32:59.895 ET  -> interface 1: 50 55
10:32:59.950 ET    <- interface 1: 64 bytes  50 55 00 00 00 00 ... 00
```

The request is shown without its trailing zeros. `<- interface 0` lines in between are the
mouse's ordinary button and wheel reports, from a hand on the mouse at the time.

`camshots.py` writes request and reply on one line, the reply without its trailing zeros,
then what a webcam pointed at the mouse saw:

```
10:44:02.857 ET  -> c0   ok  <- c0
10:44:02.889 ET  -> c0 01 01 00 01 00 00 ff   ok  <- c0 01 01
10:44:04.674 ET     [led1] light: blue (hue 230, rgb 135 144 190); glow covers 3.5%; brightest 255/255
10:44:04.794 ET     [led1] 9338 px brighter than the first picture, centred at x=242 y=217
```

The camera lines are rough. The crop took in more than the mouse, and room light and a hand
moving in the picture show up in the numbers. They were used together with looking at the
photographs, which are not in this repository because they show more than the mouse.

## What is not in these logs

Two tools talked to the mouse without logging their packets: `tools/mouse-rgb.py` (used to
try the finished commands) and `tools/dpi-swipe.py` (one run, stopped before its first
measurement). Where [PROTOCOL.md](../PROTOCOL.md) relies on something only they did, it
says so.

One place this shows: the saved lighting mode reads `03` in probe.log up to 10:40 ET and `01`
from 11:02 ET on, and no packet in the log saves a mode between the two. `mouse-rgb.py` was
first run in that gap and its `mode` command saves. The mouse's own shortcut would do it too.

`tools/make-vectors.py` turns probe.log into the files in [vectors/](../vectors/).
