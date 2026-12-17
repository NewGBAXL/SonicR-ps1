# Music on the DS (N4, first part)

The soundtrack is the PC game's CD audio, tracks 2-21 (docs/ps1/music-map.md). The shared game code calls the
PlayStation console's CD-audio functions; `source/nds/src/music_nds.c` implements them with maxmod's stream.

- **Format**: `MUSIC/TRKnn.PCM` on the card (`fat:/sonicr/MUSIC`): 16-byte header (`SRMU`, rate, frames, loop start) and
  16-bit stereo PCM at 32,768 Hz, the DS mixer's rate. Band-limited resample done on the host (`tools/nds/mkmusic.py`),
  no lossy coding: the best the hardware can play. About 125 KiB per second, 55 minutes = 400 MB of card.
- **Streaming**: a 64 KiB ring in RAM; `ndsMusicPump()` (every game frame and in the menus' event pump) reads 8 KiB
  blocks from the card; maxmod's callback (interrupt) copies the next block out. A hold (`PauseCD`, `sr_cdaHoldPush`,
  around every pack read: `RunningFromSlowMedia()` is 1) or an empty ring plays silence and the song resumes where it was.
- **Looping**: tracks that loop (the courses, the menus) return to frame 0; once-tracks end.
- **Volume**: `sr_cdaVolume` (0-128) scales in the callback.

Make the files (your own rip; nothing of it is committed):

    python3 -I tools/nds/mkmusic.py "/c/dev/Sonic R/SOUND/MUSIC" build/ps1data/MUSIC
    tools/nds/stage_sd.sh build/ps1data "/c/dev/Sonic R" /path/to/SD

Needs ffmpeg (`pacman -S mingw-w64-x86_64-ffmpeg`) or python scipy for `.son` input.

## Effects (N4, second part)

`tools/nds/mkfx.py GAME_DATA_DIR build/ps1data/SFX` turns the install's `SOUND/SFX/*.WAV` into `SFX/SFX.BNK`: one IMA ADPCM
sample per effect file (4 bits, the DS's own format, at the file's own rate; slots sharing a file share the sample). The
game's sound calls (`sr_snd*`, audio/sr_sound.h) are mixed in software, 8 voices, into the music's stream callback
(`music_nds.c`): the voice steps through its sample at rate x freq / 22050 (the game's pitch for the engines and rotor;
22050 = as recorded), linear interpolation, volume 0-128 (one-shots) or 0-256 (pitched voices), centred as the original.
The samples stay in RAM (about 400 KiB at most, the most played first). The replay commentary clips are not played yet.
