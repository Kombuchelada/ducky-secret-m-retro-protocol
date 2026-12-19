# Tools

The Python scripts the protocol was worked out with, and two that only read files. They
need Python 3 and Linux. None of them needs OpenRGB.

**Most of these send packets to the mouse.** Read what a script does before you run it, and
read [what not to send](../PROTOCOL.md#do-not-send) before you change what it sends.

| Script | Sends to the mouse | What it does |
| --- | --- | --- |
| `listen.py` | nothing | Logs every report the mouse sends on its three interfaces |
| `watch.py` | read commands only | Polls the readable settings and logs each change. Use it while pressing the mouse's own shortcuts |
| `probe.py` | whatever you give it | Sends packets you list on the command line and logs the replies |
| `camshots.py` | whatever you give it | Sends packets step by step and photographs the mouse with a webcam after each |
| `mouse-rgb.py` | paint and mode commands; `mode` saves | A small lighting tool: one color, or one of the mouse's own modes |
| `dpi-swipe.py` | DPI writes, saves, paint | Measures the real DPI of each step from a slide over a known distance |
| `make-vectors.py` | no device involved | Builds [vectors/](../vectors/) from [captures/probe.log](../captures/probe.log) |
| `check-docs.py` | no device involved | Checks every example exchange in the documents against the capture |
| `decode-report-descriptor.py` | no device involved | Prints a HID report descriptor item by item |

`probe.py`, `watch.py`, `camshots.py` and `dpi-swipe.py` import from `listen.py`, so keep
them in one folder.

## Permission

On Linux the mouse's hidraw nodes are root-only. `70-ducky-secret-m-retro.rules` gives them
to the person logged in at the computer. The file says how to install and remove it.

## Usage

Run any of them with `--help` for its options. Logs get Eastern Time stamps, because that
is where they were written; change `ET` in `listen.py` for another zone.

```sh
# Listen for ten minutes. Sends nothing.
tools/listen.py --seconds 600 --log listen.log

# Watch the lighting mode and the DPI block while you press the mouse's shortcuts.
tools/watch.py --query "52 28" --query "52 40" --seconds 300

# Send packets and log the replies. Each --send is one packet, zero-padded to 64 bytes.
tools/probe.py --note "read the firmware version and the mode" --send "12 20" --send "52 28"

# Paint one light at a time and photograph each. Needs Pillow, ffmpeg and a V4L2 webcam.
tools/camshots.py --out shots --step "black=41 02; c0 f0 00 00 01; c0" \
    --step "led0=c0 01 01 00 00 00 00 ff" --step "leave=41 00"

# The lighting tool.
tools/mouse-rgb.py info
tools/mouse-rgb.py color FF4200 --brightness 40
tools/mouse-rgb.py mode breathe

# Measure the DPI steps: slide the mouse 100 mm each time its lights turn white.
tools/dpi-swipe.py --distance-mm 100
```

`mouse-rgb.py color` leaves the mouse in paint mode. `mouse-rgb.py mode <any>` ends it.
Unplugging the mouse is expected to end it too; that was
[not tested](../PROTOCOL.md#not-verified-on-hardware).

## How they relate to what was run

`listen.py`, `probe.py`, `watch.py`, `camshots.py` and `mouse-rgb.py` are byte for byte the
scripts that produced [captures/](../captures/). `dpi-swipe.py` has a longer description at
the top and is otherwise as it was run; it was started once and stopped before the first
slide, so the measurement it exists for has not been made
([PROTOCOL.md](../PROTOCOL.md#not-verified-on-hardware)). The last three in the table were
written for this repository.

`camshots.py` describes the light by hue names. If you tell colors apart poorly, go by the
"px brighter" line and the pictures it saves instead.

## Checking the repository

```sh
tools/make-vectors.py --check    # vectors/ is exactly what captures/probe.log gives
tools/check-docs.py              # every example exchange in the documents is in the capture
```
