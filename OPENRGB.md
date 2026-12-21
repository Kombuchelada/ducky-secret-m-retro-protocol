# Notes for adding this mouse to OpenRGB

For whoever writes the OpenRGB controller. This page lines the mouse's protocol
([PROTOCOL.md](PROTOCOL.md)) up against what OpenRGB already has, so you can see how much is
shared and what is different.

**This page and the sample are not a submission.** OpenRGB's
[contributing guide](https://gitlab.com/CalcProgrammer1/OpenRGB/-/blob/master/CONTRIBUTING.md)
does not accept AI-generated submissions, and this repository was written with an AI
assistant ([README](README.md#how-this-was-made)). This page gives the facts about the
device, and [openrgb-sample/](openrgb-sample/) has a sample controller built from them. The
controller that goes to OpenRGB has to be written, understood and tested by a person.

OpenRGB references are to `master` at commit `b387c49f` (2026-12-18).

## Where it stands in OpenRGB

- Not supported. No detector lists vendor ID `0x3233`.
- It has been asked for:
  [#6206](https://gitlab.com/CalcProgrammer1/OpenRGB/-/issues/6206), opened by this
  repository's owner on 2026-12-20, points here. It is the place to say you are working on
  a controller, or to ask the owner to try something on the mouse.
- The other issues with "Ducky" in the title, nine on 2026-12-19, are all about keyboards.
  Two of those are open requests for keyboards under the same vendor ID, `0x3233`:
  [#5263](https://gitlab.com/CalcProgrammer1/OpenRGB/-/issues/5263), the Ducky One 3
  (`3233:1311`), and [#4547](https://gitlab.com/CalcProgrammer1/OpenRGB/-/issues/4547), the
  Ducky Zero 6108 (`3233:0021`). Whether they speak this protocol is not known: nothing
  here was tried on one.

## It's the Ducky One Series family

`Controllers/DuckyKeyboardController/DuckyOneSeriesController/` drives the Ducky One Series
RGB keyboard (DKON1708ST, `04D9:0245`). It has five files:

```
DuckyOneSeriesController.h
DuckyOneSeriesController.cpp
DuckyOneSeriesControllerDetect.cpp
RGBController_DuckyOneSeries.h
RGBController_DuckyOneSeries.cpp
```

The mouse takes the same reports for everything it has:

| This repository | In `DuckyOneSeriesController` |
| --- | --- |
| 64-byte reports, no report ID, a zero in front for `hid_write` | `DUCKY_ONE_SERIES_REPORT_SIZE`, `SendReport()` |
| Command interface 1, usage page `0xFF00` | `REGISTER_HID_DETECTOR_IP(..., 1, 0xFF00)` in the detector |
| Refusal `FF AA` | `ReadResponse()` |
| `12 20`, firmware version, UTF-16 from byte 8 | `GetFirmwareVersion()` |
| `41 00`, `41 01`, `41 02` | `DUCKY_RPT_MODE_SELECT` with `DUCKY_MODE_LEAVE_ALL`, `DUCKY_MODE_CONFIG_SESSION`, `DUCKY_MODE_PAINT`: `LeaveAllModes()`, `EnterConfigSession()`, `EnterPaintMode()` |
| `51 28 00 00 <mode>` | step 2 of `SetEffect()` |
| `50 55` | `SaveActiveProfile()` |
| `C0 F0 00 00 01` | the last report of `EnterPaintMode()` |
| `C0 00 00 00 <R> <G> <B>` | `PaintFill()` |
| `C0 01 <n> 00` + n × `<position> <R> <G> <B>`, 15 to a report | `PaintKeys()`, `DUCKY_PAINT_MAX_KEYS_PER_REPORT` |
| `40 63`, `52 00`, `52 01 01`, `52 28` are answered | steps 2, 4, 5 and 7 of `RunInitSequence()` |

So the transport and the paint commands can be shared or copied. The effects, the saving of
colors and the start-up sequence cannot.

The older driver in the folder above, `DuckyKeyboardController.cpp` (Shine 7 and One 2 RGB,
`04D9:0348` and `04D9:0356`), sends other commands (`56 81`, `56 83`) and was not compared.

## What's different on the mouse

### Do not add the mouse's ID to the keyboard's detector

`DuckyOneSeriesController`'s constructor runs `RunInitSequence()`. Its first report is
`42 00 ...`, an event subscription. Command `42` has never been sent to this mouse, on
purpose: see [Do not send](PROTOCOL.md#do-not-send). Its step 6, `52 29 01`, is a read the
mouse does not have (`52 29` is refused). Everything after start-up would go wrong too:
the effect codes mean other things.

### IDs

| | Keyboard | Mouse |
| --- | --- | --- |
| Vendor ID | `0x04D9` (`DUCKY_VID`, which is Holtek's) | `0x3233`, Ducky's own |
| Product ID | `0x0245` | `0x000B` |
| Interface, usage page | 1, `0xFF00` | 1, `0xFF00`, usage `0x01` |

Interface 1 has one top-level collection, so matching the interface and the usage page is
enough. The sample registers with `REGISTER_HID_DETECTOR_IPU` and gives the usage as well.

The keyboard's detector warns that the firmware-updater IDs (product ID + `0x1000`) speak a
different protocol and must never be matched. Whether the mouse has such an ID is not
known. Match `0x000B` and nothing else.

### The effect codes

The byte after `51 28 00 00` means something different:

| Value | Keyboard (`DUCKY_EFFECT_*`) | Mouse |
| --- | --- | --- |
| `00` | Static | color cycle |
| `01` | Full Random | breathe |
| `02` | Breathing | interactive |
| `03` | Color Cycle | static |
| `04` | Reactive | off |
| `05` | Color Wave | refused |
| `06` | Aurora | refused |
| `07`–`09` | Ripple, Rain, Snake | not tried |
| `B0` | Custom Per Key | refused |
| `FE` | Off | refused |

`StopAnimation()` sends `41 01`, then `51 28 00 00 FE`. The mouse refuses the second. The
keyboard needs it before painting ("0xC0 paint ops require no animation running"). The
mouse does not: `41 02` was sent seven times while its breathe or static mode was running,
and painting worked each time. `SetOff()` is `StopAnimation()`, so it does nothing here; the
mouse's off is mode `04`.

### No effect settings

Steps 3 and 5 of `SetEffect()` carry the speed, direction and colors of an effect: the
`51 2B` effect entry and the `51 28 00 00 E1 ...` activate report. The mouse refuses `51 2B`.
The `E1` form was not tried. The mouse's five modes take nothing from the computer: no
color, no speed, no brightness. See [Not found](PROTOCOL.md#not-found).

### No stored colors

The keyboard saves a Direct frame or a Static color by uploading it as the custom per-key
mode `B0`: `SendPerKeyColors()`, `SendPerKeyFill()`, `SendMultiLayer()` (`51 A8`),
`SendCommit()` (`51 30`), and the `51 29` header. The mouse refuses `51 29`, `51 30`, `51 A8`
and mode `B0`. On the mouse a painted color cannot be saved. `50 55` saves which of the five
modes runs, and the DPI step.

### A painted frame ends with paint mode

The keyboard driver's comment says the painted frame "survives leaving paint mode". On the
mouse `41 00` puts the saved lighting mode back on the lights at once. To keep a painted
color the mouse has to stay in paint mode.

The keyboard's destructor leaves the session as it is, so that closing OpenRGB does not wipe
the frame. The same choice suits the mouse.

### Sessions

The keyboard driver's comments say that paint mode "silences the 0x50/0x51 family", and
that selecting the config session takes the device out of paint mode. `EnsureConfigSession()`
therefore sends `41 00`, waits, and then sends `41 01`.

For the mouse, `51` writes in paint mode were not tried, and `41 01` from paint mode is not
in the capture: see [Not verified on hardware](PROTOCOL.md#not-verified-on-hardware). Going
through `41 00` first, as the keyboard driver does, uses only moves the capture has.

One thing the keyboard driver has no need of: the mouse may already be in paint mode when
the controller starts, left there by an earlier run or by another program, and no read says
so. `C0 01 00 00`, a paint command for no lights, is accepted only in paint mode and
changes nothing. See [Sessions](PROTOCOL.md#sessions).

### Start-up

Nothing has to be sent before the mouse takes commands. `RunInitSequence()`'s event
subscription has no use on the mouse that was found: it sends nothing unasked, on any
interface, when its buttons change a setting.

A controller can start with reads alone and leave the lights as they are. The sample sends
`12 20` to check that the mouse answers and `52 28` to learn the saved mode.

### Delays

The keyboard driver sleeps 5 to 50 ms between reports and waits 100 ms for a reply. The
capture's reports were at least 30 ms apart, so it does not show how fast the mouse can be
driven. Replies came in 3 ms or less, except `41 00` and `41 02` (up to 12 ms) and `50 55`
(up to 56 ms). Retroglow sends each report when the one before is answered, with no sleeps.
The sample does the same and waits up to 500 ms for a reply.

### The lights

10 lights, not 120, and their positions in a paint command are not 0 to 9:

| Light | Position |
| --- | --- |
| Scroll wheel | `0` |
| Side strip, five places | `1`, `2`, `4`, `5`, `6` |
| DPI indicator, four segments | `7`, `8`, `9`, `10` |

Position `3` lights nothing. See [Light positions](PROTOCOL.md#light-positions).

### DPI

The keyboards have nothing like it and OpenRGB has no place for it. It matters to a lighting
controller in one way: the DPI indicator's four segments are lights like the others, and
`41 02` blanks them. In Direct mode the mouse no longer shows its DPI step unless the
controller draws it.

## What a mouse controller would expose

**Detection.** Vendor `0x3233`, product `0x000B`, interface 1, usage page `0xFF00`. Device
type `DEVICE_TYPE_MOUSE`.

**Zones and LEDs.**

| Zone | Type | LEDs | Paint positions |
| --- | --- | --- | --- |
| Scroll Wheel | `ZONE_TYPE_SINGLE` | 1 | `0` |
| Side Strip | `ZONE_TYPE_LINEAR` | 5 | `1`, `2`, `4`, `5`, `6` |
| DPI Indicator | `ZONE_TYPE_LINEAR` | 4 | `7`, `8`, `9`, `10` |

The strip is one light guide around the back of the mouse, lit from five places. Each place
spreads into its neighbours, and the ones near the back show on both sides.

**Modes.**

| OpenRGB mode | On the mouse | Colors | Saved |
| --- | --- | --- | --- |
| Direct | paint mode, `C0 01` | per LED | cannot be |
| Spectrum Cycle | mode `00` | none | `50 55` |
| Breathing | mode `01` | none | `50 55` |
| Reactive | mode `02` | none | `50 55` |
| Static | mode `03` | none: the color is whatever the mouse has stored | `50 55` |
| Off | mode `04` | none | `50 55` |

**Direct.** `41 02`, `C0 F0 00 00 01`, then one `C0 01` report for each update. Ten lights
fit in one report.

**A mode of the mouse's own.** `41 01`, `51 28 00 00 <mode>`. The lights change at once. The
mode lasts until the session ends.

**Save.** `50 55` in the same session, then `41 00`.

## Things to settle while writing it

- **Save by hand or save always.** The sample marks the five modes `MODE_FLAG_MANUAL_SAVE`,
  as the keyboard driver does: picking a mode sends `41 01` and `51 28` and leaves the
  session open, and "Save To Device" sends `50 55` and `41 00`. An unsaved mode is dropped by
  the next `41 00`, and the config session stays open after OpenRGB closes. The other way is
  `MODE_FLAG_AUTOMATIC_SAVE` with `41 01`, `51 28`, `50 55`, `41 00` on every change. That is
  what Retroglow and `tools/mouse-rgb.py` do, and the mouse's own shortcut saves each change
  too. It costs a write to the mouse's storage each time.
- **What the mouse's shortcuts do while a config session is open or while it is painted.**
  Not looked at.
- **Ten lights in one report.** Not in the capture, which has at most two.
  [openrgb-sample/README.md](openrgb-sample/README.md) says what the sample does and what
  the alternative is.
- **`41 01` straight from paint mode**, or `41 00` first. See above.
- **"Static" with a color.** The keyboard driver's Static mode paints: `SetStatic()` is
  `EnterPaintMode()` and `PaintFill()`. The same can be done on the mouse, and OpenRGB users
  expect Static to take a color. It could not be saved. The sample instead offers the
  mouse's own static mode, with no color, under that name.
- **The DPI indicator in Direct mode.** The sample gives it to the user as a zone. A
  controller could instead keep it for the DPI step: read `52 40` and draw the step. It
  would have to poll, since the mouse does not report a button press, and the picture for
  steps 5 to 7 is [not verified](PROTOCOL.md#not-verified-on-hardware).
- **Which firmware to accept.** Only `V1.00.07` was seen. The sample takes any mouse that
  answers `12 20`.
- **Where it lives.** The sample is its own folder, `Controllers/DuckySecretMRetroController/`.
  It could sit beside the keyboard driver, or share its transport.
- **Other programs.** Retroglow, or anything else that talks to interface 1, will read
  replies meant for OpenRGB and the other way around. The sample matches each reply to its
  request and throws away what does not match; it cannot stop another program changing the
  session under it. It asks again whether the mouse is in paint mode only after a paint
  command is refused.
- **macOS.** Retroglow has driven this mouse there through hidapi 0.15: reads, and the
  modes off and breathe ([PROTOCOL.md](PROTOCOL.md#not-verified-on-hardware)). What it
  did, for what it is worth to a controller: `hid_write` of 65 bytes with a zero in front,
  and the interface opened without exclusive access (`hid_darwin_set_open_exclusive(0)`).
  hidapi lists the command interface there with usage page `0xFF00` and usage `0x01`. That
  page by itself does not pick out the mouse: a MacBook's own keyboard and trackpad have
  it too. OpenRGB's detector macros match the vendor and product ID as well, so this only
  matters to code that does its own search.
- **Windows.** Retroglow has driven this mouse from Windows 11 in a virtual machine, with
  hidapi's own Windows backend: reads, three of the modes, painting, and a DPI step
  ([PROTOCOL.md](PROTOCOL.md#not-verified-on-hardware)). It writes and reads the same way
  as on macOS.

## Checking your work

- [vectors/protocol-vectors.txt](vectors/protocol-vectors.txt) has 117 named exchanges, byte
  for byte as the mouse gave them. [vectors/all-exchanges.txt](vectors/all-exchanges.txt) has
  every different exchange in the capture, 937 of them, with the session state each was
  sent in.
- [openrgb-sample/test/check-reports.cpp](openrgb-sample/test/check-reports.cpp) runs the
  sample's driver against a stand-in for hidapi that answers from those files and fails on
  any report the capture does not have. It can be pointed at another driver with the same
  public functions.
- [openrgb-sample/test/build-in-openrgb.sh](openrgb-sample/test/build-in-openrgb.sh) builds
  OpenRGB at the commit above with the sample inside, in Docker.
- [tools/](tools/) has the scripts the protocol was found with. `tools/mouse-rgb.py` is the
  quickest way to see a command work on a real mouse on Linux.
- Before trying anything that is not on these pages, read
  [Do not send](PROTOCOL.md#do-not-send).
