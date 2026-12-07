"""Synthesizes the voice clips of examples/dialogue into assets/voice/ (spec 036). The outputs are committed; rerun
only to change them:  python -I examples/dialogue/make_sounds.py   (standard library only).

Every clip is radio "babble": syllables of two formant tones over a buzz, band-limited noise and a click at each end,
16 kHz mono 16-bit WAV. No words, no samples: original and deterministic (a fixed seed per clip).

  assets/voice/radio1.wav  1.5 s     assets/voice/radio2.wav  1.2 s     assets/voice/radio3.wav  2.0 s
  assets/voice/urgent.wav  0.9 s     assets/voice/pilot.wav   1.4 s     assets/voice/tower.wav   1.1 s
"""

import math
import os
import random
import struct
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
RATE = 16000

CLIPS = [  # name, seconds, pitch (Hz), seed
    ("radio1", 1.5, 140.0, 1),
    ("radio2", 1.2, 120.0, 2),
    ("radio3", 2.0, 150.0, 3),
    ("urgent", 0.9, 190.0, 4),
    ("pilot", 1.4, 130.0, 5),
    ("tower", 1.1, 105.0, 6),
]


def babble(seconds, pitch, seed):
    rng = random.Random(seed)
    n = int(seconds * RATE)
    out = [0.0] * n
    at = int(0.04 * RATE)
    while at < n - int(0.06 * RATE):
        length = int(rng.uniform(0.07, 0.16) * RATE)
        f1 = rng.uniform(300, 800)
        f2 = rng.uniform(900, 2200)
        glide = rng.uniform(-0.2, 0.2)
        for i in range(min(length, n - at)):
            t = i / RATE
            env = math.sin(math.pi * i / length) ** 2
            p = pitch * (1 + glide * i / length)
            buzz = math.sin(2 * math.pi * p * t) + 0.5 * math.sin(4 * math.pi * p * t)
            tone = 0.6 * math.sin(2 * math.pi * f1 * t) + 0.3 * math.sin(2 * math.pi * f2 * t)
            out[at + i] += env * buzz * tone
        at += length + int(rng.uniform(0.01, 0.06) * RATE)
    noise = 0.0
    for i in range(n):
        noise = 0.7 * noise + 0.3 * rng.uniform(-1, 1)  # a little band-limited hiss
        out[i] += 0.06 * noise
    for i in range(int(0.01 * RATE)):  # the radio's clicks
        out[i] += 0.3 * (1 if i % 8 < 4 else -1) * (1 - i / (0.01 * RATE))
        out[n - 1 - i] += 0.3 * (1 if i % 8 < 4 else -1) * (1 - i / (0.01 * RATE))
    peak = max(1e-9, max(abs(v) for v in out))
    return [v * 0.7 / peak for v in out]


def write(name, samples):
    folder = os.path.join(HERE, "assets", "voice")
    os.makedirs(folder, exist_ok=True)
    with wave.open(os.path.join(folder, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, v)) * 32767)) for v in samples))


def main():
    for name, seconds, pitch, seed in CLIPS:
        write(name, babble(seconds, pitch, seed))
        print(f"assets/voice/{name}.wav: {seconds} s")


if __name__ == "__main__":
    main()
