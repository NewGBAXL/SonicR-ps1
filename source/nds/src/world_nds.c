/**
 * world_nds.c — the track drawn by the DS's geometry engine (phase N1a, first light).
 *
 * What is drawn: the course pack's track parts (docs/ps1/asset-format.md), as the PlayStation's world renderer sees
 * them: strip faces of four vertices (vertex 2f, 2f+1, 2f+3, 2f+2), each with a texture reference, vertex colours
 * (15-bit, a PlayStation GPU colour where 16 of 31 is neutral) or one flat colour. The camera is the game's own
 * (g_camInt*, g_viewMtx), so the picture follows the race logic.
 *
 * How, with no floating point and no per-vertex maths on the ARM:
 *  - Vertices are sent as the pack stores them: int16 world positions, read by the GX as 1.3.12 (value / 4096).
 *  - The model-view matrix carries the scale: the game's 4.12 view rows are loaded as entries of 20.12 raw value
 *    m << 12, so the view-space result is in world units (cx, cy, cz of the game's own formulae), and the translation
 *    is -R * camera. The projection then has w = cz and the x / y factors of the PlayStation's field of view
 *    (focal 256 on 320 x 240 = focal 204.8 on 256 x 192, the same picture).
 *  - Parts are culled with the game's sphere test (behind the eye, past the far distance, off the screen) and sent
 *    near to far, so that when the 6144-vertex budget runs out it is the far ones that are lost.
 *
 * Not yet: decorations, the ground grid, the sky, racers, back-face culling (faces are double sided), texture
 * animation. Each is a later piece of N1a.
 */
#include <nds.h>
#include <stdint.h>
#include <string.h>

#include "pack_core.h"
#ifndef static_assert /* gen/srpack.h checks its record sizes (as pack_core.c does) */
#define static_assert _Static_assert
#endif
#include "gen/srpack.h"
#include "nds_gx.h"
#include "game/racers.h"

extern int g_camIntX, g_camIntY, g_camIntZ;
extern int g_viewMtx[16];
extern int g_farClipDepth;
const uint8_t *sr_coursePack(uint32_t *generation);

NdsGxStats g_ndsGx;

#define FAR_PERCENT   60     /* plan D18: the PlayStation's draw distance, 60 % of the PC's */
#define NEAR_PLANE    32
/* View space is world units / VIEW_DIV: the geometry engine clips with fixed-point products that overflow when the clip
 * coordinates are large (distant polygons crossing a screen edge flew across the whole screen at world-unit scale). */
#ifndef NDS_VIEW_SHIFT
#define NDS_VIEW_SHIFT 4
#endif
#define VIEW_SHIFT    NDS_VIEW_SHIFT
#define VERTEX_BUDGET (6144 - 64)
#define MAX_PARTS     1024

static uint32_t s_gen = 0xFFFFFFFFu;
static const struct SrCourseInfo *s_info;
static const struct SrPart *s_parts;
static const struct SrVertex *s_pv;
static const struct SrStripFace *s_pf;
static const struct SrTexRef *s_tref;

void ndsGxInit(void)
{
    glInit();
    glEnable(GL_TEXTURE_2D | GL_ALPHA_TEST);
    glAlphaFunc(0);
    glClearColor(12, 20, 31, 31);   /* sky blue until the sky is drawn */
    glClearPolyID(0);
    glClearDepth(GL_MAX_DEPTH);
    glViewport(0, 0, 255, 191);
    vramSetBankA(VRAM_A_TEXTURE);
    vramSetBankB(VRAM_B_TEXTURE);
    vramSetBankC(VRAM_C_TEXTURE);
    vramSetBankD(VRAM_D_TEXTURE);
    vramSetBankE(VRAM_E_TEX_PALETTE);
}

static void bindCourse(const uint8_t *pack)
{
    uint32_t size;
    s_info = (const struct SrCourseInfo *)sr_packSection(pack, SRPK_ID('I', 'N', 'F', 'O'), &size);
    s_parts = (const struct SrPart *)sr_packSection(pack, SRPK_ID('P', 'A', 'R', 'T'), &size);
    s_pv = (const struct SrVertex *)sr_packSection(pack, SRPK_ID('P', 'V', 'T', 'X'), &size);
    s_pf = (const struct SrStripFace *)sr_packSection(pack, SRPK_ID('P', 'F', 'A', 'C'), &size);
    s_tref = (const struct SrTexRef *)sr_packSection(pack, SRPK_ID('T', 'R', 'E', 'F'), &size);
    swiWaitForVBlank(); /* nothing of the last frame still reads the texture banks */
    swiWaitForVBlank();
    ndsTexBind(pack);
}

/* projection: x, y factors of the PlayStation's field of view on 256 x 192, w = cz, depth from near to far */
static void loadProjection(int32_t far)
{
    far >>= VIEW_SHIFT;
    const int32_t n = NEAR_PLANE >> VIEW_SHIFT;
    int32_t a = (int32_t)((((int64_t)(far + n)) << 12) / (far - n));
    int32_t b = -(int32_t)((((int64_t)2 * far * n) << 12) / (far - n));
    MATRIX_CONTROL = GL_PROJECTION;
    MATRIX_LOAD4x4 = 6554;  /* 1.6    = 204.8 / 128 */
    MATRIX_LOAD4x4 = 0;
    MATRIX_LOAD4x4 = 0;
    MATRIX_LOAD4x4 = 0;
    MATRIX_LOAD4x4 = 0;
    MATRIX_LOAD4x4 = 8738;  /* 2.1333 = 204.8 / 96  */
    MATRIX_LOAD4x4 = 0;
    MATRIX_LOAD4x4 = 0;
    MATRIX_LOAD4x4 = 0;
    MATRIX_LOAD4x4 = 0;
    MATRIX_LOAD4x4 = a;
    MATRIX_LOAD4x4 = 4096;  /* w = cz */
    MATRIX_LOAD4x4 = 0;
    MATRIX_LOAD4x4 = 0;
    MATRIX_LOAD4x4 = b;
    MATRIX_LOAD4x4 = 0;
}

/* the game's view rows (cx, cy, cz in world units from a vertex in world units) as a GX 4x3 matrix; columns first */
static void loadView(const int16_t m[9], int32_t cx, int32_t cy, int32_t cz)
{
    int64_t tx = -((int64_t)m[0] * cx + (int64_t)m[1] * cy + (int64_t)m[2] * cz) >> VIEW_SHIFT;
    int64_t ty = -((int64_t)m[3] * cx + (int64_t)m[4] * cy + (int64_t)m[5] * cz) >> VIEW_SHIFT;
    int64_t tz = -((int64_t)m[6] * cx + (int64_t)m[7] * cy + (int64_t)m[8] * cz) >> VIEW_SHIFT;
    const int sh = 12 - VIEW_SHIFT;
    MATRIX_CONTROL = GL_MODELVIEW;
    MATRIX_LOAD4x3 = (int32_t)m[0] << sh;   /* x column: what vertex x adds to (cx, cy, cz) */
    MATRIX_LOAD4x3 = (int32_t)m[3] << sh;
    MATRIX_LOAD4x3 = (int32_t)m[6] << sh;
    MATRIX_LOAD4x3 = (int32_t)m[1] << sh;   /* y column */
    MATRIX_LOAD4x3 = (int32_t)m[4] << sh;
    MATRIX_LOAD4x3 = (int32_t)m[7] << sh;
    MATRIX_LOAD4x3 = (int32_t)m[2] << sh;   /* z column */
    MATRIX_LOAD4x3 = (int32_t)m[5] << sh;
    MATRIX_LOAD4x3 = (int32_t)m[8] << sh;
    MATRIX_LOAD4x3 = (int32_t)tx;           /* translation, raw 20.12 */
    MATRIX_LOAD4x3 = (int32_t)ty;
    MATRIX_LOAD4x3 = (int32_t)tz;
}

/* a PlayStation GPU colour (15-bit, 16 of 31 = neutral) as a GX colour (31 = full): doubled and clamped per channel */
static inline uint32_t gxColour(uint32_t c)
{
    uint32_t r = (c & 31) * 2, g = ((c >> 5) & 31) * 2, b = ((c >> 10) & 31) * 2;
    if (r > 31) r = 31;
    if (g > 31) g = 31;
    if (b > 31) b = 31;
    return r | (g << 5) | (b << 10);
}

static inline void vtx(const struct SrVertex *v, uint32_t colour, int u, int t)
{
    GFX_COLOR = colour;
    GFX_TEX_COORD = (uint32_t)((u << 4) & 0xFFFF) | ((uint32_t)(t << 4) << 16);
    GFX_VERTEX16 = ((uint32_t)(uint16_t)v->y << 16) | (uint16_t)v->x;
    GFX_VERTEX16 = (uint16_t)v->z;
}

/* one limb's matrix: the racer module's GTE rotation (rows x, -y, z, quarter units: GTE value = 4 x world) and
 * translation as a GX 4x3 matrix whose output is in world units, for int16 model vertices read as value / 4096 */
static void loadLimb(const struct SrRacerLimb *L)
{
    MATRIX_CONTROL = GL_MODELVIEW;
    MATRIX_LOAD4x3 = (int32_t)L->r[0] << (10 - VIEW_SHIFT);
    MATRIX_LOAD4x3 = -((int32_t)L->r[3] << (10 - VIEW_SHIFT));
    MATRIX_LOAD4x3 = (int32_t)L->r[6] << (10 - VIEW_SHIFT);
    MATRIX_LOAD4x3 = (int32_t)L->r[1] << (10 - VIEW_SHIFT);
    MATRIX_LOAD4x3 = -((int32_t)L->r[4] << (10 - VIEW_SHIFT));
    MATRIX_LOAD4x3 = (int32_t)L->r[7] << (10 - VIEW_SHIFT);
    MATRIX_LOAD4x3 = (int32_t)L->r[2] << (10 - VIEW_SHIFT);
    MATRIX_LOAD4x3 = -((int32_t)L->r[5] << (10 - VIEW_SHIFT));
    MATRIX_LOAD4x3 = (int32_t)L->r[8] << (10 - VIEW_SHIFT);
    MATRIX_LOAD4x3 = L->t[0] * (1024 >> VIEW_SHIFT);
    MATRIX_LOAD4x3 = -L->t[1] * (1024 >> VIEW_SHIFT);
    MATRIX_LOAD4x3 = L->t[2] * (1024 >> VIEW_SHIFT);
}

static inline void cvtx(const struct SrCharVertex *v, uint32_t colour, unsigned uv)
{
    GFX_COLOR = colour;
    GFX_TEX_COORD = ((uv & 0xFF) << 4) | (((uv >> 8) & 0xFF) << 4) << 16;
    GFX_VERTEX16 = ((uint32_t)(uint16_t)v->y << 16) | (uint16_t)v->x;
    GFX_VERTEX16 = (uint16_t)v->z;
}

static struct SrRacerDraw s_racers[SR_RACERS];

/* the racers (Sonic and the others the game shows), before the track so that the vertex budget never costs them */
static void drawRacers(int32_t far, int *verts)
{
    sr_racersLoad(); /* reads the race's racer packs when the set changed (once per race) */
    int n = sr_racersFrame(s_racers, far);
    g_ndsGx.racers = n;
    int faces = 0;
    uint32_t lastTex = 0xFFFFFFFFu, lastPal = 0xFFFFFFFFu;
    for (int r = 0; r < n; r++) {
        const struct SrRacerDraw *rd = &s_racers[r];
        const struct SrRacerModel *m = rd->model;
        for (unsigned l = 0; l < rd->nlimbs; l++) {
            const struct SrCharLimb *L = &m->limbs[l];
            if ((rd->lodCut && L->fcount < rd->lodCut) || !L->vcount) continue;
            loadLimb(&rd->limb[l]);
            for (int quad = 0; quad < 2; quad++) {
                GFX_BEGIN = quad ? 1 : 0; /* quads, then triangles */
                const struct SrCharFace *f = &m->faces[L->ffirst];
                for (unsigned k = 0; k < L->fcount; k++, f++) {
                    if (((f->flags & 1) != 0) != (quad != 0)) continue;
                    if (*verts + 4 > VERTEX_BUDGET) break;
                    const NdsTexSlot *ts = ndsRacerTex(f->page);
                    if (!ts->tex) continue;
                    if (ts->tex != lastTex) { GFX_TEX_FORMAT = ts->tex; lastTex = ts->tex; }
                    if (ts->pal != lastPal) { GFX_PAL_FORMAT = ts->pal; lastPal = ts->pal; }
                    cvtx(&m->verts[f->v0], gxColour(rd->light[f->v0]), f->u0 | (unsigned)f->t0 << 8);
                    cvtx(&m->verts[f->v1], gxColour(rd->light[f->v1]), f->u1 | (unsigned)f->t1 << 8);
                    cvtx(&m->verts[f->v2], gxColour(rd->light[f->v2]), f->u2 | (unsigned)f->t2 << 8);
                    if (quad) cvtx(&m->verts[f->v3], gxColour(rd->light[f->v3]), f->u3 | (unsigned)f->t3 << 8);
                    *verts += quad ? 4 : 3;
                    faces++;
                }
                GFX_END = 0;
            }
        }
    }
    g_ndsGx.racerFaces = faces;
}

typedef struct {
    int32_t z;
    uint16_t idx;
} Cand;

void ndsWorldDraw(void)
{
    uint32_t gen = 0;
    const uint8_t *pack = sr_coursePack(&gen);
    if (!pack) return;
    if (gen != s_gen) {
        bindCourse(pack);
        s_gen = gen;
    }
    if (!s_info || !s_parts || !s_pv || !s_pf || !s_tref) return;

    g_ndsGx.polyRam = GFX_POLYGON_RAM_USAGE;
    g_ndsGx.vtxRam = GFX_VERTEX_RAM_USAGE;

    const int32_t cx = g_camIntX, cy = g_camIntY, cz = g_camIntZ;
    int16_t m[9];
    static const unsigned kUsed[9] = {0, 4, 8, 1, 5, 9, 2, 6, 10}; /* draw_frame.cpp gameCamera */
    for (unsigned i = 0; i < 9; i++) m[i] = (int16_t)g_viewMtx[kUsed[i]];
    int32_t far = (int32_t)(uint16_t)g_farClipDepth * 8 * FAR_PERCENT / 100;
    if (far < 1024) far = 1024;

    /* parts that can be seen, nearest first */
    static Cand cand[MAX_PARTS];
    unsigned nc = 0, np = s_info->nparts;
    if (np > MAX_PARTS) np = MAX_PARTS;
    for (unsigned i = 0; i < np; i++) {
        const struct SrPart *p = &s_parts[i];
        if (p->radius == 0xFFFF || p->fcount == 0) continue;
        int32_t dx = p->ox - cx, dy = p->oy - cy, dz = p->oz - cz;
        int32_t vx = (m[0] * dx + m[1] * dy + m[2] * dz) >> 12;
        int32_t vy = (m[3] * dx + m[4] * dy + m[5] * dz) >> 12;
        int32_t vz = (m[6] * dx + m[7] * dy + m[8] * dz) >> 12;
        int32_t r = p->radius;
        if (vz + r < 0 || vz - r > far) continue;
        /* off the screen: |x| * 256 > 160 z + 302 r, and the same for y with 120 */
        int32_t ax = vx < 0 ? -vx : vx, ay = vy < 0 ? -vy : vy;
        if (ax * 256 - 160 * vz > r * 302) continue;
        if (ay * 256 - 120 * vz > r * 302) continue;
        if (nc < MAX_PARTS) {
            /* insertion sort by depth, nearest first */
            unsigned k = nc++;
            while (k > 0 && cand[k - 1].z > vz) { cand[k] = cand[k - 1]; k--; }
            cand[k].z = vz;
            cand[k].idx = (uint16_t)i;
        }
    }

    /* The far plane sits half as far again as the cull distance, and polygons that cross it are dropped (a polygon
     * rendered across the far plane without clipping warped over the whole screen on hardware-like emulation) */
    loadProjection(far + far / 2);
    GFX_POLY_FORMAT = POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(2);
    int verts = 0;
    drawRacers(far, &verts);
    loadView(m, cx, cy, cz);

    GFX_POLY_FORMAT = POLY_ALPHA(31) | POLY_CULL_NONE | POLY_ID(1);
    GFX_BEGIN = 1; /* quads */

    unsigned slotCount = 0;
    const NdsTexSlot *slot = ndsTexSlots(&slotCount);
    int faces = 0, skipped = 0;
    uint32_t lastTex = 0xFFFFFFFFu, lastPal = 0xFFFFFFFFu;

    for (unsigned c = 0; c < nc; c++) {
        const struct SrPart *p = &s_parts[cand[c].idx];
        const struct SrVertex *v = &s_pv[p->vfirst];
        const struct SrStripFace *f = &s_pf[p->ffirst];
        for (unsigned k = 0; k < p->fcount; k++, f++) {
            if (verts + 4 > VERTEX_BUDGET) { skipped += (int)(p->fcount - k); break; }
            unsigned ti = f->tref;
            if (ti >= slotCount || !slot[ti].tex) { skipped++; continue; }
            const struct SrTexRef *t = &s_tref[ti];
            const struct SrVertex *q0 = &v[2 * k], *q1 = &v[2 * k + 1], *q2 = &v[2 * k + 3], *q3 = &v[2 * k + 2];
            if (slot[ti].tex != lastTex) { GFX_TEX_FORMAT = slot[ti].tex; lastTex = slot[ti].tex; }
            if (slot[ti].pal != lastPal) { GFX_PAL_FORMAT = slot[ti].pal; lastPal = slot[ti].pal; }

            /* the pack's texels are inclusive: the far corners sit one texel further, on the texel's far edge */
            int u0 = t->u0, u1 = t->u1, u2 = t->u2, u3 = t->u3;
            int w0 = t->v0, w1 = t->v1, w2 = t->v2, w3 = t->v3;
            int umin = u0 < u1 ? u0 : u1; if (u2 < umin) umin = u2; if (u3 < umin) umin = u3;
            int wmin = w0 < w1 ? w0 : w1; if (w2 < wmin) wmin = w2; if (w3 < wmin) wmin = w3;
            u0 += u0 > umin; u1 += u1 > umin; u2 += u2 > umin; u3 += u3 > umin;
            w0 += w0 > wmin; w1 += w1 > wmin; w2 += w2 > wmin; w3 += w3 > wmin;

            uint32_t c0, c1, c2, c3;
            if (f->flags & 0x80) {
                c0 = c1 = c2 = c3 = gxColour(f->flat);
            } else {
                c0 = gxColour(q0->rgb & 0x7FFF); c1 = gxColour(q1->rgb & 0x7FFF);
                c2 = gxColour(q2->rgb & 0x7FFF); c3 = gxColour(q3->rgb & 0x7FFF);
            }
            vtx(q0, c0, u0, w0);
            vtx(q1, c1, u1, w1);
            vtx(q2, c2, u2, w2);
            vtx(q3, c3, u3, w3);
            verts += 4;
            faces++;
        }
    }
    GFX_END = 0;

    g_ndsGx.parts = (int)nc;
    g_ndsGx.faces = faces;
    g_ndsGx.skipped = skipped;

    glFlush(0); /* swap at the next vertical blank */
}

void sr_consoleFrameReady(void)
{
    ndsWorldDraw();
}
