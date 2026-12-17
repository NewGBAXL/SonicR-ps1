/**
 * sound_stub_nds.c — silent audio for the Nintendo DS (phase N0b); the driver is phase N4 (libnds/maxmod).
 *
 * The shared sound logic (the sound directory) runs on the oracle's silent mixer (oracle/sdl_fake.c) as on the host twin. What
 * the PlayStation console supplies below it is the SPU / CD-audio layer (source/ps1/audio/sr_sound.h) and the CD
 * pause calls; all empty here.
 */

#include "sonicr_functions.h"

/* ---- CD audio: music_nds.c ---- */

/* ---- sound effects (the console's SPU voices) ---- */
void sr_sndClipLoad(int clip) { (void)clip; }
void sr_sndClipPlay(void) {}
void sr_sndClipStop(void) {}
long sr_sndWavLen(const char *path) { (void)path; return 0; }

/* ---- memory card (the console's save layer, source/ps1/save/) ---- */
int sr_cardCloseOK(void) { return 1; }
void sr_cardDropCaches(void) {}

