#!/usr/bin/env python3
"""Makes every sound in the game from scratch, with no samples.

Usage: python3 make_sounds.py      (writes ../assets/*.wav)
"""
import wave
from pathlib import Path

import numpy as np

RATE = 22050
OUT = Path(__file__).parent.parent / "assets"
rng = np.random.default_rng(4)


def seconds(t):
    return np.arange(int(RATE * t)) / RATE


def save(name, x, peak=0.8):
    x = x / max(1e-9, np.abs(x).max()) * peak
    with wave.open(str(OUT / f"{name}.wav"), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes((x * 32767).astype("<i2").tobytes())


def pitch(note):
    """MIDI note number to Hz."""
    return 440 * 2 ** ((note - 69) / 12)


def pluck(note, length, bright=0.5):
    """A plucked string: noise going round a loop that softens it."""
    n = max(2, round(RATE / pitch(note)))
    loop = rng.uniform(-1, 1, n)
    for _ in range(int((1 - bright) * 6)):
        loop = (loop + np.roll(loop, 1)) / 2
    rounds = int(RATE * length / n) + 1
    out = np.empty((rounds, n))
    for i in range(rounds):
        out[i] = loop
        loop = (loop + np.roll(loop, 1)) / 2 * 0.996
    x = out.ravel()[:int(RATE * length)]
    x = x * np.minimum(1, np.arange(len(x)) / 40)
    return x * np.minimum(1, (len(x) - np.arange(len(x))) / 800)


def bell(note, length, parts=((1, 1), (2.76, .5), (5.4, .25))):
    t = seconds(length)
    return sum(a * np.sin(2 * np.pi * pitch(note) * r * t) * np.exp(-t * (3 + 3 * i) / length * 1.6)
               for i, (r, a) in enumerate(parts)) * np.minimum(1, t * 400)


def noise(length, low, high, decay):
    """Noise between two frequencies, dying away."""
    n = int(RATE * length)
    spectrum = np.fft.rfft(rng.uniform(-1, 1, n))
    f = np.fft.rfftfreq(n, 1 / RATE)
    spectrum[(f < low) | (f > high)] = 0
    x = np.fft.irfft(spectrum, n)
    return x / np.abs(x).max() * np.exp(-seconds(length) * decay)


def mix(length, *parts):
    out = np.zeros(int(RATE * length))
    for start, x in parts:
        at = int(start * RATE)
        x = x[:len(out) - at]
        out[at:at + len(x)] += x
    return out


def horn(note, length):
    t = seconds(length)
    f = pitch(note) * (1 + 0.004 * np.sin(2 * np.pi * 5 * t))
    phase = 2 * np.pi * np.cumsum(f) / RATE
    tone = sum(np.sin(phase * k) / k ** 1.3 for k in range(1, 8))
    return tone * np.minimum(1, t * 12) * np.minimum(1, (length - t) * 8)


def effects():
    save("step", mix(0.06, (0, noise(0.05, 900, 3000, 90))), 0.25)
    save("select", mix(0.18, (0, pluck(76, 0.18, 0.8))), 0.45)
    save("back", mix(0.18, (0, pluck(64, 0.18, 0.6))), 0.45)
    save("build", mix(0.32, (0, noise(0.09, 500, 2500, 45)), (0, bell(50, 0.12) * .7),
                      (0.15, noise(0.09, 600, 3000, 45)), (0.15, bell(53, 0.12) * .7)), 0.5)
    steel = sum(bell(n, 0.45, ((1, 1), (1.51, .8), (2.3, .7), (3.9, .5))) for n in (88, 93))
    save("fight", mix(0.55, (0, noise(0.15, 1500, 8000, 25) * 1.5), (0, steel * .5), (0.12, noise(0.2, 80, 500, 18) * 1.2)), 0.7)
    save("shot", mix(0.5, (0, noise(0.12, 400, 4000, 20)), (0.2, noise(0.3, 60, 400, 12) * 1.5)), 0.65)
    save("found", mix(1.6, *[(i * .11, pluck(n, 1.2, .7)) for i, n in enumerate((62, 66, 69, 74, 78))]), 0.7)
    save("learn", mix(1.4, *[(i * .08, bell(n, 0.9)) for i, n in enumerate((74, 76, 79, 81, 86))]), 0.5)
    save("horn", mix(1.5, (0, horn(50, 0.5)), (0.5, horn(57, 0.95)), (0.5, horn(50, 0.95) * .5)), 0.6)
    save("lost", mix(1.5, (0, horn(53, 0.5)), (0.5, horn(50, 0.95)), (0.5, horn(41, 0.95) * .6)), 0.6)
    save("turn", mix(0.7, (0, bell(69, 0.7)), (0.05, bell(76, 0.6) * .5)), 0.35)


BEAT = 0.62
CHORDS = {"D": (38, 57, 62, 66), "G": (43, 59, 62, 67), "A": (45, 57, 61, 64), "Bm": (47, 59, 62, 66), "Em": (40, 59, 64, 67),
          "F#m": (42, 57, 61, 66), "F#": (42, 58, 61, 66), "C": (36, 60, 64, 67)}

# Tunes: a note and how many beats it lasts. 0 is a rest.
OPENING = [(78, 2), (76, 1), (74, 3), (71, 1), (74, 1), (76, 1), (78, 3), (74, 2), (78, 1), (79, 2), (78, 1), (76, 3)]
MIDDLE = [(81, 2), (78, 1), (76, 1), (78, 1), (73, 1), (74, 2), (71, 1), (67, 3),
          (66, 1), (71, 1), (74, 1), (79, 2), (74, 1), (76, 2), (73, 1), (74, 3)]
ENDING = [(71, 1), (74, 1), (79, 1), (78, 3), (76, 2), (71, 1), (74, 3),
          (79, 1), (78, 1), (74, 1), (76, 2), (73, 1), (74, 3), (0, 3)]
NIGHT = [(66, 2), (71, 1), (74, 2), (71, 1), (69, 3), (69, 1), (71, 1), (73, 1),
         (74, 2), (73, 1), (71, 2), (67, 1), (64, 1), (67, 1), (71, 1), (70, 3),
         (78, 2), (76, 1), (76, 1), (73, 1), (69, 1), (74, 2), (71, 1), (69, 2), (66, 1),
         (67, 1), (71, 1), (76, 1), (74, 2), (71, 1), (72, 2), (76, 1), (74, 3)]
MORNING = [(79, 1), (83, 1), (81, .5), (79, .5), (78, 2), (74, 1), (76, 1), (79, 1), (78, .5), (76, .5), (76, 3),
           (74, 1), (79, 1), (83, 1), (81, 2), (78, 1), (79, 1), (76, 1), (72, 1), (74, 3),
           (83, 1.5), (81, .5), (79, 1), (78, 2), (74, 1), (76, 1), (79, 1), (81, 1), (83, 3),
           (79, 1), (81, .5), (79, .5), (76, 1), (79, 2), (74, 1), (76, 1), (73, 1), (76, 1), (81, 3)]
LOW_OPENING = [(n - 12, beats) for n, beats in OPENING]

# How the harp goes along with a tune: in which half beat it plays which note of the chord.
FLOWING = ((1, 0), (2, 1), (3, 2), (4, 1), (5, 2))
SPARSE = ((2, 0), (4, 2))

# The parts of the song: chords, one for each bar; tune; harp; how loud the strings are;
# whether a second harp joins the tune; and for how many bars the harp plays an octave higher.
PARTS = (
    ("D D G D Bm G A A D F#m G Em Bm G A D G D Em Bm G A D D", OPENING + [(0, 3)] + MIDDLE + ENDING, FLOWING, 1, False, 0),
    ("Bm G D A Bm G Em F# Bm A G D Em Bm C D", NIGHT, SPARSE, 1.15, False, 0),
    ("G D Em C G D C D Em Bm C G C G A A", MORNING, FLOWING, .9, True, 0),
    ("D D G D Bm G A A G D Em Bm G A D D", LOW_OPENING + [(69, 1), (73, 1), (76, 1)] + ENDING, FLOWING, 1.2, False, 8),
)


def music():
    """A slow waltz for harp over soft low strings, in four parts. It loops without a seam."""
    bars = sum(len(part[0].split()) for part in PARTS)
    out = np.zeros(int(RATE * (BEAT * 3 * bars + 4)))

    def put(start, x, volume):
        at = int(start * RATE)
        x = x[:len(out) - at]
        out[at:at + len(x)] += x * volume

    begin = 0
    for song, tune, harp, strings, second, high_bars in PARTS:
        song = song.split()
        for bar, name in enumerate(song):
            start = begin + bar * 3 * BEAT
            low, *upper = CHORDS[name]
            put(start, pluck(low, 3.2, .2), .55)
            for half_beat, n in harp:
                put(start + half_beat * BEAT / 2, pluck(upper[n] + (12 if bar < high_bars else 0), 1.6, .25), .22)
            t = seconds(3 * BEAT + 0.8)
            swell = np.minimum(1, t / 0.8) * np.minimum(1, (t[-1] - t) / 0.8)
            for n in (low + 12, upper[0], upper[2]):
                for detune in (-0.05, 0.05):
                    put(start, np.sin(2 * np.pi * pitch(n + detune) * t) * swell, .028 * strings)
        at = 0
        for n, beats in tune:
            if n:
                put(begin + at * BEAT, pluck(n, min(2.6, beats * BEAT + 1.2), .5), .5)
            if n and second and beats >= 1:             # the nearest note of the chord below the tune
                chord = {k % 12 for k in CHORDS[song[int(at // 3)]]}
                under = next(k for k in range(n - 3, n - 16, -1) if k % 12 in chord)
                put(begin + at * BEAT, pluck(under, min(2.2, beats * BEAT + 1), .4), .2)
            at += beats
        assert at == len(song) * 3, at
        begin += len(song) * 3 * BEAT
    # The console unpacks the song in blocks of 1024. A song that ends inside one is cut there, and
    # libdragon then plays the first block of the next round as loud noise. So it ends with a whole block.
    loop = round(RATE * begin / 1024) * 1024
    out[:len(out) - loop] += out[loop:]             # the last notes ring into the start
    save("music", out[:loop], 0.65)


if __name__ == "__main__":
    OUT.mkdir(exist_ok=True)
    effects()
    music()
    print(*(f"{f.stem} {f.stat().st_size // 1024}K" for f in sorted(OUT.glob("*.wav"))))
