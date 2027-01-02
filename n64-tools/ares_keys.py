"""Writes a copy of the Ares settings with a game's keys in it: ares_keys.py <Ares settings> <keys file> <copy>

A line of a keys file is a controller (1 to 4), a control of the N64 and a key: "1 A Space". # begins a remark.
"""
import pathlib
import re
import sys

# The N64's controls, by the names Ares has for them.
CONTROLS = {"Up": "L-Up", "Down": "L-Down", "Left": "L-Left", "Right": "L-Right",
            "C-Up": "R-Up", "C-Down": "R-Down", "C-Left": "R-Left", "C-Right": "R-Right",
            "D-Up": "Pad.Up", "D-Down": "Pad.Down", "D-Left": "Pad.Left", "D-Right": "Pad.Right",
            "A": "A..South", "B": "X..West", "L": "L-Bumper", "R": "R-Bumper", "Z": "R-Trigger", "Start": "Start"}
# Key numbers are positions in Ares' own keyboard list (ruby/input/keyboard/quartz.cpp).
KEYS = {chr(ord("A") + i): 40 + i for i in range(26)}
KEYS.update({"Up": 92, "Down": 93, "Left": 94, "Right": 95, "Return": 97, "Space": 98})


def read_keys(text):
    """The controls of each controller, in the order of the file; or a message saying which line is wrong."""
    pads = {}
    for number, line in enumerate(text.splitlines(), 1):
        words = line.split("#")[0].split()
        if not words:
            continue
        if len(words) != 3 or words[0] not in "1234" or words[1] not in CONTROLS or words[2] not in KEYS:
            return None, f"line {number} is not a controller, a control and a key: {line.strip()}"
        pads.setdefault(int(words[0]), {})[CONTROLS[words[1]]] = KEYS[words[2]]
    return pads, None


def with_keys(settings, pads):
    for pad in pads:        # the other controllers stay as they are set
        settings = re.sub(rf"^VirtualPad{pad}\n(?:[ \t].*\n?)*", "", settings, flags=re.M)
    if settings and not settings.endswith("\n"):
        settings += "\n"
    for pad in sorted(pads):
        settings += f"VirtualPad{pad}\n" + "".join(f"  {name}: 0x1/0/{key};;\n" for name, key in pads[pad].items())
    return settings


def main():
    source, keys, target = map(pathlib.Path, sys.argv[1:])
    if not keys.is_file():
        sys.exit(f"No keys file at {keys}")
    pads, wrong = read_keys(keys.read_text())
    if wrong:
        sys.exit(f"{keys}: {wrong}")
    target.write_text(with_keys(source.read_text() if source.exists() else "", pads))


if __name__ == "__main__":
    main()
