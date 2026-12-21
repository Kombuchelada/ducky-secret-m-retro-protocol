# Ducky Secret M Retro lighting and DPI protocol

How to control the lights of the Ducky Secret M Retro mouse over USB, and how to read and
change its DPI step, written down so that someone can add the mouse to
[OpenRGB](https://openrgb.org) or any other lighting program.

The mouse is a USB HID device, `3233:000b`. It is set up with button shortcuts, its quick
start guide mentions no software, and OpenRGB does not support it. It turns out to speak a
subset of the protocol of the Ducky One Series keyboards, which OpenRGB already drives,
with its own lighting modes and a paint mode for its ten lights.

## What's here

| File | What it is |
| --- | --- |
| [PROTOCOL.md](PROTOCOL.md) | The whole protocol: the device, the reports, the sessions, every command that was found, the light positions, the DPI block, and what is not known |
| [OPENRGB.md](OPENRGB.md) | The protocol lined up against OpenRGB's Ducky One Series controller: what is shared, what differs, and what is still open |
| [vectors/](vectors/) | Requests and the mouse's replies, byte for byte, as text a test can read: 117 named ones and all 937 different ones in the capture |
| [captures/](captures/) | The raw logs of the session the protocol was worked out in. Every packet sent to the mouse and every reply |
| [device/](device/) | The mouse's USB descriptors and its three HID report descriptors |
| [tools/](tools/) | The Python scripts used, and the ones that check this repository |
| [openrgb-sample/](openrgb-sample/) | A sample OpenRGB controller to base a real one on. AI-written, never run on a mouse: [read its page first](openrgb-sample/README.md) |

## The mouse

| Mouse | Status |
| --- | --- |
| Ducky Secret M Retro, `3233:000b`, firmware `V1.00.07` | Every packet here was sent to one |
| The same mouse with other firmware | Unknown |
| Other Ducky mice | Unknown. Nothing here was tried on one |

## What works

| | How | Saved in the mouse |
| --- | --- | --- |
| Read the firmware version | `12 20` | |
| Pick one of the mouse's five lighting modes | `41 01`, `51 28 00 00 <mode>` | with `50 55` |
| Set each of the ten lights to any color | `41 02`, `C0 F0 00 00 01`, `C0 01 ...` | no |
| Read the DPI step and the DPI table | `52 40` | |
| Change the DPI step | `41 01`, `51 40 ...` | with `50 55` |

Ten lights: one in the scroll wheel, five along the side strip, four in the DPI indicator
on the underside.

## What is not known

- **What DPI the stored values stand for.** The table reads `03 07 0b 0f 17 1f 31`. The
  first four fit (value + 1) × 100 and the manual. The top three do not fit both. Not
  measured.
- **What the DPI indicator shows for steps 5 to 7.** Not observed.
- **What the mouse shows after it is unplugged while painted.** Not tested.
- **Where the static mode's color is stored**, and the switch for all lights on or off.
  Not found. The only way found to show a chosen color is to paint it, and a painted color
  cannot be saved.
- Speed and brightness of the mouse's own modes, report rate, lift-off distance, angle
  snapping. Not looked for or not found.

[PROTOCOL.md](PROTOCOL.md#not-verified-on-hardware) has the first three in one section,
with what is expected and why. [Do not send](PROTOCOL.md#do-not-send) lists what was
deliberately not tried and should not be tried without a firmware image to recover with.

## How this was made

Plainly, because it matters to some projects:

- This repository was written with an AI coding assistant (Claude), directed by its owner.
  So were the scripts in [tools/](tools/) and
  [Retroglow](https://github.com/Kombuchelada/retroglow), a program for this mouse on
  Linux, macOS and Windows, built on this protocol.
- The packets are not guesses. They were sent to the owner's mouse on 2026-12-19, from
  Linux, and every one is in [captures/probe.log](captures/probe.log) with the mouse's
  reply. The vectors are cut from that log by a script, and every example exchange in the
  documents is checked against it. What a packet did to the lights was judged by eye and
  with a webcam. The photographs are not here because each shows more than the mouse.
  Retroglow has since driven the same mouse from macOS and Windows;
  [PROTOCOL.md](PROTOCOL.md#not-verified-on-hardware) says how far that went.
- **Nothing here is a submission to OpenRGB.** The mouse has been requested there, in
  [issue #6206](https://gitlab.com/CalcProgrammer1/OpenRGB/-/issues/6206), which points to
  this repository. OpenRGB
  [does not accept AI-generated submissions](https://gitlab.com/CalcProgrammer1/OpenRGB/-/blob/master/CONTRIBUTING.md),
  and expects contributors to understand and vet what they submit. The documents describe a
  device. [openrgb-sample/](openrgb-sample/) is a sample controller, AI-written like the
  rest and labelled so in every file, for a person to read and base their own work on. If
  you maintain a project with a rule like that and would rather not use any of this, that is
  understood.
- What has not been tried is said so, in
  [PROTOCOL.md](PROTOCOL.md#not-verified-on-hardware) and
  [OPENRGB.md](OPENRGB.md#things-to-settle-while-writing-it).

## Checking it

```sh
tools/make-vectors.py --check             # vectors/ is exactly what captures/probe.log gives
tools/check-docs.py                       # every example exchange in the documents is in the capture
openrgb-sample/test/run.sh                # the sample driver sends only reports the mouse took
openrgb-sample/test/build-in-openrgb.sh   # the sample compiles and links inside OpenRGB
```

The first two need only Python 3, the third only g++, the fourth Docker. They read files
and send nothing to any device.

## Trying it on a mouse

On Linux, [tools/mouse-rgb.py](tools/mouse-rgb.py) paints the lights one color or picks one
of the mouse's modes, and `tools/probe.py` sends any packet and logs the reply.
[tools/README.md](tools/README.md) has the commands and the udev rule they need. These
scripts write to the mouse: read [Do not send](PROTOCOL.md#do-not-send) before changing
what they send.

## Help wanted

- Someone to write the OpenRGB controller. [OPENRGB.md](OPENRGB.md) and
  [openrgb-sample/](openrgb-sample/) are for you.
- Anyone with the mouse: its real DPI at each step (`tools/dpi-swipe.py`), what the
  indicator shows at steps 5 to 7, and what it does when unplugged while painted.
- Anyone with another firmware version, or another Ducky mouse: what `tools/probe.py
  --send "12 20" --send "52 28" --send "52 40"` answers. Those three only read.
- Where the static mode's color lives.

Open an issue here with what you find. The owner has the mouse and can try things on it.

## Disclaimer and license

This is an independent project. It is not affiliated with, endorsed by or supported by
DuckyChannel International Co., Ltd. Ducky's names and marks belong to their owner and are
used here only to say which mouse this is about. Sending commands to your mouse is at your
own risk.

[MIT](LICENSE), except [openrgb-sample/](openrgb-sample/), which is
[GPL-2.0-or-later](openrgb-sample/LICENSE) like OpenRGB. The facts about the device are not
anyone's to license; use them however you like.
