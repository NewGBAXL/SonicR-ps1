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
int g_srUiLang;

/* ---- r_state.h ---- */
void R_PushState(void) {}
void R_PopState(void) {}
void R_SetBlendMode(R_BlendMode mode) { (void)mode; }

/* ---- sonicr_functions.h: draw entry points the console's files supply ---- */
void ColorizeTpageHiColor(int r, int g, int b) { (void)r; (void)g; (void)b; }
void Draw3DModelD3D(int xOffset, int yOffset, int zBase, int angleA, int rotation, int angleC, intptr_t objPtr, int scale)
{
    (void)xOffset; (void)yOffset; (void)zBase; (void)angleA; (void)rotation; (void)angleC; (void)objPtr; (void)scale;
}
void RenderWavingMenuBackground(void) {}
void RenderCharacterCredits(int a, int b, int c, int d, int e, int f, Player *p)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)p;
}
void RenderCharacterOnPodium(int xOff, int yOff, int zOffset, int angleC, int angleD, int angleE, Player *player)
{
    (void)xOff; (void)yOff; (void)zOffset; (void)angleC; (void)angleD; (void)angleE; (void)player;
}


/* ---- front end and pages (game/front.h, game/hud.c) ---- */
void sr_frontRaceLoad(void) {}
void sr_frontSceneTint(int r, int g, int b) { (void)r; (void)g; (void)b; }
void sr_frontPlayersInVram(void) {}
void sr_frontPictureDraw(void) {}
void sr_frontPictureLoad(const char *filename, int tbase) { (void)filename; (void)tbase; }
void sr_frontPresent(void) {}
void sr_frontSceneLoad(const char *filename) { (void)filename; }
void sr_frontTint(int r, int g, int b) { (void)r; (void)g; (void)b; }
void sr_frontNextLang(void) {}
void sr_frontParticles(void) {}
void sr_frontSubRect(int tpage, const char *filename) { (void)tpage; (void)filename; }
void sr_frontEnvModel(int a, int b, int c, int d, int e, int f, int g, int h)
{
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h;
}
void sr_frontTitleLogo(const int *x, const int *y, const unsigned *bgr, int zTop, int zBot)
{
    (void)x; (void)y; (void)bgr; (void)zTop; (void)zBot;
}

/* The front end's scratch memory: a fixed buffer until the front end is ported. */
void *sr_frontScratch(unsigned int bytes)
{
    static uint8_t s_scratch[64 * 1024] __attribute__((aligned(32)));
    return bytes <= sizeof(s_scratch) ? s_scratch : (void *)0;
}
void sr_frontRacersMoving(void) {}

/* the front end's quad queue (game/front.c) is not built on the DS yet: hud.c's menu paths call these */
volatile uint32_t g_srFrontStats[6];
void sr_frontPageLoaded(int tpage, const char *filename) { (void)tpage; (void)filename; }
int sr_frontMap(int tpage, uint16_t *tp, uint16_t *clut) { (void)tpage; (void)tp; (void)clut; return 0; }
void sr_frontAdd(int x0, int y0, int x1, int y1, int depth, uint16_t tp, uint16_t clut, int u, int v, int w, int h,
                 unsigned color)
{
    (void)x0; (void)y0; (void)x1; (void)y1; (void)depth; (void)tp; (void)clut; (void)u; (void)v; (void)w; (void)h;
    (void)color;
}
void sr_frontIris(const int16_t *x, const int16_t *y) { (void)x; (void)y; }
