#!/usr/bin/env python3
"""mkmusic.py — the soundtrack for the Nintendo DS port (docs/nds/music.md).

    python3 -I tools/nds/mkmusic.py SRC_DIR OUT_DIR [--only 6,7]

SRC_DIR holds the CD tracks the game asks for, numbered 2-21 as the PC game does: track2.son ... track21.son (raw
44.1 kHz 16-bit stereo, the soundtrack as ripped from your own Sonic R CD) or the same names with .wav / .flac / .mp3 /
.ogg. OUT_DIR gets TRK02.PCM ... TRK21.PCM: 16-bit stereo at 32,768 Hz, the DS mixer's own rate, band-limited by a
proper resampler (so the hardware never aliases it), with a 16-byte header. The game streams them from the card a
block at a time; nothing is kept in RAM but a 64 KiB ring (source/nds/src/music_nds.c).

The resampler is ffmpeg (soxr when it has it, else its own swr at high precision) or, without ffmpeg, scipy's
polyphase filter. Nothing from your music is committed to the repository.
"""
import os
import shutil
import struct
import subprocess
import sys

RATE = 32768
EXTS = (".son", ".wav", ".flac", ".mp3", ".ogg")


def find(src, n):
    for ext in EXTS:
        for name in (f"track{n}{ext}", f"track{n:02d}{ext}", f"TRACK{n}{ext.upper()}", f"TRACK{n:02d}{ext.upper()}"):
            p = os.path.join(src, name)
            if os.path.exists(p):
                return p
    return None


def via_ffmpeg(path):
    exe = shutil.which("ffmpeg")
    if not exe:  # the MSYS2 shell's PATH does not include the MinGW folders where pacman puts it
        for d in ("/mingw64/bin", "/ucrt64/bin", "/clang64/bin", "C:/msys64/mingw64/bin", "C:/msys64/ucrt64/bin"):
            for name in ("ffmpeg.exe", "ffmpeg"):
                if os.path.exists(os.path.join(d, name)):
                    exe = os.path.join(d, name)
                    break
            if exe:
                break
    if not exe:
        return None
    pre = ["-f", "s16le", "-ar", "44100", "-ac", "2"] if path.lower().endswith(".son") else []
    for flt in ("aresample=%d:resampler=soxr:precision=28:dither_method=triangular_hp" % RATE,
                "aresample=%d:filter_size=64:phase_shift=15" % RATE):
        r = subprocess.run([exe, "-v", "error", *pre, "-i", path, "-af", flt, "-ac", "2", "-f", "s16le", "-"],
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if r.returncode == 0 and r.stdout:
            return r.stdout
    return None


def via_scipy(path):
    try:
        import numpy as np
        from scipy.signal import resample_poly
    except ImportError:
        return None
    if not path.lower().endswith(".son"):
        return None  # other containers need ffmpeg
    a = np.frombuffer(open(path, "rb").read(), dtype="<i2")
    a = a[: len(a) // 2 * 2].reshape(-1, 2).astype(np.float64)
    out = resample_poly(a, 8192, 11025, axis=0, window=("kaiser", 12.0))  # 32768 / 44100 = 8192 / 11025
    return np.clip(np.rint(out), -32768, 32767).astype("<i2").tobytes()


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    only = None
    if "--only" in sys.argv:
        only = {int(x) for x in sys.argv[sys.argv.index("--only") + 1].split(",")}
        args = [a for a in args if not a[0].isdigit() or not set(a) <= set("0123456789,")]
    if len(args) != 2:
        print(__doc__)
        return 64
    src, out = args
    os.makedirs(out, exist_ok=True)
    done = missing = 0
    for n in range(2, 22):
        if only and n not in only:
            continue
        p = find(src, n)
        if not p:
            print(f"track {n}: not found in {src}")
            missing += 1
            continue
        pcm = via_ffmpeg(p) or via_scipy(p)
        if pcm is None:
            print("no resampler: install ffmpeg (pacman -S mingw-w64-x86_64-ffmpeg) or python scipy", file=sys.stderr)
            return 1
        frames = len(pcm) // 4
        dst = os.path.join(out, f"TRK{n:02d}.PCM")
        with open(dst, "wb") as f:
            f.write(b"SRMU" + struct.pack("<III", RATE, frames, 0))
            f.write(pcm[: frames * 4])
        print(f"track {n}: {frames / RATE:6.1f} s -> {dst} ({len(pcm) // 1024} KiB)")
        done += 1
    print(f"{done} tracks written, {missing} missing")
    return 0 if done else 1


if __name__ == "__main__":
    sys.exit(main())
