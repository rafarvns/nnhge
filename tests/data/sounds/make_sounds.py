"""Generates the sound fixtures of the audio tests (spec 008). The outputs are committed; rerun only to
change them:  python tests/data/sounds/make_sounds.py   (needs: pip install --user soundfile numpy;
not `python -I`, which hides user-installed packages).

Every sound is synthesized here (no third-party audio). Ogg Vorbis files get extra comment tags
(LOOPSTART) through scripts/ogg_comments.py.
"""

import math
import os
import sys

import numpy as np
import soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "scripts"))
import ogg_comments  # noqa: E402


def sweep(seconds, rate, start_hz, end_hz, amplitude=0.5):
    """A sine sweep: every position sounds different, so a wrong seek shows up in the samples."""
    t = np.arange(int(seconds * rate)) / rate
    phase = 2 * math.pi * (start_hz * t + (end_hz - start_hz) * t * t / (2 * seconds))
    return (amplitude * np.sin(phase)).astype(np.float32)


def packets_of(pages):
    """The packets of an Ogg stream's pages, in order."""
    packets, current = [], b""
    for _, _, _, _, segments in pages:
        for segment in segments:
            current += segment
            if len(segment) < 255:
                packets.append(current)
                current = b""
    return packets


def long_then_short():
    """A Vorbis stream whose first audio block is long and the next short: stb_vorbis then defers part of its start
    discard to the second packet. libvorbis always starts on a short block, so the stream drops its first two audio
    packets (a click puts short blocks after a long one there) and is paginated again with the granules counted."""
    rate = 22050
    t = np.arange(rate) / rate
    x = (0.02 * np.sin(2 * np.pi * 440 * t)).astype(np.float32)
    x[1400:1440] = 0.9 * np.sign(np.sin(np.arange(40)))
    path = os.path.join(HERE, "long_then_short.ogg")
    sf.write(path, x, rate, format="OGG", subtype="VORBIS")
    with open(path, "rb") as f:
        pages = ogg_comments.read_pages(f.read())
    packets = packets_of(pages)
    ident, comment, setup, audio = packets[0], packets[1], packets[2], packets[5:]
    sizes = (1 << (ident[28] & 0x0F), 1 << (ident[28] >> 4))
    blocks = [sizes[(p[0] >> 1) & 1] for p in audio]  # mode 0 short, mode 1 long (libvorbis)
    assert blocks[0] == sizes[1] and blocks[1] == sizes[0]
    serial = pages[0][2]
    out = [ogg_comments.write_page(0x02, 0, serial, 0, [ident])]
    out.append(ogg_comments.write_page(0, 0, serial, 1, ogg_comments.packets_to_segments(comment)
                                       + ogg_comments.packets_to_segments(setup)))
    granule, sequence, at = 0, 2, 0
    while at < len(audio):
        segments, first = [], at
        while at < len(audio) and len(segments) + len(ogg_comments.packets_to_segments(audio[at])) <= 255 \
                and at - first < 8:
            segments += ogg_comments.packets_to_segments(audio[at])
            if at > 0:
                granule += blocks[at - 1] // 4 + blocks[at] // 4
            at += 1
        last = 0x04 if at == len(audio) else 0
        out.append(ogg_comments.write_page(last, granule, serial, sequence, segments))
        sequence += 1
    with open(path, "wb") as f:
        f.write(b"".join(out))


def main():
    long_then_short()
    mono = sweep(16.0, 22050, 200, 3000)  # long enough for several audio pages (seek tests)
    sf.write(os.path.join(HERE, "sweep_mono_22k.ogg"), mono, 22050, format="OGG", subtype="VORBIS")
    # The same packets, the first audio one on the setup header's page: the reader's rewind falls back to a new setup.
    ogg_comments.share_header_page(os.path.join(HERE, "sweep_mono_22k.ogg"), os.path.join(HERE, "sweep_mono_22k_shared.ogg"))

    stereo = np.stack([sweep(1.0, 32000, 300, 1200), sweep(1.0, 32000, 2000, 500, 0.3)], axis=1)
    path = os.path.join(HERE, "sweep_stereo_32k_loop.ogg")
    sf.write(path, stereo, 32000, format="OGG", subtype="VORBIS")
    ogg_comments.add_comments(path, ["LOOPSTART=12345"])

    # Build-check fixtures (cmake/nnh_check_sound.cmake): one valid file of each kind, then bad ones.
    short = sweep(0.1, 16000, 400, 800)
    sf.write(os.path.join(HERE, "ok_mono16.wav"), short, 16000, subtype="PCM_16")
    sf.write(os.path.join(HERE, "bad_24bit.wav"), short, 16000, subtype="PCM_24")
    sf.write(os.path.join(HERE, "bad_3ch.wav"), np.stack([short] * 3, axis=1), 16000, subtype="PCM_16")
    sf.write(os.path.join(HERE, "bad_96k.wav"), sweep(0.05, 96000, 400, 800), 96000, subtype="PCM_16")
    with open(os.path.join(HERE, "bad_not_ogg.ogg"), "wb") as f:
        f.write(b"this is not an Ogg file\n")


if __name__ == "__main__":
    main()
