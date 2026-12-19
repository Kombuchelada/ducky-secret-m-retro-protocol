#!/usr/bin/env python3
"""Send packets to the mouse one step at a time and photograph the result with a webcam.

Each --step is "label=hex bytes[; hex bytes...]" (several packets separated by ";", or nothing
after "=" to only take a picture). After a step's packets the script waits --settle seconds,
grabs one frame with ffmpeg, crops it to --crop, and measures the light: the average color of
the most saturated bright pixels in the crop, how bright the brightest pixels are, and how many
pixels are brighter than in the first step's picture (make that one the lights-off reference). At
the end it writes sheet.jpg, a labelled contact sheet of every crop.

    camshots.py --out DIR --step "start=" --step "blue=c0 00 00 00 00 00 ff" ...
                [--crop 250,300,1150,720] [--camera /dev/video0] [--settle 0.6]
"""

import argparse
import colorsys
import os
import select
import subprocess
import sys
import time

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from listen import find_nodes, stamp  # noqa: E402


def grab(camera, path):
    subprocess.run(
        ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "v4l2", "-input_format",
         "mjpeg", "-video_size", "1280x720", "-i", camera, "-vf", r"select=gte(n\,12)",
         "-frames:v", "1", path],
        check=True, timeout=30,
    )


def measure(image):
    """Return (glow color, share of crop that glows, brightness of the brightest 1%)."""
    pixels = list(image.getdata())
    glow = [p for p in pixels if max(p) >= 150 and max(p) - min(p) >= 70]
    brightest = sorted(sum(p) / 3 for p in pixels)[-max(1, len(pixels) // 100):]
    top = sum(brightest) / len(brightest)
    if len(glow) < 30:
        return None, len(glow) / len(pixels), top
    mean = tuple(sum(p[i] for p in glow) / len(glow) for i in range(3))
    return mean, len(glow) / len(pixels), top


def lit_area(reference, image, rise=45):
    """Compare with a reference crop: how many pixels got brighter in any channel, and where."""
    xs, ys, count = 0, 0, 0
    width = image.size[0]
    for index, (before, after) in enumerate(zip(reference.getdata(), image.getdata())):
        if max(a - b for a, b in zip(after, before)) >= rise:
            xs += index % width
            ys += index // width
            count += 1
    if count == 0:
        return "nothing brighter than the first picture"
    return f"{count} px brighter than the first picture, centred at x={xs // count} y={ys // count}"


def describe(mean):
    if mean is None:
        return "no colored glow"
    hue, sat, val = colorsys.rgb_to_hsv(*(c / 255 for c in mean))
    names = ["red", "orange", "yellow", "green", "cyan", "blue", "purple", "magenta", "red"]
    edges = [15, 45, 70, 160, 200, 260, 290, 340, 361]
    name = next(n for n, e in zip(names, edges) if hue * 360 < e)
    return f"{name} (hue {hue * 360:.0f}, rgb {mean[0]:.0f} {mean[1]:.0f} {mean[2]:.0f})"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--id", default="3233:000b")
    parser.add_argument("--interface", type=int, default=1)
    parser.add_argument("--size", type=int, default=64)
    parser.add_argument("--camera", default="/dev/video0")
    parser.add_argument("--crop", default="250,300,1150,720", help="left,top,right,bottom")
    parser.add_argument("--settle", type=float, default=0.6)
    parser.add_argument("--out", required=True, help="directory for the pictures")
    parser.add_argument("--log", default="probe.log")
    parser.add_argument("--step", action="append", default=[])
    args = parser.parse_args()
    vendor, product = (int(part, 16) for part in args.id.split(":"))
    crop = tuple(int(n) for n in args.crop.split(","))
    os.makedirs(args.out, exist_ok=True)

    nodes = find_nodes(vendor, product)
    fd = os.open(nodes[args.interface], os.O_RDWR | os.O_NONBLOCK)
    log = open(args.log, "a", buffering=1)

    def emit(text):
        line = f"{stamp()}  {text}"
        print(line, flush=True)
        log.write(line + "\n")

    def send(packet):
        while select.select([fd], [], [], 0)[0]:
            os.read(fd, 4096)
        os.write(fd, b"\x00" + packet.ljust(args.size, b"\x00"))
        if select.select([fd], [], [], 0.3)[0]:
            reply = os.read(fd, 4096)
            verdict = "REJECTED" if reply[:2] == b"\xff\xaa" else "ok"
            emit(f"-> {packet.hex(' ')}   {verdict}  <- {reply.rstrip(bytes(1)).hex(' ')}")
        else:
            emit(f"-> {packet.hex(' ')}   (no reply)")

    crops = []
    for number, step in enumerate(args.step):
        label, _, packets = step.partition("=")
        for text in filter(None, (part.strip() for part in packets.split(";"))):
            send(bytes.fromhex(text))
            time.sleep(0.03)
        time.sleep(args.settle)
        path = os.path.join(args.out, f"{number:02d}-{label}.jpg")
        grab(args.camera, path)
        image = Image.open(path).convert("RGB").crop(crop)
        mean, share, top = measure(image)
        emit(f"   [{label}] light: {describe(mean)}; glow covers {share:.1%}; brightest {top:.0f}/255")
        if crops:
            emit(f"   [{label}] {lit_area(crops[0][1], image)}")
        crops.append((label, image))

    if crops:
        scale = 0.4
        width, height = (int(d * scale) for d in crops[0][1].size)
        columns = min(4, len(crops))
        rows = -(-len(crops) // columns)
        sheet = Image.new("RGB", (columns * width, rows * (height + 18)), "black")
        draw = ImageDraw.Draw(sheet)
        for index, (label, image) in enumerate(crops):
            x, y = (index % columns) * width, (index // columns) * (height + 18)
            sheet.paste(image.resize((width, height)), (x, y + 18))
            draw.text((x + 4, y + 3), f"{index:02d} {label}", fill="white")
        sheet.save(os.path.join(args.out, "sheet.jpg"), quality=85)


if __name__ == "__main__":
    main()
