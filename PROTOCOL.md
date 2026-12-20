# Lighting and DPI protocol of the Ducky Secret M Retro

How to drive the lights of a Ducky Secret M Retro mouse over USB, and how to read and set
its DPI steps. The mouse is set up with button shortcuts. Its quick start guide mentions no
software, and there was none to watch: the commands here were found by trying them.

It was worked out on 2026-12-19 on one mouse, firmware `V1.00.07`, by sending packets from
Linux and watching the lights by eye and with a webcam. Every packet sent and every reply is
in [captures/probe.log](captures/probe.log). The example exchanges on this page are real:
`tools/check-docs.py` checks each one against that log.

What has not been checked on the mouse is in one place:
[Not verified on hardware](#not-verified-on-hardware). What must not be tried is under
[Do not send](#do-not-send).

The packet shape and the first commands to try came from OpenRGB's driver for the Ducky One
Series keyboards. The mouse speaks a subset of that protocol. [OPENRGB.md](OPENRGB.md) lines
the two up.

## The device

| | |
| --- | --- |
| Bus | USB, wired |
| Vendor ID | `0x3233` (DuckyChannel International Co., Ltd.) |
| Product ID | `0x000B` |
| Product string | `Ducky Secret M Retro` |
| Firmware | `V1.00.07`, read with `12 20`. The only version tried |
| Command interface | 1, HID, vendor defined |
| HID usage page / usage | `0xFF00` / `0x01` |
| Reports | one 64-byte output report and one 64-byte input report, no report IDs |
| Endpoints | `0x04` interrupt OUT, `0x83` interrupt IN, 64 bytes each |

The mouse has three HID interfaces under the one ID:

| Interface | What it is |
| --- | --- |
| 0 | The mouse: buttons, movement, wheel. 8-byte input reports |
| 1 | The command interface. Everything on this page |
| 2 | System, consumer and keyboard keys, with report IDs. Not used here |

[device/](device/) has the `lsusb -v` output and the three report descriptors, raw and
decoded.

## Reports

Every command is one 64-byte report to interface 1. The mouse answers each one with one
64-byte report.

| Byte | Meaning |
| --- | --- |
| 0 | command |
| 1 | sub-command |
| 2 | a count or an index for some commands, otherwise 0 |
| 3 | 0 in everything that was sent |
| 4–63 | the command's data, zero-filled |

There are no report IDs. With hidapi, `hid_write` takes 65 bytes: a zero, then the report.
Writing to a Linux hidraw node is the same. Read the reply with `hid_read_timeout` or by
reading the node: 64 bytes, no ID in front.

### Replies

An accepted command comes back with its bytes 0 and 1. Some replies echo more:

| Command | What the reply holds |
| --- | --- |
| reads (`12`, `40`, `52`) | bytes 0–2 echoed, data from byte 4 |
| `41 xx`, `50 55` | bytes 0–1, rest zero |
| `51 28`, `51 10` | bytes 0–1, rest zero. The value written is not echoed |
| `51 40`, `51 01`, `51 18`–`51 22` | the whole report as the mouse now holds it |
| `51 00` | bytes 0–1, and in byte 4 the value the `51 00` before it wrote |
| `C0 00`, `C0 F0` | bytes 0–1, rest zero |
| `C0 01` | bytes 0–2: the count comes back |

A refused command comes back as `FF AA 00 00`, then bytes 0–2 of what was sent, then zeros:

```
config  -> 51 2b 02 00 03 31 00 ff ff ff 00 00 ff
        <- ff aa 00 00 51 2b 02
```

Byte 3 of every refused command was zero, so whether the refusal echoes it too is not
known. The data from byte 4 on is not echoed.

The mouse refuses for three different reasons with the same reply: a sub-command it does not
have, a value it does not take, and a command sent in the wrong [session](#sessions).

### Timing

From the timestamps in the log, which are good to about a millisecond. Only the 989
exchanges `probe.py` made have a time for the request and for the reply; the 293 made by
`camshots.py` have one time for both.

| Command | Timed | Time to the reply |
| --- | --- | --- |
| reads, `51` writes, paint commands, `41 01`, refusals | 971 | 0–3 ms |
| `41 00` | 12 | 11–12 ms nine times, 2–3 ms three times |
| `41 02` | 3 | 12 ms twice, 2 ms once |
| `50 55` | 3 | 54, 55 and 56 ms |

The log's packets were at least 30 ms apart. Retroglow ([Sources](#sources)) sends each
report as soon as the one before is answered and adds no delays.

### Nothing arrives unasked

The mouse sends nothing on interface 1 on its own. Pressing its DPI button or its lighting
shortcuts produces no report on any interface: the only way to learn of a change is to read
the setting again ([captures/watch.log](captures/watch.log) was made that way).

If two programs talk to the mouse at once, each can read the other's reply. Match a reply to
its request by bytes 0–1, or by `FF AA` and bytes 4–5.

## Sessions

The mouse is in one of three states. `41 xx` moves between them.

| State | Entered with | What the mouse does |
| --- | --- | --- |
| no session | `41 00`, or power on | Runs its saved lighting mode. Refuses writes |
| config session | `41 01` | Takes settings. They show at once and last until the session ends, unless they are saved |
| paint mode | `41 02` | Its lights go dark and take colors from `C0` commands |

```
idle    -> 41 01
        <- 41 01
config  -> 41 00
        <- 41 00
idle    -> 41 02
        <- 41 02
paint   -> 41 00
        <- 41 00
```

**`41 00` puts back what is saved.** Leaving a config session drops every setting that was
not saved: the lighting mode and the DPI step both went back. Leaving paint mode brings the
saved lighting mode back.

What each state takes:

| | no session | config session | paint mode |
| --- | --- | --- | --- |
| reads `12`, `40`, `52` | answered | answered | answered |
| `51` writes | `51 28` refused, the rest not tried | taken | not tried |
| `50 55` save | not tried | taken | not tried |
| `C0` paint commands | `C0 01` and `C0 F0` refused | `C0 01` refused | taken |

Moves that are in the log: no session to config, no session to paint, config to no session,
config to paint, paint to no session, and `41 01` sent again inside a config session (it is
accepted; whether it drops unsaved settings was not looked at).

```
config  -> 41 02
        <- 41 02
config  -> 41 01
        <- 41 01
```

Moves that are not in the log: `41 01` from paint mode, `41 02` sent again in paint mode,
and `41 00` with no session open. See
[Not verified on hardware](#not-verified-on-hardware) for what is known about the first.

**No read tells the three states apart.** `12 01`, `12 02`, `40 00`, `40 60`, `40 62`,
`40 63`, `52 00` and `52 F0` answer the same in all three. One command does tell paint mode
from the rest: a paint command that names no lights is accepted in paint mode and refused
elsewhere, and changes nothing.

```
paint   -> c0 01
        <- c0 01
idle    -> c0 01
        <- ff aa 00 00 c0 01
config  -> c0 01
        <- ff aa 00 00 c0 01
```

## Commands

| Packet | What it does | State needed |
| --- | --- | --- |
| `12 20` | Read the firmware version | any |
| `12 00` | Read a device information block | any |
| `41 00` | Leave the session. The mouse goes back to what it has saved | any |
| `41 01` | Open a config session | any |
| `41 02` | Enter paint mode. The lights go dark | any |
| `52 28` | Read the lighting mode | any |
| `51 28 00 00 <mode>` | Set the lighting mode | config |
| `50 55` | Save the settings as they stand | config |
| `52 40` | Read the DPI block | any |
| `51 40 00 00 <block>` | Write the DPI block | config |
| `C0 F0 00 00 01` | Make each paint command show at once | paint |
| `C0 00 00 00 <R> <G> <B>` | Paint every light one color | paint |
| `C0 01 <n> 00` + n × `<position> <R> <G> <B>` | Paint lights one by one | paint |
| `51 00 00 00 <value>` | Drops the session's unsaved settings. [Not understood](#51-00) | config |

"Any" means it was seen to work in the states it was tried in; the table under
[Sessions](#sessions) says which those were.

### Device queries

`12 20` reads the firmware version: UTF-16, low byte first, from byte 8 of the reply, ended
by a zero. Byte 4 is `1A`; what it counts is not known.

```
idle    -> 12 20
        <- 12 20 00 00 1a 00 00 00 56 00 31 00 2e 00 30 00 30 00 2e 00 30 00 37 00 00 00 00 00 00 00 00 00 00 00 ff..
```

That is `V1.00.07`. (`ff..` means the rest of the report is `FF`.)

`12 00` returns a block that holds the model code `MU0505` in ASCII at bytes 42–47. Bytes
12–13 are `33 32`, the vendor ID low byte first, followed by `0A 00`. The rest is not
understood.

```
idle    -> 12 00
        <- 12 00 00 00 04 00 00 00 00 00 00 00 33 32 0a 00 00 80 08 04 ff ff ff ff 01 00 00 00 ff ff ff ff 70 01 00 00 00 02 e7 00 00 02 4d 55 30 35 30 35 00 00 00 00 ff ff ff ff
```

### Lighting modes

The mouse has five lighting modes of its own. `52 28` reads the one in use from byte 4.
`51 28 00 00 <mode>` sets it, inside a config session, and the lights change at once.

| Code | Mode | What the manual calls it |
| --- | --- | --- |
| `00` | the colors cycle | Color Cycle Mode |
| `01` | the lights fade in and out | Breathe Mode |
| `02` | the lights come on when a button is clicked | Interactive Mode |
| `03` | one steady color | Static Color Mode |
| `04` | off. The DPI indicator stays on | OFF |

The codes are in the order the mouse's own shortcut (DPI button + middle click) steps
through them. That is how they were found: `52 28` was polled while the shortcut was
pressed, and it read `01`, `02`, `03`, `04`, `00`, `01`.

```
idle    -> 52 28
        <- 52 28 00 00 01
idle    -> 51 28 00 00 03
        <- ff aa 00 00 51 28
config  -> 51 28 00 00 03
        <- 51 28
config  -> 52 28
        <- 52 28 00 00 03
```

Inside a config session `52 28` reads the mode that is showing, saved or not. Outside one it
reads the saved mode. In paint mode it still reads the saved mode, though the lights show
what was painted.

Mode values `05`, `06`, `B0` and `FE` are refused. `B0` and `FE` are the keyboards' "custom
colors" and "off".

```
config  -> 51 28 00 00 05
        <- ff aa 00 00 51 28
config  -> 51 28 00 00 fe
        <- ff aa 00 00 51 28
```

No command was found that sets the color of the static mode, or the speed or brightness of
any mode. See [Not found](#not-found).

### Saving

`50 55`, inside a config session, writes the settings as they stand to the mouse's own
storage. It takes about 55 ms. After it, `41 00` no longer undoes them, and they are what
the mouse comes back to after `41 00` from any state.

The whole sequence to change the mode for good, as it is in the log:

```
idle    -> 41 01
        <- 41 01
config  -> 51 28 00 00 03
        <- 51 28
config  -> 50 55
        <- 50 55
config  -> 41 00
        <- 41 00
idle    -> 52 28
        <- 52 28 00 00 03
```

`50 55` takes no argument, so it saves the session's settings as a whole, not one of them.
It was seen to keep the lighting mode and the DPI step, and was sent three times in all.
That a saved setting is still there after the mouse is unplugged is expected and was
[not tested](#not-verified-on-hardware).

No other `50` sub-command was sent. [Do not send](#do-not-send) says why.

### Painting

Paint mode is how a program shows its own colors. It is what OpenRGB calls direct mode.

1. `41 02` enters paint mode. Every light goes dark, the DPI indicator too.
2. `C0 F0 00 00 01` makes each later paint command show as soon as it arrives. OpenRGB's
   keyboard driver calls it a commit with auto-refresh on. It was sent before every command
   in the log that painted a light, so what a paint command does without it is not known.
3. Paint.

```
idle    -> 41 02
        <- 41 02
paint   -> c0 f0 00 00 01
        <- c0 f0
```

`C0 00 00 00 <R> <G> <B>` fills every light:

```
paint   -> c0 00 00 00 00 00 ff
        <- c0
```

`C0 01 <n> 00`, then four bytes for each of `n` lights: position, red, green, blue. A light
that is not named keeps its color.

```
paint   -> c0 01 02 00 00 00 00 ff 01 00 ff 00
        <- c0 01 02
```

That paints position 0 blue and position 1 green. A 64-byte report has room for 15 lights.
The log never has more than two in one report. Retroglow sends all ten of the mouse's lights
in one; there is no capture of that here.

Colors are plain 8-bit red, green, blue, in that order. There is no brightness setting:
scale the color.

A painted color stays until the mouse leaves paint mode. It is not stored. In the log a
painted light was never left alone for more than 2.3 seconds before the next command, so
the log does not show whether paint mode ends by itself after a while. What the mouse shows
after it has been unplugged and plugged back in is
[not verified](#not-verified-on-hardware) either.

### Light positions

Ten positions light something. The scroll wheel has one light. The two side strips are one
light guide that wraps around the back of the mouse, lit from five places, so a position
near the back shows on both sides. The DPI indicator on the underside is four segments.

| Position | Where | Seen from the thumb-button side | Seen from the other side |
| --- | --- | --- | --- |
| `0` | scroll wheel | lit | lit |
| `1` | strip, the end on the thumb-button side | bright | dim |
| `2` | strip, thumb-button side | bright | dim |
| `4` | strip, around the back | bright | bright |
| `5` | strip, far side | dim | bright |
| `6` | strip, the front end of the far side | faint | bright |
| `7`, `8`, `9`, `10` | the four segments of the DPI indicator, underside | | |
| `3`, `11`–`23` | nothing seen | | |

```
            front
        .-----------.
        |    [0]    |      0      scroll wheel
        |           |
 thumb  |           |
 side   |1         6|      1 2 4 5 6   the strip, from the thumb-side
        |2         5|                  end round the back to the far side
        '.___ 4 ___.'
            back

 underside:  [10][9][8][7]   the DPI indicator, four segments in a row.
                             At step 2 the mouse lights 7 and 8.
```

- Positions 0 to 23 were each painted alone and all 24 were accepted. Positions 0 to 21 were
  looked at from both sides. Positions 3, 7 to 23 were looked at from below. Positions 22
  and 23 were looked at only from below. Positions above 23 were not sent.
- The DPI indicator's segments are full-color lights, not fixed red ones. The mouse uses
  red for DPI and, by its manual, other colors for its other settings.
- **In paint mode the DPI indicator shows only what is painted on it.** `41 02` blanks it
  and `C0 00` fills it like any other light. A program that wants the DPI step shown while
  it paints has to read the step (`52 40`) and draw it on positions 7 to 10 itself.
- The photographs the map was drawn from are not in this repository: each has a hand or an
  arm in it.

### DPI

`52 40` reads the DPI block. `51 40 00 00 <block>` writes it back, inside a config session.

```
idle    -> 52 40
        <- 52 40 00 00 01 07 03 07 0b 0f 17 1f 31 03 07 0b 0f 17 1f 31 00 00 00 00 00 00 00 00 04 0a 10
```

| Reply byte | Value above | Meaning |
| --- | --- | --- |
| 4 | `01` | the step in use, counted from 0 |
| 5 | `07` | how many steps there are |
| 6–12 | `03 07 0b 0f 17 1f 31` | one value for each step |
| 13–19 | `03 07 0b 0f 17 1f 31` | the same seven values again |
| 20–27 | zeros | not known |
| 28–30 | `04 0a 10` | not known |

Byte 4 follows the DPI button. Polled while the button was pressed, it went `01`, `02`,
`03`, `04`, `05`, `06`, `00`, `01`: seven steps, wrapping.

What DPI each stored value stands for is
[not verified](#not-verified-on-hardware). So is why the table is there twice; one copy for
each axis is a guess.

To change the step, read the block, change byte 4, and send the whole block back as bytes 4
on of a `51 40`. The reply is the report echoed.

```
config  -> 51 40 00 00 02 07 03 07 0b 0f 17 1f 31 03 07 0b 0f 17 1f 31 00 00 00 00 00 00 00 00 04 0a 10
        <- 51 40 00 00 02 07 03 07 0b 0f 17 1f 31 03 07 0b 0f 17 1f 31 00 00 00 00 00 00 00 00 04 0a 10
```

All seven step numbers were written this way and accepted. Like any setting, the step lasts
only for the session unless `50 55` follows; after an unsaved change and `41 00`, `52 40`
read the old step again.

The log only ever wrote back the table it had just read. Writing other step values, or a
different number of steps, is [not verified](#not-verified-on-hardware).

`52 40` with a 1, 2 or 3 in byte 2 answers with zeros from byte 4, so byte 2 selects
something for this command; what is not known.

### 51 00

`51 00 00 00 <value>`, inside a config session, throws away the session's unsaved lighting
mode while the session stays open. With breathe saved and static set but not saved, the
webcam saw the steady red give way to changing colors within two seconds of a `51 00`,
`52 28` then read `01`, and in other runs a `51` write after it was still accepted. Whether
it drops other unsaved settings too was not looked at.

Its reply holds the value the `51 00` before it wrote, not the one just sent:

```
config  -> 51 00 00 00 02
        <- 51 00 00 00 01
config  -> 51 00 00 00 03
        <- 51 00 00 00 02
```

`52 00` read zeros before and after. Values 0 to 3 were written and nothing told them
apart. The keyboards' driver has a profile-select step in this family, and loading a profile
would look like this, but that is a guess. There is no reason to send it.

## Readable, not understood

These reads are answered. None was seen to change, except where noted. Replies are shown
from byte 4, without trailing zeros.

| Read | Reply from byte 4 |
| --- | --- |
| `52 00` | zeros |
| `52 01` | `FF` × 60 |
| `52 10` | zeros |
| `52 18` | `FF FF` |
| `52 19` | zeros |
| `52 20` | `FF` |
| `52 21` | `FF`, then `00 03` fifteen times |
| `52 22` | `C0 C0` |
| `52 F0` | `04` |
| `12 01` | `04 00 02` |
| `12 02` | `01` |
| `12 21`, `12 23`–`12 27` | `FF` × 60 |
| `12 22` | `04 00 80 00 07 00 00 00 71 01 00 00 FF FF FF EF 01`, zeros, `33 32 0B 00` at bytes 28–31 (the USB vendor and product ID), `FF` × 28, `A5 5A 1C` |
| `40 00` | `01` |
| `40 01` | `01 00`, then `19030611` in ASCII |
| `40 20` | `04 14 FF 00 00 00 3C 00 02` |
| `40 60`, `40 62` | zeros |
| `40 61` | `FF` × 40 |
| `40 63` | `B0` |

Every other sub-command of `12`, `40` and `52`, 00 to FF, was sent once and refused. The
`52` scan was run inside a config session and the other two outside one.

With 1, 2 or 3 in byte 2, the `52` reads echo that byte and answer the same as with 0,
with three exceptions. `52 40` answers zeros. `52 20` answers `03` in byte 4 where it had
`FF`. `52 21` answers `03 00` repeated from byte 4: its block without the leading `FF 00`.
`52 28` was among those tried and answered the mode each time. What byte 2 selects is not
known.

`40 20` did not change as the lighting mode was stepped through `00` to `03`. Its
`FF 00 00` may be the static mode's red; that was not confirmed.

The mouse's manual lists settings that must be stored somewhere and were not looked for:
report rate (125, 250, 500, 1000 Hz), lift-off distance (low, default, high, custom) and
angle snapping (off, on). Some of the blocks above may be those.

## Writable, not understood

Inside a config session these writes are accepted. None of them changed the color or the
brightness of the static mode, as measured by webcam. No session that made them was saved.
Most were written back to the value read before; `51 01` never was, and one run ended with
`51 18` and `51 22` still at zero. Those were left for `41 00` to drop, and none of the
seven was read again afterwards.

| Write | Values tried | Reply |
| --- | --- | --- |
| `51 01` | `00 00 FF 00 00 00 FF`, `00 FF 00 00 00 FF` | echo |
| `51 10` | `00`, `01`, `80` | bytes 0–1 only |
| `51 18` | `00 00`, `FF 00`, `FF FF` | echo |
| `51 19` | `00`, `01`, `80` | echo |
| `51 20` | `00`, `40`, `FF` | echo |
| `51 21` | `00`, `FF` in byte 4 | the block: the byte written, then the `00 03` pairs |
| `51 22` | `00 00`, `20 20`, `C0 00`, `00 C0`, `FF 00`, `FF FF`, `C0 C0` | echo |


## Refused

Inside a config session, besides the mode values above, the mouse refuses the commands the
keyboards use for stored effects and custom colors:

| Packet | What it is on the keyboards |
| --- | --- |
| `51 2B 02 00 ...` | effect entry: speed, direction, colors |
| `51 29 01 00 ...` | config header for custom colors |
| `51 30` | commit |
| `51 A8 <layer> 00 ...` | upload of per-key colors |
| `52 29`, `52 2B`, `52 30` | the reads that go with them |

```
config  -> 51 30
        <- ff aa 00 00 51 30
config  -> 52 29
        <- ff aa 00 00 52 29
```

## The mouse's own controls

From Ducky's quick start guide ([Sources](#sources)), with what was watched on this mouse:

| Shortcut | What the manual says | Watched |
| --- | --- | --- |
| DPI button | next DPI step | `52 40` byte 4 follows it |
| DPI + middle click | next lighting mode | `52 28` byte 4 follows it |
| DPI + scroll | adjust the color in static mode | no readable setting changed |
| DPI + double middle click | all lights on or off, the indicator too | no readable setting changed |
| DPI + right button | report rate | not tried |
| DPI + left button | lift-off distance | not tried |
| DPI + 4th button | angle snapping | not tried |

The mouse keeps the shortcuts to itself. In the run of
[captures/watch.log](captures/watch.log) in which DPI + scroll was tried, the computer saw
no wheel movement at all, only clicks of button 1. In that run the DPI step went up by
one.

## Not verified on hardware

Each of these is the current best reading. None has been checked on the mouse. This section
is the one place they are stated; the rest of the page links here.

### 1. What DPI the stored values stand for

| Step | Stored value | If DPI is (value + 1) × 100 | Ducky's manual |
| --- | --- | --- | --- |
| 1 | `03` | 400 | 400 |
| 2 | `07` | 800 | 800 (default) |
| 3 | `0B` | 1200 | 1200 |
| 4 | `0F` | 1600 | 1600 |
| 5 | `17` | 2400 | 3200 |
| 6 | `1F` | 3200 | 9600 |
| 7 | `31` | 5000 | 16000 |

**Status: not measured.** The first four steps fit (value + 1) × 100 and the manual both.
The top three do not agree: either the rule is wrong above 1600, or this firmware's table
differs from the manual. A measurement (counts over a known distance at each step, with
`tools/dpi-swipe.py`) is planned and has not been done.

Until it is, treat the stored values as opaque. Changing the step is safe to rely on.
Writing new values is not: it was never done, the rule for turning a DPI into a value is the
unverified one above, and nothing here says which values the sensor accepts.

### 2. What the DPI indicator shows for steps 5 to 7

**Status: not observed.** Step 2 was seen to light two segments, positions 7 and 8. Steps 5
to 7 on four segments were not photographed in a way that can be read. The manual's drawing
shows one more segment for each of steps 1 to 4, starting from the same end, and then one
fewer from that end for each step after:

| Step | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Position 7 | on | on | on | on | off | off | off |
| Position 8 | off | on | on | on | on | off | off |
| Position 9 | off | off | on | on | on | on | off |
| Position 10 | off | off | off | on | on | on | on |

Only the step 2 column has been seen on the mouse. The rest is the manual's drawing mapped
onto the positions, on the assumption that it fills from position 7.

### 3. What happens to a painted color when the mouse is unplugged

**Status: not tested.** Expected: the color is lost and the mouse comes back in its saved
lighting mode, outside any session. Paint mode has no save command and `50 55` is a config
session command.

### 4. Other things that are thought to be so

- **`41 01` from paint mode.** Not in probe.log. One run of `tools/dpi-swipe.py`, which
  stops at the first refusal, sent `41 01`, `51 40`, `50 55`, `41 00` to a mouse that had
  been in paint mode for 30 seconds, and did not stop. Its output is not in
  [captures/](captures/) because it has no packet bytes in it. Retroglow is written to do the
  same whenever a setting changes while it is painting, and treats `41 01` as the end of
  paint mode. What the lights did at that moment was not recorded. A program that wants to
  stay inside what the capture shows can send `41 00` first.
- **Whether paint mode ends by itself.** The longest a painted light was left alone in
  probe.log is 2.3 seconds. The `dpi-swipe.py` run above left a white fill for 30 seconds;
  nobody wrote down whether it was still white at the end.
- **That saved settings survive unplugging.** Expected. Not tested.
- **Painting more than two lights in one report.** See [Painting](#painting).
- **`C0` paint commands without `C0 F0 00 00 01` first.** Never sent.
- **`50 55` outside a config session**, and anything but reads and paint commands inside
  paint mode. Never sent.
- **A `51 40` with a changed table.** See 1.
- **Any other firmware version**, and any other Ducky mouse.
- **macOS.** The log is from Linux. Retroglow has since driven this mouse from macOS 27 on
  Apple silicon, through hidapi 0.15. The reads `12 20`, `52 28` and `52 40` were answered
  with the firmware version, mode and DPI table the log has, and the owner saw mode `04`
  (off) and mode `01` (breathe) take effect. Painting from macOS has not been watched, and
  no packet log was kept there.
- **Windows.** Retroglow has driven this mouse from Windows 11 in a virtual machine, the
  mouse passed through over USB, with hidapi's own Windows backend. Its window read the
  firmware version and the DPI table, and a webcam saw the modes off, static and breathe,
  a painted color at two brightnesses, and the lights go dark again. A change of DPI step
  was read back. No packet log was kept there, and no Windows PC without a virtual machine
  was tried.

## Not found

- **Where the static mode's color is stored.** No readable setting changed when the
  DPI + scroll shortcut was used, and the light measured red before and after, so it is not
  certain the shortcut did anything. Seven settings were written with other values
  ([Writable, not understood](#writable-not-understood)) and none changed the color. `40 20`
  holds `FF 00 00`, which would be red.
- **The switch for all lights on or off** (DPI + double middle click). No readable setting
  changed.
- **Speed and brightness** of the mouse's own modes.

So the only way found to show a chosen color is to paint it.

## Do not send

Two things were left alone on purpose. Leave them alone too unless you have a firmware image
for this mouse and a way to write it.

- **Any `50 xx` other than `50 55`.** On the keyboards this family manages profiles. An
  unknown member could erase one, or the settings the mouse needs to work.
- **Top-level commands that are not on this page.** Only `12`, `40`, `41`, `50`, `51`, `52`
  and `C0` were ever sent as byte 0. The keyboards have a command that restarts the device
  into its firmware updater. Nobody has a firmware image for this mouse to recover with, so
  no scan of byte 0 was run. That includes `42`, which OpenRGB's keyboard driver sends when
  it starts.

Within `41`, only `00`, `01` and `02` were sent.

## Sources

- **This mouse**: [captures/](captures/), [vectors/](vectors/), [device/](device/).
- **Ducky's quick start guide** for the Secret M Retro, one page, dated 2021-09-23. It is
  Ducky's and is not copied here. It was found in the Internet Archive's copy of Ducky's
  site:
  <https://web.archive.org/web/20240715215235/https://www.duckychannel.com.tw/upload/2022_11_302/2022113010342698fahjn0F1.pdf>
- **OpenRGB**, `Controllers/DuckyKeyboardController/DuckyOneSeriesController/`, at commit
  `b387c49f` (2026-12-18), for the packet shape. [OPENRGB.md](OPENRGB.md) has the details.
- **Retroglow**, <https://github.com/Kombuchelada/retroglow>, a program for this mouse on
  Linux, macOS and Windows, built on this protocol. Where this page says what Retroglow
  does, it means the code in `engine/src/protocol.rs` and `engine/src/mouse.rs` at commit
  [`be1d198`](https://github.com/Kombuchelada/retroglow/tree/be1d198b0d3119213808a6b2312437cfd0ed8094/engine/src).
