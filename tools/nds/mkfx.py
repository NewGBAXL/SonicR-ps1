#!/usr/bin/env python3
"""mkfx.py — the sound effects for the Nintendo DS port (docs/nds/music.md).

    python3 -I tools/nds/mkfx.py GAME_DATA_DIR OUT_DIR

GAME_DATA_DIR is your Sonic R install (it holds SOUND/SFX/*.WAV). OUT_DIR gets SFX.BNK: one IMA ADPCM (4 bit, the
DS's own format) sample for each effect file the game loads (the slot table of source/sdl/src/sound/sfx_sdl.c; a file
that several slots share is stored once), at its own sample rate. The game mixes them in the music stream
(source/nds/src/music_nds.c) with the pitch and volume it asks for.

File: "SRSF", u32 1, u32 64, then 64 slot entries of 16 bytes (u32 offset from the file start or 0, u32 samples,
u16 rate, s16 first sample, u32 reserved), then the sample bytes (two samples a byte, low nibble first).
"""
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "../.."))

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
        107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
        876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871,
        5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
        27086, 29794, 32767]
INDEX = [-1, -1, -1, -1, 2, 4, 6, 8]


def slot_table():
    s = open(os.path.join(REPO, "source/sdl/src/sound/sfx_sdl.c")).read()
    return {int(a, 16): b for a, b in re.findall(r'\{\s*(0x[0-9A-F]+),\s*"([A-Z0-9]+\.WAV)"\s*\}', s)}


def wav_pcm(path):
    """-> (rate, 16-bit mono samples) of a PCM WAV (16-bit, or 8-bit unsigned; stereo is averaged)"""
    b = open(path, "rb").read()
    i, rate, bits, ch, data = 12, 22050, 16, 1, b""
    while i + 8 <= len(b):
        cid, n = b[i:i + 4], struct.unpack("<I", b[i + 4:i + 8])[0]
        if cid == b"fmt ":
            ch = struct.unpack("<H", b[i + 10:i + 12])[0]
            rate, bits = struct.unpack("<I", b[i + 12:i + 16])[0], struct.unpack("<H", b[i + 22:i + 24])[0]
        elif cid == b"data":
            data = b[i + 8:i + 8 + n]
        i += 8 + n + (n & 1)
    if bits == 8:
        s = [(v - 128) << 8 for v in data]
    else:
        s = list(struct.unpack(f"<{len(data) // 2}h", data[:len(data) // 2 * 2]))
    if ch == 2:
        s = [(s[k] + s[k + 1]) // 2 for k in range(0, len(s) - 1, 2)]
    return rate, s


def ima_encode(pcm):
    """-> bytes: sample 0 is the predictor, samples 1.. are coded (so n - 1 nibbles are stored, padded to a byte)"""
    pred, idx, nib = pcm[0], 0, []
    for x in pcm[1:]:
        step = STEP[idx]
        diff = x - pred
        code = 0
        if diff < 0:
            code, diff = 8, -diff
        d = step >> 3
        if diff >= step: code |= 4; diff -= step; d += step
        if diff >= step >> 1: code |= 2; diff -= step >> 1; d += step >> 1
        if diff >= step >> 2: code |= 1; d += step >> 2
        pred += -d if code & 8 else d
        pred = max(-32768, min(32767, pred))
        idx = max(0, min(88, idx + INDEX[code & 7]))
        nib.append(code)
    if len(nib) & 1:
        nib.append(0)
    return bytes(nib[k] | nib[k + 1] << 4 for k in range(0, len(nib), 2))


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 64
    data, out = sys.argv[1], sys.argv[2]
    sfx = None
    for d in ("SOUND/SFX", "Sound/SFX", "sound/sfx", "SOUND/Sfx"):
        if os.path.isdir(os.path.join(data, d)):
            sfx = os.path.join(data, d)
            break
    if not sfx:
        print(f"no SOUND/SFX folder in {data}", file=sys.stderr)
        return 1
    files = {n.upper(): os.path.join(sfx, n) for n in os.listdir(sfx)}
    table = slot_table()
    blobs, where, entries, pos = [], {}, [(0, 0, 0, 0)] * 64, 12 + 64 * 16
    for slot in sorted(table):
        name = table[slot]
        if name not in files:
            print(f"slot 0x{slot:02X}: {name} not found")
            continue
        if name not in where:
            rate, pcm = wav_pcm(files[name])
            if len(pcm) < 2:
                continue
            blob = ima_encode(pcm)
            where[name] = (pos, len(pcm), rate, pcm[0])
            blobs.append(blob)
            pos += len(blob)
        entries[slot] = where[name]
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, "SFX.BNK"), "wb") as f:
        f.write(b"SRSF" + struct.pack("<II", 1, 64))
        for off, n, rate, p0 in entries:
            f.write(struct.pack("<IIHhI", off, n, rate, p0, 0))
        for b in blobs:
            f.write(b)
    print(f"{len(where)} samples for {sum(1 for e in entries if e[0])} slots -> {out}/SFX.BNK ({pos // 1024} KiB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
