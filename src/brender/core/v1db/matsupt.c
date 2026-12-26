#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
#include "../../../carma2/platform/sdl3/vita_modeljobs.h"
#endif
#include "matsupt.h"

#include "dbsetup.h"

#include "core/fw/resource.h"

#include "c2_string.h"

#include <stddef.h>

// FUNCTION: CARMA2_HW 0x0051f240
br_material* C2_HOOK_CDECL BrMaterialAllocate(const char* name) {
    br_material* m;

    C2_HOOK_BUG_ON(sizeof(br_material) != 156);
    C2_HOOK_ASSERT((uintptr_t)&v1db.default_material==(uintptr_t)0x0079f49c);

    m = BrResAllocate(v1db.res, sizeof(br_material), BR_MEMORY_MATERIAL);
    memcpy(m, v1db.default_material, sizeof(br_material));
    m->stored = NULL;
    if (name != NULL) {
        m->identifier = BrResStrDup(m, name);
    } else {
        m->identifier = NULL;
    }
    return m;
}

// FUNCTION: CARMA2_HW 0x0051f2a0
void C2_HOOK_CDECL BrMaterialFree(br_material* m) {
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    C2VitaMJBarrierSite(C2MJ_FREE); /* MJ: drain before mutation/destruction */
#endif

    BrResFree(m);
}
