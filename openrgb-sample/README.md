# Sample OpenRGB controller for the Ducky Secret M Retro

A starting point for whoever adds this mouse to OpenRGB. It is a complete controller in
OpenRGB's layout and style: detector, driver and `RGBController`.

**Read this before you use it.**

- **It was written by an AI assistant** (Claude), directed by this repository's owner.
- **OpenRGB does not accept AI-generated submissions.** Its
  [contributing guide](https://gitlab.com/CalcProgrammer1/OpenRGB/-/blob/master/CONTRIBUTING.md)
  says so, and says that you are expected to fully understand and have manually vetted
  whatever you submit. So this is not a merge request waiting to be opened. It is a
  reference to read next to [PROTOCOL.md](../PROTOCOL.md) while you write your own. If you
  maintain OpenRGB and would rather nobody started from this, that is your call to make and
  this page says plainly what it is.
- **It has never been run against a mouse.** See what was and was not checked below.

## What's here

| File | What it is |
| --- | --- |
| `Controllers/DuckySecretMRetroController/DuckySecretMRetroController.{h,cpp}` | The driver: reads the firmware version and the saved mode, keeps track of the mouse's session, builds and sends the reports. It depends only on hidapi |
| `Controllers/DuckySecretMRetroController/DuckySecretMRetroControllerDetect.cpp` | The detector, registered for `3233:000B`, interface 1, usage page `0xFF00`, usage `0x01` |
| `Controllers/DuckySecretMRetroController/RGBController_DuckySecretMRetro.{h,cpp}` | The `RGBController`: three zones, ten LEDs, Direct and the mouse's five modes |
| `test/check-reports.cpp`, `test/fake/hidapi.h`, `test/run.sh` | Runs the driver against a stand-in for hidapi that answers the way the real mouse did, and compares every report with the vectors |
| `test/Dockerfile`, `test/build-in-openrgb.sh` | Builds OpenRGB with the sample added, in Docker |
| `LICENSE` | GPL-2.0, OpenRGB's license, which the sample's files carry (`GPL-2.0-or-later`). The rest of this repository is MIT |

## What was checked

- **The bytes, and the state they are sent in.** `test/run.sh` runs the driver with hidapi
  replaced by a replay of the capture. The stand-in keeps track of the session the driver
  has put the mouse in. For each report it looks up, in
  [vectors/all-exchanges.txt](../vectors/all-exchanges.txt), what the real mouse answered to
  those 64 bytes in that state, and gives the driver that answer. A report the mouse was
  never sent in that state fails the run. On top of that the test compares what the driver
  sent for each operation with named vectors from
  [vectors/protocol-vectors.txt](../vectors/protocol-vectors.txt): detection, reading the
  mode, each of the five modes set and saved, fills, each light painted alone, going from
  painting to a mode and back, starting with the mouse already in paint mode, and paint
  mode ended behind the driver's back. It also checks that a device that does not answer
  gets the version query and nothing more.
- **That it builds in OpenRGB.** `test/build-in-openrgb.sh` compiled and linked it into
  OpenRGB `master` at commit `b387c49f` (2026-12-18) on Debian 13, with no compiler warnings
  in the sample's files, and the resulting `openrgb --list-devices` ran and exited normally
  with no device present. The container has no network and no USB or hidraw device in it,
  and the script refuses to start OpenRGB if it finds one.

## What wasn't

- **Nothing here has talked to a mouse.** The driver's reports are ones the mouse is known
  to take, but OpenRGB with this controller has never been started with a mouse attached:
  not detection, not the mode list in the interface, not one color.
- **Painting all ten lights with one report.** That is what the `RGBController` does on
  every update, and the capture has no such report: it has one light, two lights, and fills.
  So this report is in no vector and the test does not cover it. The format says it should
  work (15 lights fit) and Retroglow sends the same report. It is the first thing to check
  on a real mouse.
- **Windows and macOS.** The sample was built and run on Linux only. Retroglow has sent
  the same reports to the mouse from macOS and from Windows through hidapi
  ([OPENRGB.md](../OPENRGB.md#things-to-settle-while-writing-it)).
- **The `RGBController` half** has no test beyond compiling: which flags each mode has, what
  the interface then shows, how profiles save it.
- **Whether the names and choices are what OpenRGB's maintainers want.**

## Choices it makes that you may want to change

- **It only reads when the device is found.** `12 20` for the firmware version, then
  `52 28` for the saved mode, so that the mode list starts on what the mouse is doing.
  Starting OpenRGB does not change the lights.
- **It takes any firmware version.** A mouse that answers `12 20` is supported. Only
  `V1.00.07` has been seen.
- **It finds out whether the mouse is already painting.** Once, before the first command
  that depends on it, it sends `C0 01 00 00`: a paint command for no lights, which the mouse
  takes only in paint mode and which changes nothing. After that it keeps track itself. If a
  paint command is refused when it should not be, it asks again.
- **It leaves paint mode with `41 00` before `41 01`.** The saved mode shows for a moment
  in between. `41 01` straight from paint mode probably works and is what Retroglow does,
  but it is not in the capture
  ([PROTOCOL.md](../PROTOCOL.md#not-verified-on-hardware)).
- **Modes are saved by hand.** Picking one of the five modes sends `41 01` and `51 28` and
  leaves the config session open, because `41 00` would put the saved mode back.
  `DeviceSaveMode()` sends `41 01`, `51 28`, `50 55`, `41 00`. If OpenRGB closes without a
  save, the mouse stays in the session on the unsaved mode.
  [OPENRGB.md](../OPENRGB.md#things-to-settle-while-writing-it) has the other way.
- **The five modes take no color.** No command for it was found. "Static" is the mouse's
  own static mode in whatever color it has stored.
- **Direct cannot be saved.** `DeviceSaveMode()` does nothing in Direct.
- **The DPI indicator is a zone.** In Direct the user paints it like the rest, and the
  mouse no longer shows its DPI step there.
- **It closes without touching the session.** A painted mouse stays painted after OpenRGB
  exits. The keyboard driver does the same.
- **It waits for each reply and never sleeps.** Up to 500 ms. Replies that do not echo the
  request are dropped.
- **No DPI.** OpenRGB has nowhere to put it.

## Running the checks

```sh
test/run.sh               # g++ only: the driver's reports against the vectors
test/build-in-openrgb.sh  # needs Docker: builds OpenRGB with the sample in it
```

Neither sends anything to a device. `OPENRGB_COMMIT=<full hash> test/build-in-openrgb.sh` builds
against another OpenRGB commit.

## Trying it for real

Copy `Controllers/DuckySecretMRetroController/` into an OpenRGB checkout and build as
usual. The project file picks up controller folders by itself.

Before that, [tools/mouse-rgb.py](../tools/mouse-rgb.py) is a quicker way to see the same
commands work on your mouse.
