/**
 * front_nds.c — the menus' and the title's 2D layer on the DS (game/front.c builds the list, this draws it).
 *
 * front.c's primitives (g_srFront, g_srFrontOrder: far to near, 320 x 240, GPU colours and blends) become GX quads under
 * identity matrices, each one a step nearer than the one before (the painter's order with a depth buffer), exactly as the
 * race HUD is drawn (world_nds.c). Textures: tex_nds.c converts the pages the list names (ndsFrontTex / ndsFrontCommit).
 * Blends: the DS has no additive blend, so half and half is alpha 16/31, B + F is alpha 24 (a lighter overlay), B + F/4 is
 * alpha 8 — the nearest of its modes, simplified and not removed (plan D17).
 * Not drawn yet: the menu scene's 3D models, the podium racers and the title's env-mapped "R" (front.c records them).
 */
#include <nds.h>
#include <stdint.h>
#include <string.h>

#include "nds_gx.h"
#include "game/front.h"

/* the PlayStation's 320 x 240 screen as GX coordinates under an identity projection (the same as world_nds.c's sky) */
static inline int fx(int x) { return x * 128 / 5 - 4096; }
static inline int fy(int y) { return 4096 - y * 512 / 15; }

static inline uint32_t gx15(uint32_t bgr)
{
    uint32_t r = (bgr & 0xFF) >> 2, g = ((bgr >> 8) & 0xFF) >> 2, b = ((bgr >> 16) & 0xFF) >> 2; /* 0x80 = 1.0 = 31 */
    if (r > 31) r = 31;
    if (g > 31) g = 31;
    if (b > 31) b = 31;
    return r | (g << 5) | (b << 10);
}

static const uint8_t kAlpha[4] = {31, 16, 24, 8}; /* SR_FB_OPAQUE, HALF, ADD, QUARTER */
static int s_seq;                                  /* primitives drawn this frame: the depth step */
static int s_trans;                                /* alternates the polygon id of translucent quads */

static uint32_t s_lastTex, s_lastPal;

static inline void bind(const NdsTexSlot *t)
{
    if (t->tex != s_lastTex) { GFX_TEX_FORMAT = t->tex; s_lastTex = t->tex; }
    if (t->pal != s_lastPal) { GFX_PAL_FORMAT = t->pal; s_lastPal = t->pal; }
}

static inline void polyFormat(int blend)
{
    if (blend == SR_FB_OPAQUE) GFX_POLY_FORMAT = POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(8);
    else GFX_POLY_FORMAT = POLY_ALPHA(kAlpha[blend & 3]) | POLY_CULL_NONE | POLY_ID(10 + (s_trans++ & 1));
}

/* the texture a primitive names, or NULL: a 15-bit page is 256 texels (the picture's second half: 64) wide */
static const NdsTexSlot *primTex(const struct SrFrontPrim *p)
{
    const unsigned tp = p->tpage & 0x19F;
    const unsigned kind = (p->colour >> 24) & 3;
    unsigned w = 0;
    if (((tp >> 7) & 3) == 2) {
        const unsigned need = (kind == SR_FP_SPRITE ? (unsigned)p->u[0] + (unsigned)p->x[1] : 256u);
        w = need > 128 ? 256 : need > 64 ? 128 : 64;
    }
    return ndsFrontTex(tp, p->clut, w);
}

static void drawPrim(const struct SrFrontPrim *p)
{
    const unsigned kind = (p->colour >> 24) & 3, blend = (p->colour >> 26) & 3;
    const int z = -1000 - (s_seq++ * 12);
    int x[4], y[4], u[4], v[4];
    if (kind == SR_FP_FLAT) {
        polyFormat(blend);
        GFX_TEX_FORMAT = 0;
        s_lastTex = 0;
        GFX_BEGIN = 1;
        GFX_COLOR = gx15(p->colour);
        static const unsigned ord[4] = {0, 1, 3, 2};
        for (int k = 0; k < 4; k++) {
            GFX_VERTEX16 = ((uint32_t)(uint16_t)fy(p->y[ord[k]]) << 16) | (uint16_t)fx(p->x[ord[k]]);
            GFX_VERTEX16 = (uint16_t)z;
        }
        GFX_END = 0;
        return;
    }
    const NdsTexSlot *ts = primTex(p);
    if (!ts) return;
    if (kind == SR_FP_SPRITE) {
        const int w = p->x[1], h = p->y[1];
        x[0] = x[3] = p->x[0], x[1] = x[2] = p->x[0] + w;
        y[0] = y[1] = p->y[0], y[2] = y[3] = p->y[0] + h;
        u[0] = u[3] = p->u[0] * 16 + 1, u[1] = u[2] = (p->u[0] + w) * 16 - 1;
        v[0] = v[1] = p->v[0] * 16 + 1, v[2] = v[3] = (p->v[0] + h) * 16 - 1;
    } else { /* the GPU's order 0 1 / 2 3 as the perimeter 0 1 3 2; texel centres */
        static const unsigned ord[4] = {0, 1, 3, 2};
        for (int k = 0; k < 4; k++) {
            x[k] = p->x[ord[k]], y[k] = p->y[ord[k]];
            u[k] = p->u[ord[k]] * 16 + 8, v[k] = p->v[ord[k]] * 16 + 8;
        }
    }
    polyFormat(blend);
    bind(ts);
    GFX_BEGIN = 1;
    GFX_COLOR = gx15(p->colour);
    for (int k = 0; k < 4; k++) {
        GFX_TEX_COORD = (uint32_t)(u[k] & 0xFFFF) | ((uint32_t)v[k] << 16);
        GFX_VERTEX16 = ((uint32_t)(uint16_t)fy(y[k]) << 16) | (uint16_t)fx(x[k]);
        GFX_VERTEX16 = (uint16_t)z;
    }
    GFX_END = 0;
}

/* the title's "PRESS START BUTTON": one Gouraud quad in the GPU's order with per-corner colours */
static const NdsTexSlot *logoTex(void)
{
    return ndsFrontTex(g_srFrontLogo.tpage & 0x19F, g_srFrontLogo.clut, 0);
}

static void drawLogo(void)
{
    const struct SrFrontLogo *o = &g_srFrontLogo;
    const NdsTexSlot *ts = logoTex();
    if (!ts) return;
    const int z = -1000 - (s_seq++ * 12);
    static const unsigned ord[4] = {0, 1, 3, 2};
    polyFormat(SR_FB_OPAQUE);
    bind(ts);
    GFX_BEGIN = 1;
    for (int k = 0; k < 4; k++) {
        const unsigned i = ord[k];
        GFX_COLOR = gx15(o->bgr[i]);
        GFX_TEX_COORD = (uint32_t)((o->u[i] * 16 + 8) & 0xFFFF) | ((uint32_t)(o->v[i] * 16 + 8) << 16);
        GFX_VERTEX16 = ((uint32_t)(uint16_t)fy(o->y[i]) << 16) | (uint16_t)fx(o->x[i]);
        GFX_VERTEX16 = (uint16_t)z;
    }
    GFX_END = 0;
}

void ndsFrontDraw(void)
{
    if (!g_srFront || !g_srFrontOrder || !g_srFrontZ) return;
    const int n = g_srFrontCount;

    /* the pages this frame needs, converted before anything is drawn */
    for (int i = 0; i < n; i++) {
        const struct SrFrontPrim *p = &g_srFront[g_srFrontOrder[i]];
        if (((p->colour >> 24) & 3) != SR_FP_FLAT) (void)primTex(p);
    }
    if (g_srFrontLogo.active) (void)logoTex();
    ndsFrontCommit();
    if (g_srFrontLogo.active) ndsSubCaptureBackground(g_srFrontLogo.tpage & 0x19F, g_srFrontLogo.clut); /* the bottom screen's background */

    glClearColor(0, 0, 0, 31);
    MATRIX_CONTROL = GL_PROJECTION;
    MATRIX_IDENTITY = 0;
    MATRIX_CONTROL = GL_MODELVIEW;
    MATRIX_IDENTITY = 0;
    s_lastTex = s_lastPal = 0xFFFFFFFFu;
    s_seq = 0;
    s_trans = 0;
    int logo = g_srFrontLogo.active;
    for (int i = 0; i < n; i++) {
        const int idx = g_srFrontOrder[i];
        if (logo && g_srFrontZ[idx] <= g_srFrontLogo.bucket) drawLogo(), logo = 0;
        drawPrim(&g_srFront[idx]);
    }
    if (logo) drawLogo();
    glFlush(1); /* translucent polygons in submission order; swap at the next vertical blank */
}

/* the PlayStation's front-end overlay does not exist here: front.c's race load tells it the arena is gone */
void sr_frontOverlayLost(void) {}
