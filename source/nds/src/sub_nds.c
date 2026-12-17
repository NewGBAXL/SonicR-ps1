/*
 * sub_nds.c — the bottom screen: graphics (the default) or the statistics console (a touch).
 *
 * Graphics: a 256 x 192 8-bit bitmap on sub BG3 (banks H + I, the console's bank and the 16 KiB after it). The race's
 * minimap is the game's 96 x 80 texel map at 2x (192 x 160, centred), its player dots 16 x 16 at 1x (a PC pixel is one
 * pixel here, as the map is 2x of the console's), the viewport player's ringed in white; the position ladder is the
 * console's own layout at 1x (the same pixels as on the PlayStation). The texels come from the PlayStation VRAM
 * shadow (tex_nds.c ndsTexel); the 15-bit colours are given palette indices on first use (index 0 = transparent).
 * game/hud.c tags the quads (SrHudQuad.group); the main screen's HUD skips the tagged ones.
 *
 * Console: consoleInit again on bank H (the bitmap overwrote it); the statistics are rewritten by platform_nds.c.
 */
#include <nds.h>
#include <stdint.h>
#include <string.h>
#include "nds_gx.h"
#include "game/hud.h"

#define FB_W 256
#define FB_H 192
#define MAP_W 96
#define MAP_H 80
#define MAP_X ((FB_W - MAP_W * 2) / 2)
#define MAP_Y ((FB_H - MAP_H * 2) / 2)

static uint8_t s_fb[FB_W * FB_H] __attribute__((aligned(4)));
static uint16_t s_pal[256];
static uint8_t s_idx[32768];
static unsigned s_nPal;
static int s_palDirty;
static int s_graphics;
static int s_drawn;   /* a race frame drew the picture */
static int s_blank;   /* the picture on the screen is the blank one */
static unsigned s_rev = 0xFFFFFFFFu;

static uint8_t s_map[MAP_H][MAP_W];
static int s_mapOk;
static uint16_t s_mapClut;
static uint8_t s_mapU, s_mapV;

#define NSPR 32
static struct { uint16_t tpage, clut; uint8_t u, v, w, h; uint8_t pix[24 * 24]; } s_spr[NSPR];
static unsigned s_nSpr;

static PrintConsole s_cons;

static int palIndex(uint32_t t)
{
    if (!(t & 0x80000000u)) return 0;
    const unsigned c = t & 0x7FFFu;
    if (s_idx[c]) return s_idx[c];
    if (s_nPal >= 255) return 1; /* more than 255 colours: the first one (the HUD's art is far below that) */
    s_nPal++;
    s_idx[c] = (uint8_t)s_nPal;
    s_pal[s_nPal] = (uint16_t)(c | 0x8000u);
    s_palDirty = 1;
    return (int)s_nPal;
}

static void loadPalette(void)
{
    memcpy(BG_PALETTE_SUB, s_pal, sizeof s_pal);
    s_palDirty = 0;
}

/* a new set of uploads: start the palette and every cached picture again */
static void resetCaches(void)
{
    memset(s_idx, 0, sizeof s_idx);
    memset(s_pal, 0, sizeof s_pal);
    s_nPal = 0;
    s_nSpr = 0;
    s_mapOk = 0;
    palIndex(0x80007FFFu); /* index 1: white, for the ring */
    s_palDirty = 1;
    s_rev = g_ndsVramRev;
}

static void readRect(unsigned tpage, unsigned clut, int u, int v, int w, int h, uint8_t *out, int stride)
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) out[y * stride + x] = (uint8_t)palIndex(ndsTexel(tpage, clut, u + x, v + y));
}

static const uint8_t *sprite(const struct SrHudQuad *q)
{
    if (q->w > 24 || q->h > 24) return 0;
    for (unsigned i = 0; i < s_nSpr; i++)
        if (s_spr[i].tpage == q->tpage && s_spr[i].clut == q->clut && s_spr[i].u == q->u && s_spr[i].v == q->v &&
            s_spr[i].w == q->w && s_spr[i].h == q->h)
            return s_spr[i].pix;
    if (s_nSpr == NSPR) s_nSpr = 0; /* never seen to happen: five racers' dots, faces and labels */
    s_spr[s_nSpr].tpage = q->tpage, s_spr[s_nSpr].clut = q->clut, s_spr[s_nSpr].u = q->u, s_spr[s_nSpr].v = q->v;
    s_spr[s_nSpr].w = (uint8_t)q->w, s_spr[s_nSpr].h = (uint8_t)q->h;
    readRect(q->tpage, q->clut, q->u, q->v, q->w, q->h, s_spr[s_nSpr].pix, 24);
    return s_spr[s_nSpr++].pix;
}

static void blit(const uint8_t *pix, int stride, int w, int h, int dx, int dy)
{
    for (int y = 0; y < h; y++) {
        const int yy = dy + y;
        if (yy < 0 || yy >= FB_H) continue;
        for (int x = 0; x < w; x++) {
            const int xx = dx + x;
            const uint8_t p = pix[y * stride + x];
            if (p && xx >= 0 && xx < FB_W) s_fb[yy * FB_W + xx] = p;
        }
    }
}

static void ring(int cx, int cy, int half)
{
    for (int i = -half; i < half; i++) {
        const int px[4][2] = {{cx + i, cy - half}, {cx + i, cy + half - 1}, {cx - half, cy + i}, {cx + half - 1, cy + i}};
        for (int k = 0; k < 4; k++)
            if (px[k][0] >= 0 && px[k][0] < FB_W && px[k][1] >= 0 && px[k][1] < FB_H) s_fb[px[k][1] * FB_W + px[k][0]] = 1;
    }
}

static void upload(void)
{
    if (s_palDirty) loadPalette();
    const uint32_t *src = (const uint32_t *)s_fb;
    volatile uint32_t *dst = (volatile uint32_t *)BG_GFX_SUB;
    for (int i = 0; i < FB_W * FB_H / 4; i++) dst[i] = src[i];
}

void ndsSubHud(const struct SrHudQuad *q, int n)
{
    if (!s_graphics) return;
    if (s_rev != g_ndsVramRev) resetCaches();
    memset(s_fb, 0, sizeof s_fb);
    int mapX0 = 0, mapY0 = 0, haveMap = 0;
    for (int i = 0; i < n; i++) { /* the map first */
        if (q[i].group != 1) continue;
        if (q[i].w != MAP_W || q[i].h != MAP_H) continue;
        if (!s_mapOk || s_mapClut != q[i].clut || s_mapU != q[i].u || s_mapV != q[i].v) {
            readRect(q[i].tpage, q[i].clut, q[i].u, q[i].v, MAP_W, MAP_H, &s_map[0][0], MAP_W);
            s_mapOk = 1, s_mapClut = q[i].clut, s_mapU = q[i].u, s_mapV = q[i].v;
        }
        mapX0 = q[i].x0, mapY0 = q[i].y0, haveMap = 1;
        for (int y = 0; y < MAP_H; y++)
            for (int x = 0; x < MAP_W; x++) {
                uint8_t *d = &s_fb[(MAP_Y + y * 2) * FB_W + MAP_X + x * 2];
                d[0] = d[1] = d[FB_W] = d[FB_W + 1] = s_map[y][x];
            }
    }
    if (haveMap)
        for (int i = 0; i < n; i++) { /* the dots: centred where the game put them (a PC pixel = a pixel here) */
            if (q[i].group != 2) continue;
            const uint8_t *s = sprite(&q[i]);
            if (!s) continue;
            const int cx = MAP_X + (q[i].x0 + q[i].x1) - 2 * mapX0, cy = MAP_Y + (q[i].y0 + q[i].y1) - 2 * mapY0;
            blit(s, 24, q[i].w, q[i].h, cx - q[i].w / 2, cy - q[i].h / 2);
            if (q[i].x1 - q[i].x0 >= 9) ring(cx, cy, q[i].w / 2 + 1); /* the viewport player's dot is the bigger one */
        }
    for (int i = 0; i < n; i++) { /* the ladder: the console's pixels */
        if (q[i].group != 3) continue;
        const uint8_t *s = sprite(&q[i]);
        if (s) blit(s, 24, q[i].w, q[i].h, q[i].x0, q[i].y0);
    }
    upload();
    s_drawn = 1;
    s_blank = 0;
}

void ndsSubEndFrame(void)
{
    if (s_graphics && !s_drawn && !s_blank) {
        memset(s_fb, 0, sizeof s_fb);
        upload();
        s_blank = 1;
    }
    s_drawn = 0;
}

int ndsSubIsGraphics(void) { return s_graphics; }

void ndsSubToGraphics(void)
{
    if (s_graphics) return;
    videoSetModeSub(MODE_5_2D);
    vramSetBankH(VRAM_H_SUB_BG);
    vramSetBankI(VRAM_I_SUB_BG_0x06208000);
    videoBgEnableSub(3);
    REG_BG3CNT_SUB = BG_BMP8_256x256 | BG_BMP_BASE(0) | BG_PRIORITY(0);
    REG_BG3PA_SUB = 1 << 8, REG_BG3PB_SUB = 0, REG_BG3PC_SUB = 0, REG_BG3PD_SUB = 1 << 8;
    REG_BG3X_SUB = 0, REG_BG3Y_SUB = 0;
    s_graphics = 1;
    resetCaches();
    memset(s_fb, 0, sizeof s_fb);
    upload();
    s_blank = 1;
}

void ndsSubToConsole(void)
{
    if (!s_graphics) return;
    s_graphics = 0;
    videoSetModeSub(MODE_0_2D);
    vramSetBankH(VRAM_H_SUB_BG);
    consoleInit(&s_cons, 0, BgType_Text4bpp, BgSize_T_256x256, 15, 0, false, true);
}
