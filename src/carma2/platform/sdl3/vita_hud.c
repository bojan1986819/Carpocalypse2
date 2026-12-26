/* The damage HUD is repainted before every draw, often with identical bytes.
 * Compare the full small image so blinking/damage changes still reach the GPU.
 * A bounded snapshot avoids allocation failures and hash collisions. */
#include "vita_hud.h"
#include <string.h>
#include <stdlib.h>
static unsigned char previous[64 * 1024];
static size_t previous_size;
static int valid;
void C2VitaHUDReset(void) {valid = 0;}
int C2VitaDamageHUDChanged(const void* pixels, size_t bytes) {
    if (!pixels || !bytes || bytes > sizeof(previous)) {
        valid = 0;
        return 1;
    }
    if (valid && bytes == previous_size && !memcmp(previous, pixels, bytes)) return 0;
    memcpy(previous, pixels, bytes);
    previous_size = bytes;
    valid = 1;
    return 1;
}

/* Read once; all optimisations in this change share this baseline switch. */
int C2VitaHUDOld(void) {
    static int old = -1;
    if (old < 0) {
        const char* value = getenv("C2_TEST_HUDOLD");
        old = value != NULL && atoi(value) != 0;
    }
    return old;
}

/* C2_TEST_OFF bit 256: as any other texture. */
void C2VitaHUDMapUpload(br_pixelmap* map) {
    extern int C2VitaHUDMapUpdate;
    static int on = -1;
    if (on < 0) on = getenv("C2_TEST_OFF") == NULL || !(atoi(getenv("C2_TEST_OFF")) & 256);
    C2VitaHUDMapUpdate = on;
    BrMapUpdate(map, BR_MAPU_ALL);
    C2VitaHUDMapUpdate = 0;
}

static struct {
    const br_pixelmap* map;
    void* stored;
    size_t bytes;
    unsigned h1, h2;
} known[24];
#define KNOWN (sizeof(known) / sizeof(known[0]))
static struct {
    const br_pixelmap* map; /* the image looked at ahead */
    unsigned h1, h2;
    int converted;
    br_boolean has_alpha, partial_alpha;
    br_uint_16 pixels[128 * 128];
} ahead;
static int map_updated; /* the dial is updated in every other frame: not looked at after such a one */

static int Hashable(const br_pixelmap* map) {
    size_t bytes = (size_t)map->row_bytes * map->height;
    return !C2VitaHUDOld() && (map->type == BR_PMT_RGBA_4444 || map->type == BR_PMT_RGB_565)
            && map->pixels != NULL && map->row_bytes > 0 && (bytes & 3) == 0 && ((size_t)map->pixels & 3) == 0
            && bytes > 0 && bytes <= 64 * 1024;
}
static void HashMap(const br_pixelmap* map, unsigned* pH1, unsigned* pH2) {
    const unsigned* p = (const unsigned*)map->pixels;
    unsigned h1 = 2166136261u ^ map->width, h2 = 0x9e3779b9u ^ map->flags;
    size_t n;
    for (n = (size_t)map->row_bytes * map->height / 4; n != 0; n--, p++) {
        h1 = (h1 ^ *p) * 16777619u;
        h2 = (h2 + *p) * 0x85ebca6bu;
        h2 ^= h2 >> 13;
    }
    *pH1 = h1;
    *pH2 = h2;
}
static int IsKnown(unsigned i, const br_pixelmap* map, unsigned h1, unsigned h2) {
    return map->stored != NULL && known[i].stored == map->stored && known[i].bytes == (size_t)map->row_bytes * map->height
        && known[i].h1 == h1 && known[i].h2 == h2;
}
void C2VitaHUDPrepareMap(const br_pixelmap* map) {
    extern int C2GLConvertARGB4444(br_uint_16* dst, const br_pixelmap* pm, br_boolean* has_alpha, br_boolean* partial_alpha);
    unsigned i;
    ahead.map = NULL;
    ahead.converted = 0;
    if (map_updated) {
        map_updated = 0;
        return;
    }
    if (map == NULL || !Hashable(map)) return;
    HashMap(map, &ahead.h1, &ahead.h2);
    for (i = 0; i < KNOWN && known[i].map != map; ++i) {}
    if ((i == KNOWN || !IsKnown(i, map, ahead.h1, ahead.h2)) && map->type == BR_PMT_RGBA_4444
            && (size_t)map->width * map->height <= sizeof(ahead.pixels) / sizeof(ahead.pixels[0])) {
        C2GLConvertARGB4444(ahead.pixels, map, &ahead.has_alpha, &ahead.partial_alpha);
        ahead.converted = 1;
    }
    ahead.map = map;
}
int C2VitaHUDConverted(const br_pixelmap* map, const br_uint_16** pixels, br_boolean* has_alpha, br_boolean* partial_alpha) {
    if (ahead.map != map || !ahead.converted) return 0;
    *pixels = ahead.pixels;
    *has_alpha = ahead.has_alpha;
    *partial_alpha = ahead.partial_alpha;
    return 1;
}

/* Instrument images are modified in place (gear/speed), so pointer equality alone is insufficient. The dial is
 * one of twelve images: what each of them held when it was last uploaded is remembered (two 32-bit hashes of all
 * bytes), so going from one to another uploads nothing. */
void C2VitaHUDUpdateMap(br_pixelmap* map) {
    static unsigned next;
    map_updated = 1;
    if (Hashable(map)) {
        unsigned h1, h2, i;
        if (ahead.map == map) {
            h1 = ahead.h1;
            h2 = ahead.h2;
        } else {
            HashMap(map, &h1, &h2);
        }
        for (i = 0; i < KNOWN && known[i].map != map; ++i) {}
        if (i == KNOWN) {
            i = next;
            next = (next + 1) % KNOWN;
            known[i].map = map;
            known[i].stored = NULL;
        }
        if (!IsKnown(i, map, h1, h2)) {
            C2VitaHUDMapUpload(map);
            known[i].stored = map->stored;
            known[i].bytes = (size_t)map->row_bytes * map->height;
            known[i].h1 = h1;
            known[i].h2 = h2;
        }
    } else {
        C2VitaHUDMapUpload(map);
    }
    ahead.map = NULL; /* good for this frame only */
}

void C2VitaHUDUpdateMaterial(br_material* material, br_pixelmap* map) {
    static struct {
        br_material* material;
        void *state, *buffer;
    } bindings[2];
    static unsigned next;
    unsigned i;
    for (i = 0; i < 2; ++i)
        if (bindings[i].material == material) break;
    if (i == 2) { i = next; next = (next + 1) % 2; }
    if (!C2VitaHUDOld() && material->stored != NULL && map->stored != NULL
            && material->colour_map == map && bindings[i].material == material
            && bindings[i].state == material->stored && bindings[i].buffer == map->stored) return;
    material->colour_map = map;
    BrMaterialUpdate(material, BR_MATU_COLOURMAP);
    bindings[i].material = material;
    bindings[i].state = material->stored;
    bindings[i].buffer = map->stored;
}

/* Do not guess visibility from values or detail level: only a camera-only
 * tree is provably empty. Unknown actors retain the original traversal. */
int C2VitaHUDSceneEmpty(br_actor* root) {
    br_actor* child;
    if (C2VitaHUDOld()) return 0;
    for (child = root->children; child; child = child->next)
        if (child->type != BR_ACTOR_CAMERA || child->children != NULL) return 0;
    return 1;
}
