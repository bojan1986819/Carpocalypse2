#ifndef C2_VITA_HUD_H
#define C2_VITA_HUD_H
#include <stddef.h>
#include <brender/brender.h>
int C2VitaHUDOld(void);
void C2VitaHUDUpdateMap(br_pixelmap* map);
void C2VitaHUDMapUpload(br_pixelmap* map); /* an instrument image: no readback, no mipmaps */
void C2VitaHUDUpdateMaterial(br_material* material, br_pixelmap* map);
int C2VitaHUDSceneEmpty(br_actor* root);
void C2VitaHUDReset(void);
/* Third core (vita_helper.h): looks at an instrument image before C2VitaHUDUpdateMap does, and converts it for the
 * upload if it changed (sbuffer.c takes the result with C2VitaHUDConverted). */
void C2VitaHUDPrepareMap(const br_pixelmap* map);
int C2VitaHUDConverted(const br_pixelmap* map, const br_uint_16** pixels, br_boolean* has_alpha, br_boolean* partial_alpha);
/* displays.c */
void C2VitaHUDAheadStart(br_uint_32 pThe_time);
int C2VitaHUDAheadPending(void);
void C2VitaHUDAheadWait(void);
void C2VitaHUDAheadMapWait(void);
int C2VitaHUDInstrumentsDone(void);
int C2VitaDamageHUDChanged(const void* pixels, size_t bytes);
#endif
