/**
 * music_nds.c — the soundtrack on the Nintendo DS: CD audio tracks 2-21 streamed from the card (phase N4).
 *
 * The game asks for the music through the PlayStation console's CD-audio calls (sr_cdaPlay / Halt / Volume, PauseCD /
 * ResumeCD around the loads). Here each track is a file MUSIC/TRKnn.PCM made on the host by tools/nds/mkmusic.py: 16-bit
 * stereo at the DS mixer's own rate of 32,768 Hz (a band-limited resample of the 44.1 kHz rip, so the hardware does not
 * have to alias it). Only a ring of RING_BYTES is in RAM: the main thread keeps it full from the card (platform_frame and
 * the menus' pump call ndsMusicPump), and maxmod's stream callback, which runs in the interrupt, copies the next block
 * out of it. A hold (a pack read is coming) or an empty ring gives silence and the song carries on where it stopped.
 */

#include <maxmod9.h>
#include <nds.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sonicr_functions.h"

#define RING_BYTES  (64 * 1024) /* half a second of audio */
#define READ_BYTES  (8 * 1024)
#define STREAM_RATE 32768
#define BLOCK_SAMPLES 2048 /* maxmod's stream buffer: 62 ms; the callback is called for half of it at a time */

typedef struct {
    char magic[4]; /* "SRMU" */
    uint32_t rate; /* 32768 */
    uint32_t frames;
    uint32_t loopStart; /* frame the song returns to when it loops */
} MusicHeader;

static uint8_t s_ring[RING_BYTES] __attribute__((aligned(4)));
static volatile uint32_t s_wr, s_rd; /* byte counters; the data is s_ring[count % RING_BYTES] */
static volatile int s_hold;          /* a pack read is under way: silence, nothing consumed */
static volatile int s_playing;       /* a song is open (the ring may still run dry) */
static volatile int s_volume = 128;  /* Mix_VolumeMusic 0..128 */
static int s_loop;
static FILE *s_file;
static uint32_t s_dataStart, s_loopStart, s_frames, s_frameAt;
static int s_started; /* mmInit and the stream are up */

/* the maxmod stream callback, in the interrupt: `length` stereo samples of 16 bits */
static mm_word streamCallback(mm_word length, mm_addr dest, mm_stream_formats format)
{
    (void)format;
    uint8_t *out = (uint8_t *)dest;
    uint32_t want = length * 4u;
    uint32_t have = 0;
    if (s_playing && !s_hold) {
        have = s_wr - s_rd;
        if (have > want) have = want;
        uint32_t off = s_rd % RING_BYTES, first = RING_BYTES - off;
        if (first > have) first = have;
        memcpy(out, s_ring + off, first);
        if (have > first) memcpy(out + first, s_ring, have - first);
        const int vol = s_volume;
        if (vol < 128) {
            int16_t *p = (int16_t *)out;
            for (uint32_t i = 0; i < have / 2; i++) p[i] = (int16_t)((p[i] * vol) >> 7);
        }
        s_rd += have;
    }
    if (have < want) memset(out + have, 0, want - have);
    return length;
}

static void startStream(void)
{
    if (s_started) return;
    mm_ds_system sys = {.mod_count = 0, .samp_count = 0, .mem_bank = 0, .fifo_channel = FIFO_MAXMOD};
    if (!mmInit(&sys)) return;
    mm_stream st = {.sampling_rate = STREAM_RATE,
                    .buffer_length = BLOCK_SAMPLES,
                    .callback = streamCallback,
                    .format = MM_STREAM_16BIT_STEREO,
                    .timer = MM_TIMER0,
                    .manual = false};
    mmStreamOpen(&st);
    s_started = 1;
}

/* read from the song into the free part of the ring; at the end of a looping song, back to its loop point */
void ndsMusicPump(void)
{
    if (!s_playing || !s_file) return;
    for (;;) {
        const uint32_t used = s_wr - s_rd;
        if (RING_BYTES - used < READ_BYTES) return;
        const uint32_t left = (s_frames - s_frameAt) * 4u;
        if (left == 0) {
            if (!s_loop) { /* a song that plays once: the ring drains, then silence */
                fclose(s_file);
                s_file = 0;
                return;
            }
            fseek(s_file, (long)(s_dataStart + s_loopStart * 4u), SEEK_SET);
            s_frameAt = s_loopStart;
            continue;
        }
        uint32_t off = s_wr % RING_BYTES;
        uint32_t n = READ_BYTES < left ? READ_BYTES : left;
        if (n > RING_BYTES - off) n = RING_BYTES - off; /* up to the end of the ring; the next read starts at its top */
        size_t got = fread(s_ring + off, 1, n, s_file);
        if (got == 0) { s_frames = s_frameAt; continue; }
        got &= ~3u;
        s_wr += (uint32_t)got;
        s_frameAt += (uint32_t)(got / 4u);
    }
}

void sr_cdaHalt(void)
{
    s_playing = 0;
    if (s_file) { fclose(s_file); s_file = 0; }
    s_rd = s_wr = 0;
}

void sr_cdaPlay(int track, int loop)
{
    sr_cdaHalt();
    char path[32];
    snprintf(path, sizeof(path), "MUSIC/TRK%02d.PCM", track);
    s_file = fopen(path, "rb");
    if (!s_file) return; /* no music file: the game runs silent */
    MusicHeader h;
    if (fread(&h, 1, sizeof(h), s_file) != sizeof(h) || memcmp(h.magic, "SRMU", 4) != 0 || h.rate != STREAM_RATE) {
        fclose(s_file);
        s_file = 0;
        return;
    }
    s_dataStart = sizeof(h);
    s_frames = h.frames;
    s_loopStart = h.loopStart < h.frames ? h.loopStart : 0;
    s_frameAt = 0;
    s_loop = loop;
    startStream();
    s_playing = 1;
    ndsMusicPump(); /* fill the ring before the first block is asked for */
}

void sr_cdaVolume(int volume) { s_volume = volume < 0 ? 0 : volume > 128 ? 128 : volume; }

/* a pack read is coming: the ring stays as it is, the stream plays silence until it ends */
void PauseCD(void) { s_hold = 1; }
void ResumeCD(void) { s_hold = 0; }
int sr_cdaHoldPush(void)
{
    const int before = s_hold;
    s_hold = 1;
    return before;
}
void sr_cdaHoldPop(int held)
{
    if (!held) s_hold = 0;
}
int RunningFromSlowMedia(void) { return 1; } /* an SD card: the loads hold the music (it would run dry anyway) */
