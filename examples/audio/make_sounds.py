"""Synthesizes the sounds of examples/audio into assets/ (spec 008). The outputs are committed; rerun only
to change them:  python examples/audio/make_sounds.py   (needs: pip install --user soundfile numpy; not
`python -I`, which hides user-installed packages). Everything here is original: plain waveforms, no samples.

  assets/sfx/jump.wav, coin.wav, hit.wav   effects (22.05 kHz mono 16-bit WAV)
  assets/sfx/chime.wav                     a "dialogue" blip (Dialogue group)
  assets/music/calm.ogg, action.ogg        32 kHz stereo Ogg Vorbis: a one-bar intro, then a 4-bar loop
                                           (LOOPSTART tag = the intro's length, so the intro plays once)
  assets/music/memory.ogg                  the same kind of track, played from memory on the speech page (spec 035)
  assets/speech/line1-3.wav                three radio-chatter "lines" (16 kHz mono; formant babble, no words)
  assets/ambience/wind.wav                 a 3 s wind loop (16 kHz mono)
  assets/bench/ogg16k.ogg, wav32k.wav      6 s stereo loops for the streamed-music bench (spec 035 AC-13)

A rerun writes every file again; Ogg files get new bytes each time (the encoder picks a new stream serial), so commit
only the files you meant to change (git checkout the others).
"""

import math
import os
import sys

import numpy as np
import soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "scripts"))
import ogg_comments  # noqa: E402

SFX_RATE = 22050
MUSIC_RATE = 32000


def hz(midi):
    return 440.0 * 2 ** ((midi - 69) / 12)


def envelope(n, rate, attack=0.005, release=0.03):
    env = np.ones(n, dtype=np.float32)
    a = min(n, int(attack * rate))
    r = min(n - a, int(release * rate))
    if a > 0:
        env[:a] = np.linspace(0, 1, a, endpoint=False)
    if r > 0:
        env[n - r:] = np.linspace(1, 0, r)
    return env


def square(freq, n, rate, duty=0.5):
    phase = np.cumsum(np.full(n, freq / rate)) % 1.0
    return np.where(phase < duty, 1.0, -1.0).astype(np.float32)


def triangle(freq, n, rate):
    phase = np.cumsum(np.full(n, freq / rate)) % 1.0
    return (4 * np.abs(phase - 0.5) - 1).astype(np.float32)


def write_wav(name, data):
    data = 0.8 * data / max(1e-9, np.max(np.abs(data)))
    sf.write(os.path.join(HERE, "assets", "sfx", name), data.astype(np.float32), SFX_RATE, subtype="PCM_16")


# --- effects -------------------------------------------------------------------------------------------

def effects():
    os.makedirs(os.path.join(HERE, "assets", "sfx"), exist_ok=True)
    rate = SFX_RATE
    n = int(0.18 * rate)
    freq = 220 * (4 ** (np.arange(n) / n))  # 220 -> 880 Hz
    phase = np.cumsum(freq / rate) % 1.0
    jump = np.where(phase < 0.5, 1.0, -1.0) * np.linspace(1, 0, n) ** 1.5
    write_wav("jump.wav", jump)

    a, b = int(0.07 * rate), int(0.28 * rate)
    coin = np.concatenate([square(hz(83), a, rate) * envelope(a, rate, release=0.005),
                           square(hz(88), b, rate) * np.exp(-np.arange(b) / (0.08 * rate))])
    write_wav("coin.wav", coin)

    n = int(0.25 * rate)
    rng = np.random.default_rng(1)
    noise = np.convolve(rng.uniform(-1, 1, n), np.ones(4) / 4, mode="same")
    thump = np.sin(2 * math.pi * 70 * np.arange(n) / rate)
    hit = (0.7 * noise + 0.6 * thump) * np.exp(-np.arange(n) / (0.05 * rate))
    write_wav("hit.wav", hit)

    n = int(0.6 * rate)
    t = np.arange(n) / rate
    chime = (np.sin(2 * math.pi * 660 * t) + 0.5 * np.sin(2 * math.pi * 1320 * t)
             + 0.25 * np.sin(2 * math.pi * 1980 * t)) * np.exp(-t / 0.15)
    write_wav("chime.wav", chime)


# --- music ---------------------------------------------------------------------------------------------

class Song:
    """A stereo buffer notes are added into, in beats."""

    def __init__(self, bpm, beats):
        self.beat = 60.0 / bpm
        self.frames = int(round(beats * self.beat * MUSIC_RATE))
        self.left = np.zeros(self.frames, dtype=np.float32)
        self.right = np.zeros(self.frames, dtype=np.float32)

    def add(self, start_beat, length_beats, wave, gain=0.2, pan=0.0):
        start = int(round(start_beat * self.beat * MUSIC_RATE))
        n = min(int(round(length_beats * self.beat * MUSIC_RATE)), self.frames - start)
        if n <= 0:
            return
        sound = wave(n) * envelope(n, MUSIC_RATE) * gain
        self.left[start:start + n] += sound * (1.0 - max(0.0, pan))
        self.right[start:start + n] += sound * (1.0 + min(0.0, pan))

    def stereo(self):
        data = np.stack([self.left, self.right], axis=1)
        return 0.85 * data / max(1e-9, np.max(np.abs(data)))


def kick(n):
    t = np.arange(n) / MUSIC_RATE
    freq = 40 + 90 * np.exp(-t / 0.03)
    return (np.sin(2 * math.pi * np.cumsum(freq) / MUSIC_RATE) * np.exp(-t / 0.12)).astype(np.float32)


def noise_hit(n, decay, seed):
    rng = np.random.default_rng(seed)
    t = np.arange(n) / MUSIC_RATE
    return (rng.uniform(-1, 1, n) * np.exp(-t / decay)).astype(np.float32)


def calm():
    """C major, 112 bpm: a rising arpeggio as intro, then a gentle 4-bar loop."""
    song = Song(112, 4 + 16)
    chords = [(60, 64, 67), (57, 60, 64), (53, 57, 60), (55, 59, 62)]  # C, Am, F, G
    for i, note in enumerate([60, 64, 67, 72, 67, 64, 62, 59]):  # intro: one bar of eighths
        song.add(i * 0.5, 0.45, lambda n, f=hz(note): square(f, n, MUSIC_RATE, 0.25), 0.12, 0.3)
    melody = [72, 76, 74, 72, 69, 72, 71, 69, 65, 69, 67, 65, 67, 71, 74, 71]
    for bar, chord in enumerate(chords):
        base = 4 + bar * 4
        for beat in range(4):
            song.add(base + beat, 0.9, lambda n, f=hz(chord[0] - 12): triangle(f, n, MUSIC_RATE), 0.35)
        for step in range(8):
            note = chord[step % 3] + (12 if step >= 4 else 0)
            song.add(base + step * 0.5, 0.4, lambda n, f=hz(note): square(f, n, MUSIC_RATE, 0.25), 0.06, -0.4)
        for step in range(4):
            note = melody[bar * 4 + step]
            song.add(base + step, 0.85, lambda n, f=hz(note): triangle(f, n, MUSIC_RATE), 0.22, 0.2)
    return song, 4


def action():
    """A minor, 150 bpm: one bar of drums as intro, then a driving 4-bar loop."""
    song = Song(150, 4 + 16)
    for beat in range(16 + 4):
        song.add(beat, 0.5, kick if beat % 2 == 0 else (lambda n: noise_hit(n, 0.06, beat)), 0.5 if beat % 2 == 0 else 0.25)
        song.add(beat + 0.5, 0.25, lambda n: noise_hit(n, 0.015, 7), 0.12, 0.3)
    roots = [57, 55, 53, 52]  # Am, G, F, E
    lead = [69, 72, 71, 69, 67, 71, 74, 71, 65, 69, 72, 69, 68, 71, 76, 71]
    for bar, root in enumerate(roots):
        base = 4 + bar * 4
        for step in range(8):
            song.add(base + step * 0.5, 0.45, lambda n, f=hz(root - 12): square(f, n, MUSIC_RATE, 0.5), 0.12)
        for step in range(4):
            song.add(base + step, 0.9, lambda n, f=hz(lead[bar * 4 + step]): square(f, n, MUSIC_RATE, 0.25), 0.1, -0.3)
    return song, 4


def write_music(name, song_and_intro):
    song, intro_beats = song_and_intro
    os.makedirs(os.path.join(HERE, "assets", "music"), exist_ok=True)
    path = os.path.join(HERE, "assets", "music", name)
    sf.write(path, song.stereo().astype(np.float32), MUSIC_RATE, format="OGG", subtype="VORBIS")
    intro = int(round(intro_beats * song.beat * MUSIC_RATE))
    ogg_comments.add_comments(path, [f"LOOPSTART={intro}"])
    print(f"{name}: {song.frames} frames, LOOPSTART={intro}, {os.path.getsize(path)} bytes")


# --- speech page and bench (spec 035) ----------------------------------------------------------------------

SPEECH_RATE = 16000
# Vowel-like formant pairs (F1, F2) in Hz: the "lines" are babble, not words.
VOWELS = [(730, 1090), (270, 2290), (530, 1840), (570, 840), (300, 870), (660, 1700)]


def babble(seconds, f0_start, f0_end, seed):
    """A radio-chatter line: harmonics of a gliding pitch, shaped by formants that change every syllable."""
    rate = SPEECH_RATE
    n = int(seconds * rate)
    rng = np.random.default_rng(seed)
    t = np.arange(n) / rate
    f0 = f0_start + (f0_end - f0_start) * t / seconds + 6 * np.sin(2 * math.pi * 5.5 * t)
    phase = np.cumsum(f0 / rate)
    syllable = 0.16
    count = int(math.ceil(seconds / syllable)) + 1
    targets = [VOWELS[i] for i in rng.integers(0, len(VOWELS), count)]
    position = t / syllable
    index = np.minimum(position.astype(int), count - 2)
    mix = position - index
    f1 = np.array([targets[i][0] for i in index]) * (1 - mix) + np.array([targets[i + 1][0] for i in index]) * mix
    f2 = np.array([targets[i][1] for i in index]) * (1 - mix) + np.array([targets[i + 1][1] for i in index]) * mix
    out = np.zeros(n, dtype=np.float64)
    for k in range(1, 30):
        freq = k * f0
        gain = np.exp(-((freq - f1) / 120) ** 2) + 0.6 * np.exp(-((freq - f2) / 180) ** 2) + 0.02
        out += np.where(freq < rate / 2 - 200, gain * np.sin(2 * math.pi * k * phase) / k ** 0.5, 0)
    syllables = 0.35 + 0.65 * np.abs(np.sin(math.pi * position)) ** 0.7  # a pulse per syllable
    out *= syllables * envelope(n, rate, attack=0.02, release=0.08)
    return out


def write_mono(folder, name, data, rate):
    os.makedirs(os.path.join(HERE, "assets", folder), exist_ok=True)
    data = 0.7 * data / max(1e-9, np.max(np.abs(data)))
    sf.write(os.path.join(HERE, "assets", folder, name), data.astype(np.float32), rate, subtype="PCM_16")


def speech():
    write_mono("speech", "line1.wav", babble(1.2, 150, 120, 11), SPEECH_RATE)
    write_mono("speech", "line2.wav", babble(0.9, 210, 190, 12), SPEECH_RATE)
    write_mono("speech", "line3.wav", babble(1.5, 140, 170, 13), SPEECH_RATE)
    # Ambience: wind (smoothed noise, slowly swelling), 3 s that loop without a seam (the ends crossfaded).
    rate = SPEECH_RATE
    n, fade = 3 * rate, rate // 4
    rng = np.random.default_rng(21)
    noise = np.convolve(rng.uniform(-1, 1, n + fade), np.ones(24) / 24, mode="same")
    swell = 0.6 + 0.4 * np.sin(2 * math.pi * np.arange(n + fade) / (n / 2))
    wind = noise * swell
    ramp = np.linspace(0, 1, fade)
    wind[:fade] = wind[:fade] * ramp + wind[n:n + fade] * (1 - ramp)
    write_mono("ambience", "wind.wav", wind[:n], rate)


def memory_track():
    """D minor, 100 bpm: a one-bar intro, then a 4-bar loop; played from memory (a Sound) on the speech page."""
    song = Song(100, 4 + 16)
    for i, note in enumerate([62, 65, 69, 74]):
        song.add(i, 0.9, lambda n, f=hz(note): triangle(f, n, MUSIC_RATE), 0.2, -0.2)
    chords = [(50, 53, 57), (46, 50, 53), (48, 52, 55), (45, 49, 52)]  # Dm, Bb, C, A
    for bar, chord in enumerate(chords):
        base = 4 + bar * 4
        for beat in range(4):
            song.add(base + beat, 0.95, lambda n, f=hz(chord[0]): triangle(f, n, MUSIC_RATE), 0.3)
            song.add(base + beat + 0.5, 0.4, lambda n, f=hz(chord[1 + beat % 2] + 12): square(f, n, MUSIC_RATE, 0.25),
                     0.05, 0.4)
    return song, 4


def bench_tracks():
    """6 s stereo loops for the streamed-music bench (AC-13): Ogg 16 kHz and WAV 32 kHz (calm.ogg is the Ogg 32 kHz)."""
    global MUSIC_RATE
    for rate, name in ((16000, "ogg16k.ogg"), (32000, "wav32k.wav")):
        MUSIC_RATE = rate
        song = Song(160, 16)  # 16 beats at 160 bpm: 6 s
        for beat in range(16):
            song.add(beat, 0.5, kick if beat % 2 == 0 else (lambda n: noise_hit(n, 0.05, beat)), 0.4)
            song.add(beat, 0.9, lambda n, f=hz(57 + (beat // 4) * 2): square(f, n, MUSIC_RATE, 0.5), 0.1)
        os.makedirs(os.path.join(HERE, "assets", "bench"), exist_ok=True)
        path = os.path.join(HERE, "assets", "bench", name)
        if name.endswith(".ogg"):
            sf.write(path, song.stereo().astype(np.float32), rate, format="OGG", subtype="VORBIS")
        else:
            sf.write(path, song.stereo().astype(np.float32), rate, subtype="PCM_16")
        print(f"{name}: {song.frames} frames, {os.path.getsize(path)} bytes")
    MUSIC_RATE = 32000


if __name__ == "__main__":
    effects()
    write_music("calm.ogg", calm())
    write_music("action.ogg", action())
    speech()
    write_music("memory.ogg", memory_track())
    bench_tracks()
