/**
 * render_stub_nds.c — draw-side stand-ins for the Nintendo DS (phase N0b).
 *
 * The DS links the shared game files plus the host twin's null drawing (source/sdl/twin/null_*.c: the track, racers,
 * grid, HUD ... Render* functions that do nothing). What is left is what the PlayStation console's own files provide
 * for the shared code: the R_* state calls, the front end's page and scene hooks (game/front.c), the HUD's quads
 * (game/hud.c), a few draw entry points. All empty here. Phase N1a replaces this file with the GX backend; the
 * signatures are the headers' or the callers' (extracted by tools/nds/host_check.sh's link, which fails on a mismatch).
 */

#include <stdint.h>

#include "sonicr_types.h"
#include "sonicr_functions.h"
#include "r_state.h"
#include "game/front.h"
#include "game/racers.h"

/* ---- state shared with the front end / racers (console globals) ---- */
int g_srFrameskip;


/* ---- r_state.h ---- */




/* ---- sonicr_functions.h: draw entry points the console's files supply ---- */







/* ---- front end and pages (game/front.h, game/hud.c) ---- */














/* The front end's scratch memory: a fixed buffer until the front end is ported. */



/* the front end's quad queue (game/front.c) is not built on the DS yet: hud.c's menu paths call these */





