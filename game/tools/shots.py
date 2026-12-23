#!/usr/bin/env python3
"""Turns the pictures in a self-playing build's log into PNGs, 3x size.

Usage: python3 shots.py <ares log> <output folder>
"""
import re
import sys
from pathlib import Path

from PIL import Image

log, out = Path(sys.argv[1]), Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)
name, data = None, []
for line in log.read_text(errors="replace").splitlines():
    if m := re.search(r"\bSHOT (\S+)$", line):
        name, data = m[1], []
    elif "ENDSHOT" in line and name:
        pixels = [int(v, 16) for v in re.findall("....", "".join(data))]
        if len(pixels) == 320 * 240:
            img = Image.new("RGB", (320, 240))
            img.putdata([tuple((p >> s & 31) * 255 // 31 for s in (11, 6, 1)) for p in pixels])
            img.resize((960, 720), Image.NEAREST).save(out / f"{name}.png", optimize=True)
            print(name)
        else:
            print(f"{name}: broken picture, {len(pixels)} pixels")
        name = None
    elif name and (m := re.search(r"PX([0-9a-f]+)$", line)):
        data.append(m[1])
