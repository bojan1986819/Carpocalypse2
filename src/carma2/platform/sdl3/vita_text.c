#if defined(__vita__) || defined(C2_GLYPH_BATCH)
#include "vita_text.h"
#include "vita_glyph.h"
#ifdef __vita__
#include "vita_modeljobs.h"
#include "vita_hudjob.h"
#include "vita_widehud.h"
/* The texts of the wide HUD go to the display (vita_widehud.h). */
static void SceneBegin(br_actor* root, br_actor* camera, br_pixelmap* colour, br_pixelmap* depth) {
    if (C2WideHUD) C2WideHUDSceneBegin(colour);
    BrZbSceneRenderBegin(root, camera, colour, depth);
}
static void SceneEnd(void) {
    BrZbSceneRenderEnd();
    C2WideHUDSceneEnd();
}
extern void C2VitaLog(const char* format, ...);
#else
#include <stdio.h>
#define C2VitaLog(...) fprintf(stderr, __VA_ARGS__)
#define SceneBegin BrZbSceneRenderBegin
#define SceneEnd BrZbSceneRenderEnd
#endif
#include <stdlib.h>
#include <string.h>
static unsigned batch_depth, strings, scenes, barriers, batches;
static int scene_open;
static int scene_recorded; /* the open scene only exists in the list of vita_hudjob.c */
static br_actor *scene_root, *scene_camera;
static br_pixelmap *scene_colour, *scene_depth;
static struct { int x,y,bx,by,w,h; } viewport;

/* The HUD's texts change about once a second, but were laid out again glyph by glyph every frame. The pages
 * of one redraw are kept while the key (all texts, fonts and positions) stays the same. */
static struct {
    br_actor *root, *camera;
    br_pixelmap *colour, *depth;
    int x, y, bx, by, w, h, scenes, other, valid;
    unsigned bytes;
    unsigned char key[6144];
} recorded;
static int recording;
static int cache_on(void) {
    static int on = -1;
    if (on < 0) on = getenv("C2_TEST_OFF") == NULL || !(atoi(getenv("C2_TEST_OFF")) & 32);
    return on;
}

int C2VitaTextSceneIsOpen(void) { return scene_open; }

int C2VitaTextCacheReplay(const void* key, unsigned bytes) {
    br_pixelmap* pm = recorded.colour;
    int x, y, bx, by, w, h;
    if (!recorded.valid) return 0;
    if (bytes != recorded.bytes || memcmp(key, recorded.key, bytes) != 0 || !C2VitaGlyphCacheReady()
            || batch_depth || scene_open) {
        if (getenv("C2_TEST_SECT") != NULL) { /* test log: what changed */
            static unsigned misses;
            unsigned at = 0, same = bytes < recorded.bytes ? bytes : recorded.bytes;
            while (at < same && ((const unsigned char*)key)[at] == recorded.key[at]) at++;
            if (++misses % 16 == 0) {
                unsigned start = at;
                while (start > 0 && at - start < 24 && recorded.key[start - 1] >= 32 && recorded.key[start - 1] < 127) start--;
                C2VitaLog("VITA TEXT miss=%u at=%u bytes=%u/%u old='%.24s' new='%.24s' slot?=%d\n", misses, at, recorded.bytes, bytes,
                    (const char*)recorded.key + start, (const char*)key + start, start >= 24 ? *(const int*)(recorded.key + ((start - 24) & ~0u)) : -1);
            }
        }
        recorded.valid = 0;
        C2VitaGlyphCacheDrop();
        return 0;
    }
#ifdef __vita__
    if (C2VitaHUDRecording) {
        c2_text_scene s;
        s.root = recorded.root; s.camera = recorded.camera; s.colour = recorded.colour; s.depth = recorded.depth;
        s.x = recorded.x; s.y = recorded.y; s.bx = recorded.bx; s.by = recorded.by; s.w = recorded.w; s.h = recorded.h;
        if (C2VitaHUDRecordTextBegin(&s)) {
            C2VitaGlyphCacheDraw();
            return 1;
        }
    }
#endif
    x = pm->origin_x; y = pm->origin_y; bx = pm->base_x; by = pm->base_y; w = pm->width; h = pm->height;
    pm->origin_x = recorded.x; pm->origin_y = recorded.y; pm->base_x = recorded.bx; pm->base_y = recorded.by;
    pm->width = recorded.w; pm->height = recorded.h;
    SceneBegin(recorded.root, recorded.camera, recorded.colour, recorded.depth);
    C2VitaGlyphCacheDraw();
    SceneEnd();
    pm->origin_x = x; pm->origin_y = y; pm->base_x = bx; pm->base_y = by; pm->width = w; pm->height = h;
    return 1;
}
void C2VitaTextCacheRecord(const void* key, unsigned bytes) {
    recorded.valid = 0;
    if (!cache_on() || bytes > sizeof(recorded.key)) return;
    memcpy(recorded.key, key, bytes);
    recorded.bytes = bytes;
    recorded.scenes = recorded.other = 0;
    recording = 1;
    C2VitaGlyphCacheBegin();
}
void C2VitaTextCacheRecordEnd(void) {
    if (!recording) return;
    recording = 0;
    C2VitaGlyphCacheEnd();
    recorded.valid = recorded.scenes == 1 && !recorded.other;
    if (!recorded.valid) C2VitaGlyphCacheDrop();
}

#ifdef __vita__
void C2VitaTextSceneReopen(void) {
    br_pixelmap* pm = scene_colour;
    int x, y, bx, by, w, h;
    if (!scene_open || !scene_recorded) return;
    scene_recorded = 0;
    x = pm->origin_x; y = pm->origin_y; bx = pm->base_x; by = pm->base_y; w = pm->width; h = pm->height;
    pm->origin_x = viewport.x; pm->origin_y = viewport.y; pm->base_x = viewport.bx; pm->base_y = viewport.by;
    pm->width = viewport.w; pm->height = viewport.h;
    SceneBegin(scene_root, scene_camera, scene_colour, scene_depth);
    pm->origin_x = x; pm->origin_y = y; pm->base_x = bx; pm->base_y = by; pm->width = w; pm->height = h;
}
#endif
void C2VitaTextBatchFlush(void) {
    if (scene_open) {
        C2VitaGlyphBatchFlush();
        C2VitaGlyphPendingDraw();
        if (!scene_recorded) SceneEnd();
        scene_open = scene_recorded = 0;
        C2VitaGlyphSceneEnded();
        ++barriers;
    }
}
void C2VitaTextBatchBegin(void) {
    if (batch_depth++ == 0) strings = scenes = barriers = 0;
}
void C2VitaTextBatchEnd(void) {
    unsigned glyphs, draws, inputs, outputs, bytes;
    if (!batch_depth || --batch_depth) return;
    C2VitaTextBatchFlush();
    C2VitaGlyphStats(&glyphs, &draws);
    C2VitaGlyphBatchStats(&inputs, &outputs, &bytes);
    if (++batches <= 8 || batches % 120 == 0) {
        C2VitaLog("VITA TEXT batch=%u strings=%u scenes=%u barriers=%u glyphs=%u glyph_batches=%u\n",
            batches, strings, scenes, barriers, glyphs, draws);
        C2VitaLog("VITA HUD pages inputs=%u draws=%u geometry_bytes=%u\n", inputs, outputs, bytes);
    }
}
void C2VitaTextSceneRender(br_actor* root, br_actor* camera, br_pixelmap* colour, br_pixelmap* depth) {
    br_actor* child;
    if (!batch_depth) {
        BrZbSceneRender(root,camera,colour,depth);
        return;
    }
    ++strings;
    if (scene_open && (scene_root != root || scene_camera != camera
            || scene_colour != colour || scene_depth != depth
            || viewport.x != colour->origin_x || viewport.y != colour->origin_y
            || viewport.bx != colour->base_x || viewport.by != colour->base_y
            || viewport.w != colour->width || viewport.h != colour->height))
        C2VitaTextBatchFlush();
    if (!scene_open) {
        scene_root=root; scene_camera=camera; scene_colour=colour; scene_depth=depth;
        viewport.x=colour->origin_x; viewport.y=colour->origin_y;
        viewport.bx=colour->base_x; viewport.by=colour->base_y;
        viewport.w=colour->width; viewport.h=colour->height;
#ifdef __vita__
        if (C2VitaHUDRecording) {
            c2_text_scene s;
            s.root = root; s.camera = camera; s.colour = colour; s.depth = depth;
            s.x = viewport.x; s.y = viewport.y; s.bx = viewport.bx; s.by = viewport.by; s.w = viewport.w; s.h = viewport.h;
            scene_recorded = C2VitaHUDRecordTextBegin(&s);
        }
        if (!scene_recorded)
#endif
        SceneBegin(root,camera,colour,depth);
        scene_open=1;
        ++scenes;
        if (recording && !recorded.scenes++) {
            recorded.root=root; recorded.camera=camera; recorded.colour=colour; recorded.depth=depth;
            recorded.x=viewport.x; recorded.y=viewport.y; recorded.bx=viewport.bx; recorded.by=viewport.by;
            recorded.w=viewport.w; recorded.h=viewport.h;
        }
    }
    /* Full BrZbSceneRender traverses the world's children, ignoring its own
     * transform. Add each child preserves that rule and inherited root state.
     * Font materials force foreground drawing. Glyph pool slots additionally
     * retain their geometry and material snapshots until this scene ends. */
    for (child=root->children;child;child=child->next) {
        if (!C2VitaGlyphBatchAdd(root, child)) {
            C2VitaGlyphBatchFlush();
            C2VitaGlyphPendingDraw();
            recorded.other = 1; /* not only glyph pages: not cacheable */
#ifdef __vita__
            if (scene_recorded) C2VitaMJBarrierSite(C2MJ_TEXT); /* reopens it as a real one */
#endif
            BrZbSceneRenderAdd(child);
        }
    }
}

#endif
