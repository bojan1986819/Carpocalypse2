#ifdef __vita__
#include "vita_widehud.h"
#include "vita_hud.h"
#include "vita_hudjob.h"
#include "vita_glyph.h"
#include "globvars.h"
#include "globvrbm.h"
#include "globvrpb.h"
#include "font.h"
#include "graphics1.h"
#include "carpocalypse2_types.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void C2VitaLog(const char* format, ...);
extern void C2GLPresentEarly(br_pixelmap* pBack);
extern int gGLHUDNative;
extern int gMap_view, gAction_replay_mode;
extern br_actor *gStatbarHUD1_actor, *gStatbarHUD3_actor, *gStatbarHUD5_actor, *gStatbarRightHUD_actor;
extern br_actor *gTimerLeftHUD_actor, *gTimerRightHUD_actor, *gArmour_actor, *gPower_actor, *gOffense_actor;
extern br_actor *gHeadup_actor, *gCar_icons_model_actor, *gLit_op_stat_actor;

/* The HUD camera shows 640x480 units; on the whole display a unit is 1.5 x 1.1333 pixels. */
#define UX(px) ((br_scalar)((px) / 1.5f))
#define UY(px) ((br_scalar)((px) * (480.f / 544.f)))

int C2WideHUD;

#define HUD_CFG "ux0:/data/c2port/HUD.CFG"
static int wanted = -1;
int C2PortGetWideHud(void) {
    if (wanted < 0) {
        const char* test = getenv("C2_TEST_HUD");
        FILE* f = test == NULL ? fopen(HUD_CFG, "rb") : NULL;
        wanted = test != NULL ? atoi(test) != 0 : f == NULL || fgetc(f) != '0';
        if (f != NULL) fclose(f);
        C2VitaLog("VITA HUD layout: %s\n", wanted ? "wide" : "original");
    }
    return wanted;
}
void C2PortSetWideHud(int pOn) {
    FILE* f;
    pOn = pOn != 0;
    if (pOn == C2PortGetWideHud()) return;
    wanted = pOn;
    f = fopen(HUD_CFG, "wb");
    if (f != NULL) {
        fputc('0' + pOn, f);
        fclose(f);
    }
}
int C2WideHUDNow(void) {
    return C2PortGetWideHud() && gMap_view != 2 && !gAction_replay_mode && gNet_mode == eNet_mode_none
        && !(gProgram_state.cockpit_on && gProgram_state.cockpit_image_index >= 0);
}

void C2WideHUDSceneBegin(br_pixelmap* pColour) {
    C2GLPresentEarly(pColour);
    gGLHUDNative = 1;
}
void C2WideHUDSceneEnd(void) { gGLHUDNative = 0; }

/* ---- Layout: display pixels = original units * s + o ---- */
typedef struct { float sx, sy, ox, oy; } place;
#define PANEL 1.40625f            /* top panels: 45 pixels for the 32 units of the clock's digits */
#define TOP 10.f                  /* first used row of the original top panels */
#define CLOCK_MID 334.f           /* middle of the clock */
#define POWER 1.25f
#define BOTTOM_ROWS 1.2f          /* opponent panel: its two lines are 16 units apart */
#define BOTTOM_Y(y) (544.f - (475.f - (y)) * BOTTOM_ROWS)
#define BOTTOM_X(x) (((x) - 6.f) * 1.5f)
#define ICON_X(x) (8.f + ((x) - 8.f) * 1.25f)
#define ICON_Y(y) (138.f + ((y) - 139.f) * 1.25f)

static place Linear(float s, float unit_x, float px, float unit_y, float py) {
    place p;
    p.sx = p.sy = s;
    p.ox = px - unit_x * s;
    p.oy = py - unit_y * s;
    return p;
}
static place Stretch(place p, float x0, float px0, float x1, float px1) {
    p.sx = (px1 - px0) / (x1 - x0);
    p.ox = px0 - x0 * p.sx;
    return p;
}
static place PlaceOf(const br_actor* a) {
    const float moved = a->t.type == BR_TRANSFORM_MATRIX34 ? a->t.t.mat.m[3][0] : 0.f;
    const place mid = Linear(PANEL, CLOCK_MID, 480.f, TOP, 0.f);
    const float clock_left = 480.f + (270.f - CLOCK_MID) * PANEL, clock_right = 480.f + (398.f - CLOCK_MID) * PANEL;
    if (a == gStatbarHUD1_actor) return moved != 0.f ? mid : Linear(PANEL, 6.f, 0.f, TOP, 0.f);
    if (a == gStatbarHUD5_actor) return moved != 0.f ? mid : Linear(PANEL, 640.f, 960.f, TOP, 0.f);
    if (a == gStatbarHUD3_actor) return Stretch(mid, 128.f, (128.f - 6.f) * PANEL, 270.f, clock_left);
    if (a == gStatbarRightHUD_actor) return Stretch(mid, 398.f, clock_right, 576.f, 960.f - 64.f * PANEL);
    if (a == gTimerLeftHUD_actor || a == gTimerRightHUD_actor) return mid;
    if (a == gArmour_actor) return Linear(POWER, 149.f, 200.f, 49.f, 56.f);
    if (a == gPower_actor) return Linear(POWER, 298.f, 400.f, 49.f, 56.f);
    if (a == gOffense_actor) return Linear(POWER, 448.f, 600.f, 49.f, 56.f);
    if (a == gHeadup_actor) {
        place p = Linear(1.5f, 6.f, 0.f, 475.f, 544.f);
        p.sy = BOTTOM_ROWS;
        p.oy = 544.f - 475.f * BOTTOM_ROWS;
        return p;
    }
    if (a == gCar_icons_model_actor) return Linear(1.5f, 6.f, 0.f, 438.f, BOTTOM_Y(438.f));
    if (a == gLit_op_stat_actor) return Linear(1.5f, 6.f, 0.f, 454.f, BOTTOM_Y(454.f));
    return Linear(1.25f, 8.f, 8.f, 139.f, 138.f); /* power-up icons */
}

/* The HUD job of the drawing core uses these until the next frame's HUD starts, like the originals. */
static br_actor* map_actor;
br_actor* C2WideHUDActor(br_actor* pActor, int pIndex) {
    static br_actor copies[128];
    br_actor* a;
    br_matrix34 m;
    place p;
    if (pIndex < 0 || pIndex >= (int)(sizeof(copies) / sizeof(copies[0])) || pActor == NULL
            || pActor == map_actor) return pActor;
    a = &copies[pIndex];
    p = PlaceOf(pActor);
    *a = *pActor;
    a->next = NULL;
    a->prev = NULL;
    a->children = NULL;
    a->parent = NULL;
    BrTransformToMatrix34(&m, &pActor->t);
    a->t.type = BR_TRANSFORM_MATRIX34;
    {
        /* y points up in the scene, down in the layout */
        const float sx = UX(p.sx), sy = UY(p.sy);
        int i;
        for (i = 0; i < 4; i++) {
            m.m[i][0] *= sx;
            m.m[i][1] *= sy;
        }
        m.m[3][0] += UX(p.ox);
        m.m[3][1] -= UY(p.oy);
    }
    a->t.t.mat = m;
    return a;
}

/* ---- Letters ---- */
#define PAD 2                     /* room for the dark edge */
#define FONT_PAGE 256
#define FONTS 4
typedef struct {
    int cell;                     /* pixels, with the padding */
    int per_row, count, complete;
    float scale;
    br_pixelmap* page[8];
    short slot[256];              /* + 1 */
} wide_font;
static wide_font fonts[FONTS];
extern tPolyFontBorderColours gPoly_font_border_colours[27];
extern tPolyFont gPoly_fonts[27];

static int IsTiny(int pFont) {
    return pFont >= kPolyfont_ingame_tiny_yellow && pFont <= kPolyfont_ingame_tiny_green;
}
static float FontScale(int pFont) {
    if (pFont == kPolyfont_ingame_big_timer) return PANEL;
    if (pFont >= kPolyfont_ingame_italic_yellow && pFont <= kPolyfont_ingame_italic_red) return 1.25f;
    if (IsTiny(pFont)) return 2.f;
    return 1.5f;
}
static int thin; /* the tiny letters have lines of a single pixel that must not fade */
static float Spline(float t) { /* cubic B-spline: smooth, no overshoot; for thin letters Mitchell's filter */
    t = fabsf(t);
    if (thin) {
        if (t < 1.f) return (7.f * t * t * t - 12.f * t * t + 16.f / 3.f) / 6.f;
        if (t < 2.f) return (-7.f / 3.f * t * t * t + 12.f * t * t - 20.f * t + 32.f / 3.f) / 6.f;
        return 0.f;
    }
    if (t < 1.f) return 2.f / 3.f - t * t + t * t * t * .5f;
    if (t < 2.f) return (2.f - t) * (2.f - t) * (2.f - t) / 6.f;
    return 0.f;
}
/* Letters are made once for all the colours of a font (the colour comes from the vertices). */
static wide_font* FontOf(int pFont) {
    if (pFont < kPolyfont_ingame_tiny_yellow || pFont >= kPolyfont_netpos) return NULL;
    return &fonts[pFont <= kPolyfont_ingame_tiny_green ? 0 : pFont == kPolyfont_ingame_big_timer ? 1
        : pFont <= kPolyfont_ingame_medium_green ? 2 : 3];
}
enum { SUB = 4, MAX_CELL = 49, MAX_SIZE = 32 };
typedef struct {
    int n;
    int first[MAX_CELL * SUB];
    float w[MAX_CELL * SUB][4];
} axis;
static void SetAxis(axis* pAxis, int pN, float pStart, float pStep) {
    int i, k;
    pAxis->n = pN;
    for (i = 0; i < pN; i++) {
        const float at = pStart + i * pStep - .5f;
        pAxis->first[i] = (int)floorf(at) - 1;
        for (k = 0; k < 4; k++) pAxis->w[i][k] = Spline(at - (pAxis->first[i] + k));
    }
}
/* pOut[n][n] of pIn[pSize][pSize], sampled where pAxis says, both ways. */
static __attribute__((optimize("O3", "fast-math"))) void Resample(const float* restrict pIn, int pSize,
        float* restrict pOut, const axis* pAxis, float* restrict pTemp) {
    const int n = pAxis->n;
    int i, k, x;
    memset(pTemp, 0, sizeof(float) * n * pSize);
    for (i = 0; i < pSize; i++) {
        for (x = 0; x < n; x++) {
            for (k = 0; k < 4; k++) {
                const int at = pAxis->first[x] + k;
                if (at >= 0 && at < pSize) pTemp[i * n + x] += pIn[i * pSize + at] * pAxis->w[x][k];
            }
        }
    }
    memset(pOut, 0, sizeof(float) * n * n);
    for (i = 0; i < n; i++) {
        float* restrict out = pOut + i * n;
        for (k = 0; k < 4; k++) {
            const int at = pAxis->first[i] + k;
            const float w = pAxis->w[i][k];
            if (at >= 0 && at < pSize) {
                const float* restrict in = pTemp + at * n;
                for (x = 0; x < n; x++) out[x] += in[x] * w;
            }
        }
    }
}
/* How much of a pixel the outline covers: a smooth enlargement of the coverage, cut off sharply at one half. */
static __attribute__((optimize("O3", "fast-math"))) void Cover(const float* restrict pFine, float* restrict pOut, int pM) {
    const int n = pM * SUB;
    int x, y, i;
    memset(pOut, 0, sizeof(float) * pM * pM);
    for (y = 0; y < n; y++) {
        float line[MAX_CELL * SUB];
        const float* restrict in = pFine + y * n;
        float* restrict out = pOut + y / SUB * pM;
        for (x = 0; x < n; x++) {
            float v = in[x] * 4.4f - 1.58f;
            v = v < 0.f ? 0.f : v;
            line[x] = v > 1.f ? 1.f : v;
        }
        for (x = 0; x < pM; x++) for (i = 0; i < SUB; i++) out[x] += line[x * SUB + i] * (1.f / (SUB * SUB));
    }
}
static int Nibble(float v) {
    int n = (int)(v * 15.f + .5f);
    return n < 0 ? 0 : n > 15 ? 15 : n;
}

void C2WideFontGlyph(int pFont, int pChar, const br_pixelmap* pImage, int pSize) {
    static struct {
        axis fine_axis, axis;
        float in[MAX_SIZE * MAX_SIZE], fine[MAX_CELL * SUB * MAX_CELL * SUB], temp[MAX_SIZE * MAX_CELL * SUB];
        float cover[MAX_CELL * MAX_CELL], channel[4][MAX_CELL * MAX_CELL];
    } * work;
    wide_font* f = FontOf(pFont);
    br_pixelmap* page;
    int x, y, c, n, m, px, py;
    if (f == NULL || f->complete || pChar < 0 || pChar > 255 || f->slot[pChar] > 0
            || pImage->type != BR_PMT_RGBA_4444 || pSize > MAX_SIZE) return;
    if (work == NULL && (work = malloc(sizeof(*work))) == NULL) return;
    if (f->count == 0) {
        float step;
        f->scale = FontScale(pFont);
        f->cell = (int)(pSize * f->scale + .5f) + 2 * PAD;
        if (f->cell > MAX_CELL) return;
        f->per_row = FONT_PAGE / f->cell;
        step = 1.f / f->scale;
        thin = IsTiny(pFont);
        SetAxis(&work->fine_axis, f->cell * SUB, (-PAD + .5f / SUB) * step, step / SUB);
        SetAxis(&work->axis, f->cell, (-PAD + .5f) * step, step);
    }
    m = f->cell;
    n = f->count / (f->per_row * f->per_row);
    if (n >= (int)(sizeof(f->page) / sizeof(f->page[0]))) return;
    if (f->page[n] == NULL) {
        f->page[n] = BrPixelmapAllocate(BR_PMT_RGBA_4444, FONT_PAGE, FONT_PAGE, NULL, 0);
        if (f->page[n] == NULL) return;
        BrPixelmapFill(f->page[n], 0);
    }
    page = f->page[n];
    n = f->count % (f->per_row * f->per_row);
    px = n % f->per_row * m;
    py = n / f->per_row * m;

#define TEXEL(x, y) (*(const tU16*)((const char*)pImage->pixels + (y) * pImage->row_bytes + (x) * 2))
    for (y = 0; y < pSize; y++) for (x = 0; x < pSize; x++) work->in[y * pSize + x] = (TEXEL(x, y) >> 12) / 15.f;
    Resample(work->in, pSize, work->fine, &work->fine_axis, work->temp);
    Cover(work->fine, work->cover, m);
    Resample(work->in, pSize, work->channel[3], &work->axis, work->temp);
    /* the shading, weighted with the coverage: that of the letter also just outside it */
    for (c = 0; c < 3; c++) {
        for (y = 0; y < pSize; y++) for (x = 0; x < pSize; x++)
            work->in[y * pSize + x] = (TEXEL(x, y) >> 12) / 15.f * ((TEXEL(x, y) >> (8 - 4 * c) & 15) / 15.f);
        Resample(work->in, pSize, work->channel[c], &work->axis, work->temp);
    }
#undef TEXEL
    for (y = 0; y < m; y++) {
        for (x = 0; x < m; x++) {
            const float cover = work->cover[y * m + x], weight = work->channel[3][y * m + x];
            float edge = 0.f, alpha, rgb[3];
            int i, j;
            for (j = -1; j <= 1; j++) for (i = -1; i <= 1; i++) {
                if (x + i >= 0 && x + i < m && y + j >= 0 && y + j < m && work->channel[3][(y + j) * m + x + i] > edge)
                    edge = work->channel[3][(y + j) * m + x + i];
            }
            edge = edge * 1.3f > 1.f ? .6f : edge * 1.3f * .6f;
            alpha = cover + (1.f - cover) * edge;
            for (c = 0; c < 3; c++) {
                rgb[c] = weight > .02f ? work->channel[c][y * m + x] / weight : 1.f;
                rgb[c] = alpha > 0.f ? rgb[c] * cover / alpha : 0.f;
            }
            ((tU16*)((char*)page->pixels + (py + y) * page->row_bytes))[px + x] =
                (tU16)(Nibble(alpha) << 12 | Nibble(rgb[0]) << 8 | Nibble(rgb[1]) << 4 | Nibble(rgb[2]));
        }
    }
    f->slot[pChar] = (short)(++f->count);
    if (n + 1 == f->per_row * f->per_row) BrMapAdd(page); /* full: to the GPU, once */
}
void C2WideFontDone(int pFont) {
    wide_font* f = FontOf(pFont);
    if (f == NULL || f->complete || f->count == 0) return;
    f->complete = 1;
    if (f->count % (f->per_row * f->per_row) != 0) BrMapAdd(f->page[f->count / (f->per_row * f->per_row)]);
}
/* The colours of a letter's corners: top left, top right, bottom left, bottom right. */
static const br_colour* CornerColours(int pFont) {
    static br_colour colours[4];
    const tRGBColour* corner[4];
    int i;
    corner[0] = &gPoly_font_border_colours[pFont].tl;
    corner[1] = &gPoly_font_border_colours[pFont].tr;
    corner[2] = &gPoly_font_border_colours[pFont].bl;
    corner[3] = &gPoly_font_border_colours[pFont].br;
    for (i = 0; i < 4; i++) {
        int red = corner[i]->r, green = corner[i]->g, blue = corner[i]->b;
        if (blue > 178 && red < 204 && green < 204) { /* pure blue is hard to read on the dark blue panels */
            red = 40 + red * 4 / 5;
            green = 70 + green * 2 / 3;
        }
        colours[i] = BR_COLOUR_RGB(red, green, blue);
    }
    return colours;
}

static void TextOrigin(int pX, int pY, int pFont, float pScale, float* pPx, float* pPy) {
    if (pFont == kPolyfont_ingame_big_timer && pY < 48) {
        *pPx = 480.f + (pX - CLOCK_MID) * PANEL;
        *pPy = (pY - TOP) * PANEL;
    } else if (pY < 48) { /* two lines on the top bar, next to the dial and next to the clock */
        *pPx = pX < 320 ? 178.f + (pX - 130) * pScale : 588.f + (pX - 416) * pScale;
        *pPy = pY < 24 ? 5.f : 28.f;
    } else if (pY >= 430) { /* the opponent */
        *pPx = BOTTOM_X(pX);
        *pPy = BOTTOM_Y(pY);
    } else if (pX < 100 && pY == 96) { /* the frame rate, below the dial */
        *pPx = 6.f;
        *pPy = 119.f;
    } else if (pX < 100 && pY > 100) { /* next to a power-up icon */
        *pPx = ICON_X(pX);
        *pPy = ICON_Y(pY);
    } else {
        *pPx = 480.f + (pX - 320) * pScale;
        *pPy = pY * (544.f / 480.f);
        if (pY >= 380) *pPy -= 48.f; /* above the map */
    }
}

void C2WideText(br_actor* pRoot, const char* pText, int pX, int pY, int pFont, const br_token_value* pPrims) {
    static br_material material;
    static int made;
    const tPolyFont* font = &gPoly_fonts[pFont];
    const wide_font* f = FontOf(pFont);
    const float scale = FontScale(pFont);
    const br_colour* corners;
    float left, pen, top;
    if (f != NULL && !f->complete) f = NULL;
    TextOrigin(pX, pY, pFont, scale, &left, &top);
    if (!made) {
        br_material* defaults = BrMaterialAllocate("Wide HUD letter"); /* opaque, ... */
        made = 1;
        material = *defaults;
        BrMaterialFree(defaults);
        material.identifier = NULL;
        material.stored = NULL;
    }
    corners = CornerColours(pFont);
    left = floorf(left + .5f);
    top = floorf(top + .5f);
    pen = 0.f;
    for (; *pText != '\0'; pText++) {
        tU8 c = (tU8)*pText;
        if (c == '\r') {
            pen = 0.f;
            top += floorf(font->fontCharacterHeight * scale + .5f);
            continue;
        }
        if (c >= 'a' && c <= 'z') c = (tU8)(c - 'a' + 'A');
        if (!font->glyphs[c].used) {
            pen += font->widthOfBlank * scale;
            continue;
        }
        if (f != NULL && f->slot[c] > 0) {
            const int slot = f->slot[c] - 1, page = slot / (f->per_row * f->per_row), n = slot % (f->per_row * f->per_row);
            const float cell = f->cell / (float)FONT_PAGE;
            material.flags = BR_MATF_FORCE_FRONT | BR_MATF_ALWAYS_VISIBLE | BR_MATF_SMOOTH | BR_MATF_PRELIT;
            material.colour_map = f->page[page];
            material.extra_prim = (br_token_value*)pPrims;
            BrMatrix23Scale(&material.map_transform, cell, cell);
            material.map_transform.m[2][0] = n % f->per_row * cell;
            material.map_transform.m[2][1] = n / f->per_row * cell;
            C2VitaGlyphColours = corners;
            C2VitaGlyphScale(UX(f->cell) / font->fontSize, UY(f->cell) / font->fontSize);
            C2VitaGlyphSubmit(pRoot, font->glyphs[c].model, &material,
                UX(floorf(left + pen + .5f) - PAD), UY(top - PAD));
            C2VitaGlyphColours = NULL;
        } else {
            C2VitaGlyphCopies = C2VitaGlyphCopyOn();
            C2VitaGlyphScale(UX(scale), UY(scale));
            C2VitaGlyphSubmit(pRoot, font->glyphs[c].model, GetPolyFontMaterial(pFont, c),
                UX(floorf(left + pen + .5f)), UY(top));
            C2VitaGlyphCopies = 0;
        }
        C2VitaGlyphScale(1.f, 1.f);
        pen += (font->glyphs[c].glyph_width + font->interCharacterSpacing) * scale;
    }
}

/* ---- Head-up map ---- */
#define MAP_TEXTURE 128
#define MAP_SCALE 1.5f
static struct {
    br_pixelmap *image, markers;
} map;

br_pixelmap* C2WideMapImage(void) {
    if (map.image == NULL) {
        br_model* model;
        br_material* material;
        const float w = C2_WIDEMAP_SIZE + C2_WIDEMAP_BAR, h = C2_WIDEMAP_SIZE;
        int i;
        map.image = BrPixelmapAllocate(BR_PMT_RGB_565, MAP_TEXTURE, MAP_TEXTURE, NULL, 0);
        map.image->identifier = "Wide HUD map";
        map.image->origin_x = map.image->origin_y = 0;
        BrPixelmapFill(map.image, 0x0841);
        BrMapAdd(map.image);
        material = BrMaterialAllocate("Wide HUD map");
        material->flags = BR_MATF_ALWAYS_VISIBLE | BR_MATF_FORCE_FRONT | BR_MATF_MAP_INTERPOLATION | BR_MATF_PRELIT | BR_MATF_SMOOTH;
        material->colour_map = map.image;
        BrMaterialAdd(material);
        model = BrModelAllocate("Wide HUD map", 4, 2);
        for (i = 0; i < 4; i++) {
            const int right = i == 2 || i == 3, low = i == 1 || i == 2;
            BrVector3Set(&model->vertices[i].p, UX(960.f - (right ? 0.f : w * MAP_SCALE)),
                -UY(544.f - (low ? 0.f : h * MAP_SCALE)), -1.5f);
            BrVector2Set(&model->vertices[i].map, right ? w / MAP_TEXTURE : 0.f, low ? h / MAP_TEXTURE : 0.f);
            model->vertices[i].red = model->vertices[i].grn = model->vertices[i].blu = 255;
        }
        model->faces[0].vertices[0] = 0;
        model->faces[0].vertices[1] = 1;
        model->faces[0].vertices[2] = 2;
        model->faces[1].vertices[0] = 2;
        model->faces[1].vertices[1] = 3;
        model->faces[1].vertices[2] = 0;
        BrModelAdd(model);
        map_actor = BrActorAllocate(BR_ACTOR_MODEL, NULL);
        map_actor->identifier = "Wide HUD map";
        map_actor->model = model;
        map_actor->material = material;
        map_actor->render_style = BR_RSTYLE_FACES;
        map_actor->t.type = BR_TRANSFORM_IDENTITY;
    }
    return map.image;
}
/* The part of it that the markers are drawn into (and clipped to). */
br_pixelmap* C2WideMapMarkers(int pX, int pY, int pW, int pH) {
    br_pixelmap* image = C2WideMapImage();
    map.markers = *image;
    map.markers.pixels = (char*)image->pixels + pY * image->row_bytes + pX * 2;
    map.markers.width = (br_uint_16)pW;
    map.markers.height = (br_uint_16)pH;
    map.markers.base_x = map.markers.base_y = 0;
    map.markers.origin_x = map.markers.origin_y = 0;
    map.markers.stored = NULL;
    return &map.markers;
}
void C2WideMapDraw(void) {
    if (!C2VitaHUDRecordUpload(map.image)) C2VitaHUDMapUpload(map.image);
    RenderThisHeadup(map_actor);
}
#endif
