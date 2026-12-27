#ifndef C2_VITA_GLYPH_H
#define C2_VITA_GLYPH_H
#include <brender/brender.h>

/* What a redraw of the texts cost (logged by RedrawHeadupTexts with C2_TEST_SLOW). */
typedef struct {
    unsigned recycled, materials, new_slots, new_pages, glyphs, draws, reused;
    unsigned long long layout_ns, join_ns, draw_ns, clean_ns, material_ns;
} c2_text_cost;
#ifdef __vita__
extern unsigned long long C2VitaNowNS(void);
#else
#define C2VitaNowNS() 0ull
#endif
extern c2_text_cost C2VitaTextCost;
/* 1 while a glyph is handed to C2VitaGlyphSubmit, which copies its material: GetPolyFontMaterial then neither
 * ends the open scene nor updates the driver's state of the shared material. */
extern int C2VitaGlyphCopies;
int C2VitaGlyphCopyOn(void);
/* One run per string/page, split only at the fixed geometry capacity. */
void C2VitaGlyphStringBegin(void);
void C2VitaGlyphSubmit(br_actor* root, const br_model* model,
    const br_material* material, float x, float y);
void C2VitaGlyphStringEnd(void);
extern const br_colour* C2VitaGlyphColours;
void C2VitaGlyphScale(float pX, float pY); /* size of the letters handed over next; 1, 1 = as made */
int C2VitaGlyphHasActors(void);
void C2VitaGlyphClean(void);
void C2VitaGlyphSceneEnded(void);
void C2VitaGlyphStats(unsigned* glyphs, unsigned* draws);
/* Ordered final-text page batching; flush before every non-glyph barrier. */
int C2VitaGlyphBatchAdd(br_actor* root, br_actor* tree);
void C2VitaGlyphBatchFlush(void);
void C2VitaGlyphPendingDraw(void);
void C2VitaGlyphBatchStats(unsigned* inputs, unsigned* outputs, unsigned* bytes);
/* A string drawn in the HUD scene just like in the last frame: its runs are used again (1), nothing to lay out.
 * 0: lay it out, then call RecordEnd. */
int C2VitaGlyphStringReplay(br_actor* root, const char* text, int x, int y, int font);
void C2VitaGlyphStringRecordEnd(void);
/* Text cache (vita_text.c): the pages one redraw emits, kept and drawn again while the text is the same. */
void C2VitaGlyphCacheBegin(void);
void C2VitaGlyphCacheEnd(void);
int C2VitaGlyphCacheReady(void); /* the pages of the last frame's redraw are still there */
void C2VitaGlyphCacheDraw(void); /* inside a scene opened as the recorded one */
void C2VitaGlyphCacheDrop(void);
#endif
