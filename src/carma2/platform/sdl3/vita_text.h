#ifndef C2_VITA_TEXT_H
#define C2_VITA_TEXT_H
#include <brender/brender.h>
/* Scoped to the final HUD text redraw. Each string is rendered immediately;
 * only scene setup/teardown is shared. Glyph slots live through sceneEnd. */
int C2VitaTextSceneIsOpen(void);
void C2VitaTextSceneReopen(void); /* the recording of the HUD ended (vita_hudjob.h): from here on a real scene */
void C2VitaTextBatchBegin(void);
void C2VitaTextBatchFlush(void);
void C2VitaTextBatchEnd(void);
/* Whole-redraw cache: key = everything the texts' look depends on. Replay: 1 = drawn from the cache;
 * otherwise draw the texts in a batch between Record and RecordEnd. */
int C2VitaTextCacheReplay(const void* key, unsigned bytes);
void C2VitaTextCacheRecord(const void* key, unsigned bytes);
void C2VitaTextCacheRecordEnd(void);
void C2VitaTextSceneRender(br_actor* root, br_actor* camera, br_pixelmap* colour, br_pixelmap* depth);
#endif
