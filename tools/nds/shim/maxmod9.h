/* host-check stand-in for BlocksDS's maxmod9.h (the names music_nds.c uses; the real header is the SDK's) */
#ifndef MAXMOD9_SHIM_H
#define MAXMOD9_SHIM_H
#include <stdint.h>
#include <stdbool.h>
typedef uint32_t mm_word;
typedef void *mm_addr;
typedef enum { MM_STREAM_8BIT_MONO, MM_STREAM_16BIT_MONO, MM_STREAM_8BIT_STEREO, MM_STREAM_16BIT_STEREO } mm_stream_formats;
typedef enum { MM_TIMER0, MM_TIMER1, MM_TIMER2, MM_TIMER3 } mm_stream_timer;
typedef mm_word (*mm_stream_func)(mm_word length, mm_addr dest, mm_stream_formats format);
typedef struct { uint32_t sampling_rate; uint16_t buffer_length; mm_stream_func callback; mm_stream_formats format;
                 mm_stream_timer timer; bool manual; } mm_stream;
typedef struct { mm_word mod_count, samp_count; mm_addr mem_bank; int fifo_channel; } mm_ds_system;
#define FIFO_MAXMOD 11
bool mmInit(mm_ds_system *sys);
void mmStreamOpen(mm_stream *stream);
void mmStreamClose(void);
#endif
