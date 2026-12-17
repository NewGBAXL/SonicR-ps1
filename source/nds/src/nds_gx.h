/**
 * nds_gx.h — the DS's 3D side (phase N1a): VRAM shadow and texture conversion (tex_nds.c), world drawing (world_nds.c).
 */
#ifndef NDS_GX_H
#define NDS_GX_H

#include <stdint.h>

/* One TREF entry resolved for the DS: GFX_TEX_FORMAT word (0 = the page did not fit / is missing) and GFX_PAL_FORMAT word. */
typedef struct {
    uint32_t tex;
    uint16_t pal;
    uint16_t pad;
} NdsTexSlot;

/* Statistics shown on the sub screen (world_nds.c fills them, platform_nds.c prints them). */
typedef struct {
    int parts;        /* parts that passed the cull */
    int faces;        /* faces sent */
    int skipped;      /* faces dropped: vertex budget or no texture */
    int polyRam;      /* GFX_POLYGON_RAM_USAGE read at the start of a frame (the previous frame's) */
    int vtxRam;       /* GFX_VERTEX_RAM_USAGE, same */
    int pages;        /* texture pages in VRAM */
    int pals;         /* palettes in VRAM */
    int texFail;      /* pages that did not fit */
    int texKb;        /* texture VRAM used, KiB */
    int racers;       /* racers drawn */
    int racerFaces;   /* faces of theirs sent */
    int farPct;       /* the adaptive draw distance, percent of the PC's */
    int geWait[8], diag; /* ticks the geometry engine needed after each phase (diag: the statistics page 3 is showing) */
    int prof[8];      /* ticks (32.7 kHz) from the world draw's start: [1] cull+sort [2] ground [3] racers [4] track+decos [5] objects+HUD [6] flush */
    int stripSame, stripUv; /* adjacent track faces on the same texture / with continuous UVs (strip candidates) */
    int workMs, polyBudget; /* last frame's work in ms (platform_frame) and the polygon budget it set */
    int stripFaces;   /* track faces that continued a quad strip (2 vertices instead of 4) */
} NdsGxStats;
extern NdsGxStats g_ndsGx;

/* world_nds.c */
void ndsGxInit(void);        /* once, after videoSetMode(MODE_0_3D): the 3D engine and texture banks */
void ndsWorldDraw(void);     /* one race frame, from the game's camera; ends with the buffer swap */

/* tex_nds.c */
void ndsVramStore(const void *data, int x, int y, int w, int h);   /* the PS1 VRAM upload, kept in a shadow */
int ndsTexBind(const uint8_t *pack);                               /* convert the pages / palettes the course's TREF uses */
const NdsTexSlot *ndsTexSlots(unsigned *count);
const NdsTexSlot *ndsGroundSlots(void);                             /* 120 ground tiles (GTRF) */
const NdsTexSlot *ndsLodSlots(void);                                /* 16 cells of the ground LOD page */
const NdsTexSlot *ndsSkyTex(void);                                  /* the sky panorama page (tex 0 = none) */
const NdsTexSlot *ndsMiscTex(unsigned page, unsigned cell);         /* objects' pages: 0 = MISC00, 1 = MISC01 cell */
const NdsTexSlot *ndsHudTex(unsigned tpage, unsigned clut);          /* the race HUD's pages, or NULL */
const NdsTexSlot *ndsRacerTex(unsigned page);                      /* the racers' shared pages 0 / 1 */


/* the front end (menus, title): front_nds.c draws g_srFront's list; its textures come from tex_nds.c */
const NdsTexSlot *ndsFrontTex(unsigned tpage, unsigned clut, unsigned w15);  /* NULL until ndsFrontCommit converted it */
int ndsFrontCommit(void);                                           /* convert the requested pages (waits a frame or two) */
int ndsTexTaken(void);                                              /* the front end laid out texture memory: a race rebinds */
void ndsFrontDraw(void);                                            /* one menu frame (does nothing when the front end is not up) */

#endif
