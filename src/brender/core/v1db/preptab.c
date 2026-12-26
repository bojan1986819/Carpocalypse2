#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
#include "../../../carma2/platform/sdl3/vita_modeljobs.h"
#endif
#include "preptab.h"
#include "dbsetup.h"

#include "prepmap.h"

// FUNCTION: CARMA2_HW 0x00525fa0
void C2_HOOK_CDECL BrTableUpdate(br_pixelmap* table, br_uint_16 flags) {
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    if (v1db.renderer != NULL) C2VitaMJBarrierSite(C2MJ_TABLE_UPDATE);
#endif
    BrBufferUpdate(table, BRT_UNKNOWN, flags);
}