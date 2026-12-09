"""Generates the sound-facts fixtures of spec 035 (FR-9, AC-7) from the committed fixtures in ../sounds. The outputs
are committed; rerun only to change them:  python -I tests/data/audio/make_facts_fixtures.py   (standard library only).

  truncated.wav       ok_mono16.wav cut in half (its data chunk claims more than the file holds)  -> Corrupted
  truncated.ogg       sweep_mono_22k.ogg cut at two thirds (no end-of-stream page)                -> Corrupted
  bad_crc_first.ogg   sweep_stereo_32k_loop.ogg with one byte of its first page flipped           -> Corrupted
  bad_crc_last.ogg    sweep_stereo_32k_loop.ogg with one byte of its last page flipped            -> Corrupted
  big_list.wav        ok_mono16.wav with a 10,000-byte LIST chunk before its data                  -> valid
  unknown.bin         neither RIFF nor OggS                                                         -> Unsupported
"""

import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
SOUNDS = os.path.join(HERE, "..", "sounds")


def read(name):
    with open(os.path.join(SOUNDS, name), "rb") as f:
        return f.read()


def write(name, data):
    with open(os.path.join(HERE, name), "wb") as f:
        f.write(data)


def flip(data, at):
    b = bytearray(data)
    b[at] ^= 0x5A
    return bytes(b)


def main():
    wav = read("ok_mono16.wav")
    write("truncated.wav", wav[: len(wav) // 2])

    ogg = read("sweep_mono_22k.ogg")
    write("truncated.ogg", ogg[: len(ogg) * 2 // 3])

    loop = read("sweep_stereo_32k_loop.ogg")
    write("bad_crc_first.ogg", flip(loop, 40))  # inside the identification header's page body
    write("bad_crc_last.ogg", flip(loop, len(loop) - 10))

    # RIFF header + fmt chunk, then a LIST chunk, then the original data chunk.
    assert wav[:4] == b"RIFF" and wav[8:12] == b"WAVE" and wav[12:16] == b"fmt "
    fmt_size = struct.unpack("<I", wav[16:20])[0]
    fmt_end = 20 + fmt_size + (fmt_size & 1)
    rest = wav[fmt_end:]
    info = b"INFO" + b"ISFT" + struct.pack("<I", 9992) + bytes(9992)
    chunks = wav[12:fmt_end] + b"LIST" + struct.pack("<I", len(info)) + info + rest
    write("big_list.wav", b"RIFF" + struct.pack("<I", 4 + len(chunks)) + b"WAVE" + chunks)

    write("unknown.bin", b"ID3\x04 not a sound file at all, just bytes\n")


if __name__ == "__main__":
    main()
