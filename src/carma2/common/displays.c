#include "displays.h"

#include "controls.h"
#include "depth.h"
#include "font.h"
#include "globvars.h"
#include "globvrbm.h"
#include "globvrkm.h"
#include "globvrpb.h"
#include "grafdata.h"
#include "graphics.h"
#include "loading.h"
#include "netgame.h"
#include "network.h"
#include "opponent.h"
#include "pedestrn.h"
#include "polyfont.h"
#include "powerups.h"
#include "smashing.h"
#include "utility.h"
#include "world.h"

#include "platform.h"

#include "c2_string.h"

#include "carpocalypse2_macros.h"
#ifdef __vita__
#include "sdl3/vita_hud.h"
#include "sdl3/vita_hudjob.h"
#include "sdl3/vita_widehud.h"
#include "sdl3/vita_helper.h"

#include "sdl3/vita_controls.h"
#ifndef CARPOCALYPSE2_MATCHING
#include "sdl3/vita_modeljobs.h"
#endif
#endif
#if defined(__vita__) || defined(C2_GLYPH_BATCH)
#include "sdl3/vita_text.h"
#include "sdl3/vita_glyph.h"
#endif
#include "c2_math.h"
#include "displays.h"

#include <stdlib.h>

// GLOBAL: CARMA2_HW 0x00589d28
float gFLOAT_00589d28 = 6.9f;

// GLOBAL: CARMA2_HW 0x00589d78
float gFLOAT_00589d78 = 0.1f;

// GLOBAL: CARMA2_HW 0x00589d7c
float gFLOAT_00589d7c = 1.0f;

// GLOBAL: CARMA2_HW 0x00589d80
double gDOUBLE_00589d80 = 0.5;

#include "netgame.h"
#include "loading1.h"
#include "graphics1.h"
#include "graphics2.h"
#include "font.h"
#include "grafdata.h"
#include "depth.h"
#include "utility.h"
#include "loading3.h"
#include "packfile.h"
#include "c2_string.h"
#include "globvars.h"
#include "globvrbm.h"
#include "globvrkm.h"
#include "globvrpb.h"
#include "platform.h"
#include "carpocalypse2_macros.h"
#ifdef __vita__
#include "sdl3/vita_perf.h"
#endif

#define HELLO _Pragma("error")
// GLOBAL: CARMA2_HW 0x00686178
br_material* gAcc_poly_material;

// GLOBAL: CARMA2_HW 0x00686174
br_actor* gAcc_poly_actor;

// GLOBAL: CARMA2_HW 0x0068617c
br_model* gAcc_poly_model;

// GLOBAL: CARMA2_HW 0x00686180
int gRender_acc_poly_actor;

// GLOBAL: CARMA2_HW 0x005962f8
br_token_value gAccent_poly_prims[] = {
    {
        BRT_BLEND_B,
        { 1 },
    }, {
        BRT_OPACITY_X,
        { 0x4b0000 },
    }, {
        BR_NULL_TOKEN,
        { -1 },
    },
};

// GLOBAL: CARMA2_HW 0x0068c880
br_matrix23 gMatrix23_0068c880;

// GLOBAL: CARMA2_HW 0x0068c868
br_vector3 gOrigin_map;

// GLOBAL: CARMA2_HW 0x00659b40
const int gCar_map_colours[4] = {
    4, 0, 0x34, 0x84,
};

// GLOBAL: CARMA2_HW 0x0068d6f4
int gINT_0068d6f4;

// GLOBAL: CARMA2_HW 0x0074abc4
float gFLOAT_0074abc4;

// GLOBAL: CARMA2_HW 0x0068d8b8
int gINT_0068d8b8;

// GLOBAL: CARMA2_HW 0x0068d8b0
br_vector2 gVector2_0068d8b0;

// GLOBAL: CARMA2_HW 0x0068c874
int gINT_0068c874;

// GLOBAL: CARMA2_HW 0x0068c878
int gINT_0068c878;

// GLOBAL: CARMA2_HW 0x0068d898
br_vector2 gOrigin_headup_map;

// GLOBAL: CARMA2_HW 0x0067c500
tHeadup gHeadups[37];

// GLOBAL: CARMA2_HW 0x0067f890
tQueued_headup gQueued_headups[4];

// GLOBAL: CARMA2_HW 0x0067f888
int gQueued_headup_count;

// GLOBAL: CARMA2_HW 0x0067fcf8
tU32 gLast_centre_headup;

// GLOBAL: CARMA2_HW 0x0079eaa8
int gCredits_won_headup;

// GLOBAL: CARMA2_HW 0x0079eaf4
int gPed_kill_count_headup;

// GLOBAL: CARMA2_HW 0x0079eaf8
int gCar_kill_count_headup;

// GLOBAL: CARMA2_HW 0x0079eaec
int gTimer_headup;

// GLOBAL: CARMA2_HW 0x0079eb40
int gTime_awarded_headup;

// GLOBAL: CARMA2_HW 0x0079eaf0
int gLaps_headup;

// GLOBAL: CARMA2_HW 0x0079eae8
int gNet_cash_headup;

// GLOBAL: CARMA2_HW 0x0079eaa4
int gNet_ped_headup;

// GLOBAL: CARMA2_HW 0x005913d4
int gLast_fancy_index = -1;

// GLOBAL: CARMA2_HW 0x005913d8
int gLast_credit_headup__displays = -1;

// GLOBAL: CARMA2_HW 0x005913dc
int gLast_time_credit_headup = -1;

// GLOBAL: CARMA2_HW 0x0067f874
tU32 gLast_earn_time;

// GLOBAL: CARMA2_HW 0x0067fd34
tU32 gLast_fancy_time;

// GLOBAL: CARMA2_HW 0x0067fcc4
tU32 gLast_time_earn_time;

// GLOBAL: CARMA2_HW 0x0067f880
int gLast_time_credit_amount;

// GLOBAL: CARMA2_HW 0x0079eac0
int gOld_times[10];

// GLOBAL: CARMA2_HW 0x0067fcd8
br_font* gBR_fonts[4];

// GLOBAL: CARMA2_HW 0x0067fd00
br_pixelmap* gRevs[13];

// GLOBAL: CARMA2_HW 0x0074cf84
br_pixelmap* gArmour_colour_map;

// GLOBAL: CARMA2_HW 0x0067fcd0
br_pixelmap* gPowerbar;

// GLOBAL: CARMA2_HW 0x0074cab4
br_pixelmap* gPower_colour_map;

// GLOBAL: CARMA2_HW 0x0074cf5c
br_pixelmap* gOffensive_colour_map;

// GLOBAL: CARMA2_HW 0x006815bc
br_pixelmap* gIcon_test;

// GLOBAL: CARMA2_HW 0x0074ca1c
br_pixelmap* gCurrent_rev;

// GLOBAL: CARMA2_HW 0x0067c4f8
br_pixelmap* gHud_curve1;

// GLOBAL: CARMA2_HW 0x0067fcfc
br_pixelmap* gHud_curve2;

// GLOBAL: CARMA2_HW 0x0067f87c
br_pixelmap* gHud_curve3;

// GLOBAL: CARMA2_HW 0x0067fcf4
br_pixelmap* gGrey_top5;

// GLOBAL: CARMA2_HW 0x0074cf00
br_pixelmap* gDamage_hud;

// GLOBAL: CARMA2_HW 0x0074ca80
br_pixelmap* gTimer_lhs;

// GLOBAL: CARMA2_HW 0x0074ca44
br_pixelmap* gHud_timer_rhs;

// GLOBAL: CARMA2_HW 0x006815b8
br_pixelmap* gIcon_armour;

// GLOBAL: CARMA2_HW 0x006815b4
br_pixelmap* gIcon_power;

// GLOBAL: CARMA2_HW 0x0067c4f0
br_pixelmap* gIcon_offense;

// GLOBAL: CARMA2_HW 0x0067c4f4
br_pixelmap* gIcon_greyBloc1;

// GLOBAL: CARMA2_HW 0x0067fce8
br_pixelmap* gIcon_litBloc1;

// GLOBAL: CARMA2_HW 0x0067fcd4
br_pixelmap* gIcon_grnBlock1;

// GLOBAL: CARMA2_HW 0x0067fd40
tHud_message gHud_messages[46];

// GLOBAL: CARMA2_HW 0x00705be0
int gCredit_multiplier;

// GLOBAL: CARMA2_HW 0x0067f878
int gLast_credit_amount;

// GLOBAL: CARMA2_HW 0x0067fcc0
tU32 gLast_fancy_headup;

// GLOBAL: CARMA2_HW 0x005913ec
int gPrev_ps_apo_levels[3] = { -1, -1, -1};

// GLOBAL: CARMA2_HW 0x005913f8
int gPrev_ps_drawn_levels[3] = { -1, -1, -1};

// GLOBAL: CARMA2_HW 0x005913e0
int gPS_apo_level_changed[3] = { 1, 1, 1};

// GLOBAL: CARMA2_HW 0x0068d6ec
int gBack_original_origin_x;

// GLOBAL: CARMA2_HW 0x0068d6e8
int gBack_original_origin_y;

// GLOBAL: CARMA2_HW 0x0068d88c
int gBack_original_base_x;

// GLOBAL: CARMA2_HW 0x0068d888
int gBack_original_base_y;

// FUNCTION: CARMA2_HW 0x0045aa60
void C2_HOOK_STDCALL CreateAccentPolyActor(float pX, float pY, float pWidth, float pHeight) {

    if (gAcc_poly_material == NULL) {
        gAcc_poly_material = BrMaterialAllocate("Acc Poly Mat");
        gAcc_poly_material->colour = 0x80;
        gAcc_poly_material->flags = BR_MATF_ALWAYS_VISIBLE;
        BrMaterialAdd(gAcc_poly_material);
        gAcc_poly_material->extra_prim = gAccent_poly_prims;
        gAcc_poly_material->extra_prim[1].v.x = 0x800000;
        BrMaterialUpdate(gAcc_poly_material, BR_MATU_EXTRA_PRIM);
    }
    if (gAcc_poly_actor == NULL) {
        gAcc_poly_model = BrModelAllocate("Tint Poly", 6, 2);
        gAcc_poly_model->vertices[0].p.v[0] = pX;
        gAcc_poly_model->vertices[0].p.v[1] = -pY;
        gAcc_poly_model->vertices[0].p.v[2] = -1.01f;
        gAcc_poly_model->vertices[1].p.v[0] = pX + pWidth;
        gAcc_poly_model->vertices[1].p.v[1] = -pY;
        gAcc_poly_model->vertices[1].p.v[2] = -1.01f;
        gAcc_poly_model->vertices[2].p.v[0] = pX;
        gAcc_poly_model->vertices[2].p.v[1] = -(pY + pHeight);
        gAcc_poly_model->vertices[2].p.v[2] = -1.01f;
        gAcc_poly_model->vertices[3].p.v[0] = pX + pWidth;
        gAcc_poly_model->vertices[3].p.v[1] = -pY;
        gAcc_poly_model->vertices[3].p.v[2] = -1.01f;
        gAcc_poly_model->vertices[4].p.v[0] = pX + pWidth;
        gAcc_poly_model->vertices[4].p.v[1] = -(pY + pHeight);
        gAcc_poly_model->vertices[4].p.v[2] = -1.01f;
        gAcc_poly_model->vertices[5].p.v[0] = pX;
        gAcc_poly_model->vertices[5].p.v[1] = -(pY + pHeight);
        gAcc_poly_model->vertices[5].p.v[2] = -1.01f;
        gAcc_poly_model->faces[0].vertices[0] = 0;
        gAcc_poly_model->faces[0].vertices[1] = 1;
        gAcc_poly_model->faces[0].vertices[2] = 2;
        gAcc_poly_model->faces[1].vertices[0] = 3;
        gAcc_poly_model->faces[1].vertices[1] = 4;
        gAcc_poly_model->faces[1].vertices[2] = 5;
        gAcc_poly_actor = BrActorAllocate(BR_ACTOR_MODEL, NULL);
        gAcc_poly_actor->material = gAcc_poly_material;
        gAcc_poly_model->faces[0].material = gAcc_poly_material;
        gAcc_poly_model->faces[1].material = gAcc_poly_material;
        gAcc_poly_actor->model = gAcc_poly_model;
        BrModelAdd(gAcc_poly_model);
    }
    if (!gRender_acc_poly_actor) {
        gRender_acc_poly_actor = 1;
        BrActorAdd(g2d_camera, gAcc_poly_actor);
    }
}

// FUNCTION: CARMA2_HW 0x0044b300
void C2_HOOK_FASTCALL EarnCredits2(int pAmount, const char* pPrefix_text) {
    char s[256];
    int original_amount;
    tU32 the_time;

    if (gRace_finished) {
        return;
    }
    the_time = GetTotalTime();
    if (pAmount == 0) {
        return;
    }
    if (gCredit_multiplier != 0) {
        pAmount *= gCredit_multiplier;
    }
    original_amount = pAmount;
    if (gLast_credit_headup__displays >= 0 && the_time - gLast_earn_time < 2000) {
        pAmount += gLast_credit_amount;
    }
    gLast_credit_amount = pAmount;
    if (pAmount >= 2) {
        sprintf(s, "%s%d %s", pPrefix_text, pAmount, GetMiscString(eMiscString_credits));
    } else if (pAmount == 1) {
        sprintf(s, "%s1 %s", pPrefix_text, GetMiscString(eMiscString_credit));
    } else if (pAmount == -1) {
        sprintf(s, "%s%s 1 %s", pPrefix_text, GetMiscString(eMiscString_lost_credits_prefix), GetMiscString(eMiscString_credit));
    } else {
        sprintf(s, "%s%s %d %s", GetMiscString(eMiscString_lost_credits_prefix), pPrefix_text, -pAmount, GetMiscString(eMiscString_credits));
    }
    gProgram_state.credits += original_amount;
    gLast_credit_headup__displays = NewTextHeadupSlot(4, 0, 2000, -4, s);
    gLast_earn_time = the_time;
}

// FUNCTION: CARMA2_HW 0x0044b440
void C2_HOOK_FASTCALL EarnCredits(int pAmount) {
    EarnCredits2(pAmount, "");
}

// FUNCTION: CARMA2_HW 0x0044b450
void C2_HOOK_FASTCALL EarnCreditsRounded(int pAmount) {
    EarnCredits2((pAmount + 50) - (pAmount + 50) % 100, "");
}

// FUNCTION: CARMA2_HW 0x0044b470
int C2_HOOK_FASTCALL SpendCredits(int pAmount) {
    int result;

    result = gProgram_state.credits - pAmount;
    gProgram_state.credits = result;
    if (result < 0) {
        gProgram_state.credits = 0;
    } else {
        return 0;
    }
    return result;
}

// FUNCTION: CARMA2_HW 0x0044b490
void C2_HOOK_FASTCALL AwardTime(tU32 pTime) {
    char s[256];
    tU32 original_amount;
    tU32 the_time;
    int i;

    if (gRace_finished || gFreeze_timer || gNet_mode != eNet_mode_none || (*(tGraf_data**)((char*)&gCurrent_race + 0x98))->field_0x18c) {
        return;
    }
    the_time = GetTotalTime();
    if (pTime != 0) {
        for (i = 9; i > 0; i--) {
            gOld_times[i] = gOld_times[i - 1];
        }
        gOld_times[0] = pTime;
        original_amount = pTime;
        if (gLast_time_credit_headup >= 0 && (the_time - gLast_time_earn_time) < 2000) {
            pTime += gLast_time_credit_amount;
        }
        gLast_time_credit_amount = pTime;
        gTimer += original_amount * 1000;
        s[0] = '+';
        TimerString(1000 * pTime, &s[1], 0, 0, 0);
        gLast_time_credit_headup = NewTextHeadupSlot2(0xb, 0, 2000, -2, s, 1);
        gLast_time_earn_time = the_time;
    }
}

// FUNCTION: CARMA2_HW 0x0044b590
void C2_HOOK_FASTCALL AwardTimeRounded(tU32 pTime) {
    char s[256];
    tU32 original_amount;
    tU32 the_time;
    int i;
    tU32 rounded_time;

    rounded_time = pTime - (pTime + 2) % 5 + 2;
    if (gRace_finished || gFreeze_timer || gNet_mode != eNet_mode_none || (*(tGraf_data**)((char*)&gCurrent_race + 0x98))->field_0x18c) {
        return;
    }
    the_time = GetTotalTime();
    if (rounded_time != 0) {
        for (i = 9; i > 0; i--) {
            gOld_times[i] = gOld_times[i - 1];
        }
        gOld_times[0] = rounded_time;
        original_amount = rounded_time;
        if (gLast_time_credit_headup >= 0 && (the_time - gLast_time_earn_time) < 2000) {
            rounded_time += gLast_time_credit_amount;
        }
        gLast_time_credit_amount = rounded_time;
        gTimer += original_amount * 1000;
        s[0] = '+';
        TimerString(1000 * rounded_time, &s[1], 0, 0, 0);
        gLast_time_credit_headup = NewTextHeadupSlot2(0xb, 0, 2000, -2, s, 1);
        gLast_time_earn_time = the_time;
    }
}

// FUNCTION: CARMA2_HW 0x0044b170
void C2_HOOK_FASTCALL ChangingView(void) {
    tU32 the_time;

#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    if (gProgram_state.new_view != eView_undefined) {
        C2VitaMJBarrierSite(C2MJ_TRANSITION);
    }
#endif
    the_time = PDGetTotalTime() - gProgram_state.view_change_start;
    if (gProgram_state.new_view == eView_undefined) {
        return;
    }
    gScreen_wobble_x = 0;
    gScreen_wobble_y = 0;
    if (the_time > 175 && gProgram_state.which_view == gProgram_state.new_view) {
        if (gProgram_state.pending_view != eView_undefined) {
            switch (gProgram_state.pending_view) {
            case eView_left:
                LookLeft();
                break;
            case eView_forward:
                LookForward();
                break;
            case eView_right:
                LookRight();
                break;
            default:
                break;
            }
        } else {
            gProgram_state.new_view = eView_undefined;
        }
    } else if (the_time > 87) {
        gProgram_state.which_view = gProgram_state.new_view;
        switch (gProgram_state.new_view) {
        case eView_left:
            gProgram_state.cockpit_image_index = 1;
            break;
        case eView_forward:
            gProgram_state.cockpit_image_index = 0;
            break;
        case eView_right:
            gProgram_state.cockpit_image_index = 2;
            break;
        default:
            break;
        }
        AdjustRenderScreenSize();
        if (gProgram_state.old_view < gProgram_state.new_view) {
            gScreen_wobble_x = (int)((double)(175 - the_time) * (double)gCurrent_graf_data->cock_margin_x * (2. / 175.));
        } else {
            gScreen_wobble_x = (int)((double)(175 - the_time) * (double)gCurrent_graf_data->cock_margin_x * (-2. / 175.));
        }
    } else {
        if (gProgram_state.old_view < gProgram_state.new_view) {
            gScreen_wobble_x = (int)((double)the_time * (double)gCurrent_graf_data->cock_margin_x * (-2. / 175.));
        } else {
            gScreen_wobble_x = (int)((double)the_time * (double)gCurrent_graf_data->cock_margin_x * (2. / 175.));
        }
    }
}

br_uint_32 C2_HOOK_FASTCALL CarArrowColour(tCar_spec *pCar, tVehicle_type pCategory) {
    tNet_game_player_info* net_player;

    if (gNet_mode != eNet_mode_none && pCar->shrapnel_materials[0] != NULL) {
        net_player = NetPlayerFromCar(pCar);
        if (net_player->field_0x80) {
            return 0xffffffff;
        } else {
            return pCar->shrapnel_materials[0]->index_base;
        }
    } else {
        if (pCar->knackered) {
            return 0x0;
        } else {
            return gCar_map_colours[pCategory];
        }
    }
}

void C2_HOOK_FASTCALL DrawCarArrow(br_pixelmap* pScreen, tCar_spec *pCar, tU32 pTime, const br_vector3* pPosition, tVehicle_type category) {

    DrawMapBlip(pScreen, pCar, pTime, &pCar->car_master_actor->t.t.mat, pPosition, CarArrowColour(pCar, category));
}

void C2_HOOK_FASTCALL DrawSmashBlip(br_pixelmap* pScreen, tU32 pTime, const br_vector3* pPosition, int pIndex) {
    br_vector3 map_pos;
    br_vector3 dir;
    br_scalar dot;

    BrMatrix34ApplyP(&map_pos, pPosition, &gCurrent_race.map_transformation);
    BrVector3Set(&dir,
        (float)(gHeadup_map_half_width + gINT_0068d890 + gINT_0074ab8c) - map_pos.v[0],
        (float)(gHeadup_map_half_height + gINT_0068c858 + gINT_0074ab88) - map_pos.v[1],
        0.f);
    dot = BrVector3LengthSquared(&dir);
    if (gINT_0068d6f4 == -1 || dot < gFLOAT_0074abc4) {
        gINT_0068d8b8 = 0;
        gINT_0068d6f4 = pIndex;
        gVector2_0068d8b0.v[0] = dir.v[0];
        gVector2_0068d8b0.v[1] = dir.v[1];
        gFLOAT_0074abc4 = dot;
    }
    if (gNet_mode == eNet_mode_none && (pTime & 0x100)) {
        if (gMap_view == 2) {
            PossibleLock(1);
        }
        DRPixelmapRectangleMaskedCopy(pScreen,
            (int)(map_pos.v[0] - gSmashy_dot->width / 2),
            (int)(map_pos.v[1] - gSmashy_dot->height / 2),
            gSmashy_dot,
            0,
            0,
            gSmashy_dot->width,
            gSmashy_dot->height);
        if (gMap_view == 2) {
            PossibleUnlock(1);
        }
    }
}

// FUNCTION: CARMA2_HW 0x00495e10
void C2_HOOK_FASTCALL DoMapOverlays(br_pixelmap* pScreen) {
    tU32 the_time;
    int category;
    int car_count;
    tCar_spec* car;
    int ped_count;
    int powerup_count;
    tNet_game_player_info* net_player;
    int i;
    br_vector3 ped_position;
    br_vector3* smash_position;
    br_actor* actor;

    the_time = PDGetTotalTime();
    if (gCurrent_race.race_spec->race_type == kRaceType_Carma1 || gCurrent_race.race_spec->race_type == kRaceType_Checkpoints) {
        if (gMap_view == 2) {
            DoSomeThingsToCheckpoints(pScreen, the_time, CalcMapCheckpoint, 1);
            DoSomeThingsToCheckpoints(pScreen, the_time, DrawCheckpoint, 1);
        }
        else {
            DoSomeThingsToCheckpoints(pScreen, the_time, CalcMapCheckpoint2, 1);
        }
    }
    if ((gShow_peds_on_map || gCurrent_race.race_spec->race_type == kRaceType_Peds)
            || (gNet_mode != eNet_mode_none && gCurrent_net_game->options.show_powerups_on_map)) {

        ped_count = GetPedCount();
        for (i = 0; i < ped_count; i++) {
            if (GetPedPosition(i, &ped_position)) {
                DrawMapSmallBlip(pScreen, the_time, &ped_position, 52);
            }
        }
    }

    if ((gNet_mode != eNet_mode_none && gCurrent_net_game->options.show_powerups_on_map)
            || gCurrent_race.race_spec->expansion) {

        powerup_count = GetPowerupCount();
        for (i = 0; i < powerup_count; i++) {
            GetPowerupPosition(i, &ped_position);
            DrawMapSmallBlip(pScreen, the_time, &ped_position, 4);
        }
    }
    for (category = gShow_opponents ? eVehicle_opponent : eVehicle_self; category >= (gMap_view == 1 ? eVehicle_net_player : eVehicle_self); category -= 1) {
        if (category == eVehicle_self) {
            car_count = 1;
        } else {
            car_count = GetCarCount(category);
        }
        for (i = 0; i < car_count; i++) {
            if (category == eVehicle_self) {
                car = &gProgram_state.current_car;
            } else {
                car = GetCarSpec(category, i);
            }
            if (gNet_mode != eNet_mode_none) {
                net_player = NetPlayerFromCar(car);
            }
            if (gNet_mode == eNet_mode_none
                    || (!car->knackered && !net_player->wasted && net_player->player_status >= ePlayer_status_racing)) {

                if (category == eVehicle_self) {
                    actor = gPlayer_car_master_actor;
                } else {
                    actor = GetCarSpec(category, i)->car_master_actor;
                }
                DrawCarArrow(pScreen, car, the_time, &actor->t.t.translate.t, category);
            }
        }
    }
    if (gCurrent_race.race_spec->race_type >= kRaceType_Smash) {
        for (i = 0; i < gCount_smashable_race_targets; i++) {
            tSmashable_race_target* smash_target = &gSmashable_race_targets[i];

            if ((smash_target->model != NULL && smash_target->actor->render_style != BR_RSTYLE_NONE && smash_target->actor->model == smash_target->model)
                    || (smash_target->field_0x8 >= 0 && gPedestrian_array[smash_target->field_0x8].hit_points > 0)) {
                if (smash_target->field_0x8 >= 0) {
                    smash_position = &gPedestrian_array[smash_target->field_0x8].pos;
                } else {
                    smash_position = &smash_target->actor->t.t.translate.t;
                }

                DrawSmashBlip(pScreen, the_time, smash_position, i);
            }
        }
    }
}

// FUNCTION: CARMA2_HW 0x00494f40
void C2_HOOK_FASTCALL BuildOppoBar(int pX, int pY) {
    br_material* material;
    br_model* model;
    br_actor* actor;
    int x;

    x = pX;

    material = BrMaterialAllocate("OppoBar Material");
    if (material == NULL) {
        return;
    }
    material->flags = BR_MATF_PRELIT | BR_MATF_SMOOTH | BR_MATF_ALWAYS_VISIBLE;
    model = BrModelAllocate("OppoBar Model", 4, 2);
    if (model == NULL) {
        return;
    }
    model->faces[0].vertices[0] = 0;
    model->faces[0].vertices[1] = 1;
    model->faces[0].vertices[2] = 2;
    model->faces[1].vertices[0] = 1;
    model->faces[1].vertices[1] = 3;
    model->faces[1].vertices[2] = 2;

    model->vertices[0].p.v[0] = (br_scalar)x;
    model->vertices[0].p.v[1] = (br_scalar)-pY;
    model->vertices[0].p.v[2] = -1.5f;
    model->vertices[1].p.v[0] = (br_scalar)(x + 20);
    model->vertices[1].p.v[1] = (br_scalar)-pY;
    model->vertices[1].p.v[2] = -1.5f;
    model->vertices[2].p.v[0] = (br_scalar)x;
    model->vertices[2].p.v[1] = (br_scalar)(-7 - pY);
    model->vertices[2].p.v[2] = -1.5f;
    model->vertices[3].p.v[0] = (br_scalar)(x + 20);
    model->vertices[3].p.v[1] = (br_scalar)(-7 - pY);
    model->vertices[3].p.v[2] = -1.5f;

    model->vertices[0].red = 0xff;
    model->vertices[0].grn = 0;
    model->vertices[0].blu = 0;
    model->vertices[2].red = 0xff;
    model->vertices[2].grn = 0;
    model->vertices[2].blu = 0;

    model->flags |= BR_MODF_KEEP_ORIGINAL;
    BrModelAdd(model);
    BrMaterialAdd(material);
    actor = BrActorAllocate(BR_ACTOR_MODEL, NULL);
    gLit_op_stat_actor = actor;
    if (actor != NULL) {
        actor->material = material;
        gLit_op_stat_actor->model = model;
    }
}

// FUNCTION: CARMA2_HW 0x00441350
int C2_HOOK_FASTCALL GetOpponentDamageScore(tCar_spec* pCar) {
    int dmg;
    int avg;
    int pos0;
    int pos1;
    int pos2;
    int result;

    if (*(int*)((char*)pCar + 0x1d4) != 0) {
        return 0;
    }
    dmg = *(int*)((char*)pCar + 0x698);
    dmg += *(int*)((char*)pCar + 0x6c4);
    dmg += *(int*)((char*)pCar + 0x640);
    dmg += *(int*)((char*)pCar + 0x66c);
    pos0 = *(int*)((char*)pCar + 0x4e0);
    pos1 = *(int*)((char*)pCar + 0x50c);
    pos2 = *(int*)((char*)pCar + 0x538);
    avg = dmg / 4;
    if (pos0 > 75 || pos1 > 75 || pos2 > 75 || avg > 75) {
        if (pos0 > pos1 && pos0 > pos2 && pos0 > avg) {
            return 100 - pos0;
        }
        if (pos1 > pos2 && pos1 > avg) {
            return 100 - pos1;
        }
        if (pos2 > avg) {
            return 100 - pos2;
        }
        return 100 - avg;
    }
    result = 100 - (avg + pos2 + pos1 + pos0) / 4;
    if (result >= 25) {
        return result;
    }
    return 25;
}

// C2PORT-NONMATCHING: best 37.89% | difftest PASS 2000 trials (spec difftest/specs/004af640_GetOpponentStatus.json) | reason VC5 combines opponent loops and objective switch
// FUNCTION: CARMA2_HW 0x004af640
tOpponent_Status C2_HOOK_FASTCALL GetOpponentStatus(tCar_spec* pCar) {
    tOpponent_spec* opponent;
    tOpponent_spec* op;
    int i;
    int count;

    opponent = NULL;
    if ((pCar->car_ID & 0xff00) == 0x200) {
        count = gProgram_state.AI_vehicles.number_of_opponents;
        op = gProgram_state.AI_vehicles.opponents;
        for (i = 0; i < count; i++, op++) {
            if (op->car_spec == pCar) {
                opponent = op;
                break;
            }
        }
    } else if ((pCar->car_ID & 0xff00) == 0x300) {
        count = gNumber_of_cops_before_faffage;
        op = gProgram_state.AI_vehicles.cops;
        for (i = 0; i < count; i++, op++) {
            if (op->car_spec == pCar) {
                opponent = op;
                break;
            }
        }
    }

    if (*(int*)((char*)pCar + 0x1d4) != 0) {
        return eOpponent_status_Wasted;
    }
    if (gCountdown != 0) {
        return eOpponent_status_On_grid;
    }
    if (gTime_stamp_for_this_munging < opponent->stun_time_ends) {
        return eOpponent_status_Stunned;
    }
    if (*(int*)((char*)opponent + 0xbc) != 0 && opponent->current_objective != eOOT_get_near_player) {
        return eOpponent_status_Confused;
    }
    switch (opponent->current_objective) {
        case eOOT_complete_race:
            return eOpponent_status_Racing;
        case eOOT_pursue_and_twat:
            return eOpponent_status_Trying_to_kill_you;
        case eOOT_run_away:
            return eOpponent_status_Running_away;
        case eOOT_get_near_player:
            return eOpponent_status_Trying_to_get_to_you;
        case eOOT_frozen:
            return eOpponent_status_Frozen;
        default:
            return eOpponent_status_Trying_to_get_to_you;
    }
}

#pragma auto_inline(off)
// FUNCTION: CARMA2_HW 0x00575bf0
char* C2_HOOK_CDECL LookForChar(const char* pString, int pChar) {
    while (*pString != '\0') {
        if (*pString == (char)pChar) {
            return (char*)pString;
        }
        pString++;
    }
    return NULL;
}
#pragma auto_inline(on)

// FUNCTION: CARMA2_HW 0x00576850
int C2_HOOK_CDECL FUN_00576850(int pValue) {

    return pValue + 0x20;
}

// GLOBAL: CARMA2_HW 0x0068d900
tU32 gOppo_stat_flash_change_1;
// GLOBAL: CARMA2_HW 0x0068d904
tU32 gOppo_stat_flash_change_2;
// GLOBAL: CARMA2_HW 0x0068d908
int gOppo_stat_flash_state_1;
// GLOBAL: CARMA2_HW 0x0068d90c
int gOppo_stat_flash_state_2;
// GLOBAL: CARMA2_HW 0x00659b24
int gOppo_stat_message_index = -1;

extern int C2_HOOK_CDECL sub_576c00(int pValue, int pDivisor);

// FUNCTION: CARMA2_HW 0x00494900
void C2_HOOK_FASTCALL DoOpponentStatusHeadup(void) {
    int damage;
    int status;
    int choice;
    int is_girl;
    char* p;
    char text[0x100];
    char copy[0x100];

    br_pixelmap* pm = gLit_op_stat;
    if (pm == NULL) {
        pm = LoadPixelmap("litopstat.tif");
        gLit_op_stat = pm;
    }
    BRPM_convert(pm, gBack_screen->type);

    Flash(250, &gOppo_stat_flash_change_1, &gOppo_stat_flash_state_1);

    if (gTarget_lock_enabled && Flash(500, &gOppo_stat_flash_change_2, &gOppo_stat_flash_state_2)) {
        DRPixelmapText(gBack_screen, gCurrent_graf_data->field_0x4d8, gCurrent_graf_data->field_0x4dc, &gFonts[23],
            GetMiscString(0xfd), gBack_screen->width);
    } else {
        const char* stat_text =
            GetMiscString((gTarget_lock_car_2 == NULL || gTarget_lock_car_2->driver == eDriver_oppo) ? 0xf6 : 0xf7);
        DRPixelmapText(gBack_screen, gCurrent_graf_data->field_0x4d8, gCurrent_graf_data->field_0x4dc, &gFonts[23],
            stat_text, gBack_screen->width);
    }

    DRPixelmapText(gBack_screen, gCurrent_graf_data->field_0x4e0, gCurrent_graf_data->field_0x4e4, &gFonts[23],
        GetMiscString(0xf8), gBack_screen->width);

    if (gNet_mode == eNet_mode_none) {
        DRPixelmapText(gBack_screen, gCurrent_graf_data->field_0x4e8, gCurrent_graf_data->field_0x4ec, &gFonts[23],
            GetMiscString(0xf9), gBack_screen->width);
    }

    if (gTarget_lock_car_2 == NULL) {
        return;
    }

    if (gNet_mode != eNet_mode_none) {
        strcpy(text, NetPlayerFromCar(gTarget_lock_car_2)->player_name);
    } else {
        unsigned int cid = gTarget_lock_car_2->car_ID;
        strcpy(text, GetDriverName(cid >> 8, cid & 0xff));
    }
    DRPixelmapText(gBack_screen, gCurrent_graf_data->field_0x4f0, gCurrent_graf_data->field_0x4f4, &gFonts[23],
        text, gBack_screen->width);

    BrMatrix34Translate(&gCar_icons_model_actor->t.t.mat,
        (br_scalar)(float)gCurrent_graf_data->field_0x4f8, (br_scalar)(float)-gCurrent_graf_data->field_0x4fc, 0.0f);
    gCar_icons_model_actor->material->colour_map =
        gTexture_maps[gCar_icons[gTarget_lock_car_2->index].index];
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    if (!C2VitaHUDRecordMaterial(gCar_icons_model_actor->material))
#endif
    BrMaterialUpdate(gCar_icons_model_actor->material, BR_MATU_COLOURMAP);
    gCar_icons_model_actor->model = gCar_icons[gTarget_lock_car_2->index].model;
    RenderThisHeadup(gCar_icons_model_actor);

    if (gTarget_lock_car_2 == NULL) {
        return;
    }

    damage = GetOpponentDamageScore(gTarget_lock_car_2);
    sprintf(text, "%d%%", damage);
    DRPixelmapText(gBack_screen, gCurrent_graf_data->field_0x500, gCurrent_graf_data->field_0x504, &gFonts[23],
        text, gBack_screen->width);
    sub_576c00(damage, 10);

    if (gLit_op_stat_actor == NULL) {
        BuildOppoBar(gCurrent_graf_data->field_0x508, gCurrent_graf_data->field_0x50c + 2);
    }

    if (damage > 0) {
        br_model* model;
        if (damage > 100) {
            damage = 100;
        }
        model = gLit_op_stat_actor->model;
        model->vertices[1].p.v[0] = model->vertices[0].p.v[0] + (br_scalar)damage;
        model->vertices[3].p.v[0] = model->vertices[2].p.v[0] + (br_scalar)damage;
        {
            int rgb = (int)(damage * 255 / 100);
            model->vertices[1].red = (br_uint_8)(0xff - rgb);
            model->vertices[1].grn = (br_uint_8)rgb;
            model->vertices[1].blu = 0;
            model->vertices[3].red = (br_uint_8)(0xff - rgb);
            model->vertices[3].grn = (br_uint_8)rgb;
            model->vertices[3].blu = 0;
        }
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
        if (!C2VitaHUDRecordModel(model))
#endif
        BrModelUpdate(model, BR_MODU_VERTICES);
        RenderThisHeadup(gLit_op_stat_actor);
    }

    if (gTarget_lock_car_2 == NULL) {
        return;
    }
    if (gTarget_lock_car_2->driver != eDriver_oppo) {
        return;
    }

    status = GetOpponentStatus(gTarget_lock_car_2);
    if (gTarget_lock_car_1 == gTarget_lock_car_2 && gPrevious_opponent_status == status) {
        choice = gOppo_stat_message_index;
    } else {
        choice = IRandomBetween(0, gOppo_status_messages[status].count - 1);
    }
    if (status == eOpponent_status_Wasted && gTarget_lock_car_1 != gTarget_lock_car_2) {
        gTime_oppobar_target_wasted = PDGetTotalTime();
    } else if (gPrevious_opponent_status != status) {
        gTime_oppobar_target_wasted = PDGetTotalTime();
    }
    gOppo_stat_message_index = choice;
    gPrevious_opponent_status = (tOpponent_Status)status;
    gTarget_lock_car_1 = gTarget_lock_car_2;

    if (status == eOpponent_status_Wasted && gOppo_stat_flash_state_1 == 0) {
        return;
    }
    if (gNet_mode != eNet_mode_none) {
        return;
    }

    is_girl = gTarget_lock_car_2->is_girl;
    strcpy(text, gOppo_status_messages[status].messages[choice]);
    p = LookForChar(text, '%');
    while (p != NULL) {
        int index;
        strcpy(copy, p + 1);
        index = 0x100;
        if (is_girl) {
            index = 0x101;
        }
        strcpy(p, GetMiscString(index));
        strcat(text, copy);
        p = LookForChar(text, '%');
    }
    p = LookForChar(text, '&');
    while (p != NULL) {
        int index;
        strcpy(copy, p + 1);
        index = 0x102;
        if (is_girl) {
            index = 0x103;
        }
        strcpy(p, GetMiscString(index));
        strcat(text, copy);
        p = LookForChar(text, '&');
    }
    DRPixelmapText(gBack_screen, gCurrent_graf_data->field_0x510, gCurrent_graf_data->field_0x514, &gFonts[23],
        text, gBack_screen->width);
}
#pragma auto_inline(on)

// FUNCTION: CARMA2_HW 0x00496b10
void C2_HOOK_FASTCALL CheckpointLine(br_pixelmap* pMap, int pCheckpoint, tU32 pTime, int pTarget) {
    int p2_x;
    int p2_y;
    tRace_checkpoint_spec* checkpoint;

    if (pCheckpoint >= 0 && pCheckpoint < gCurrent_race.check_point_count) {
        checkpoint = &gCurrent_race.checkpoints[pCheckpoint];
        if (checkpoint->map_position.v[0] < 0.f) {
            p2_x = 8;
            p2_y = (int)((checkpoint->map_position.v[1] - (float)gINT_0074abd0)
                * ((float)gINT_0074abd4 / ((float)gINT_0074abd4 - checkpoint->map_position.v[0]))
                + (float)gINT_0074abd0);
        } else {
            p2_x = (int)(checkpoint->map_position.v[0] + 8.f);
            p2_y = (int)checkpoint->map_position.v[1];
        }
        FancyDrawLine(pMap, gINT_0074abd4 + 8, gINT_0074abd0, p2_x, p2_y, 132, 100);
    }
}

// FUNCTION: CARMA2_HW 0x00495d00
void C2_HOOK_FASTCALL DrawOffsetCheckpoint(br_pixelmap* pMap, int pCheckpoint, tU32 pTime, int pTarget) {
    // GLOBAL: CARMA2_HW 0x0068d8f0
    static tU32 last_flash;
    // GLOBAL: CARMA2_HW 0x0068d8f4
    static int flash_state;
    tRace_checkpoint_spec* checkpoint;

    if ((pCheckpoint >= 0 && pCheckpoint < gCurrent_race.check_point_count
            && gTrack_version > 0 && pTarget == 0) || Flash(300, &last_flash, &flash_state)) {
        checkpoint = &gCurrent_race.checkpoints[pCheckpoint];
        if (checkpoint->map_position.v[0] >= 0.0f
                && checkpoint->map_position.v[0] < (float)pMap->width
                && checkpoint->map_position.v[1] >= 0.0f
                && checkpoint->map_position.v[1] < (float)pMap->height) {
            DRPixelmapRectangleMaskedCopy(pMap,
                (br_int_16)(int)(checkpoint->map_position.v[0] + 8.0f - (float)gCheckpoint_digit_center_x),
                (br_int_16)(int)(checkpoint->map_position.v[1] - (float)(int)gCheckpoint_digit_center_y),
                gCheckpoint_numbers,
                0,
                (br_int_16)(pCheckpoint * gCheckpoint_digit_height),
                gCheckpoint_numbers->width,
                (br_int_16)gCheckpoint_digit_height);
        }
    }
}

void C2_HOOK_FASTCALL DoDirectionFinderStuff(br_pixelmap* pMap) {
    tU32 the_time;
    const br_vector2* ptr_v;
    br_scalar tmp;
    br_vector2 tv;

    the_time = PDGetTotalTime();
    if ((gMini_map_visible || gMap_view == 2)
            && gCheckpoint_finder_enabled
            && (gCurrent_race.race_spec->race_type == kRaceType_Carma1 ||
                gCurrent_race.race_spec->race_type == kRaceType_Checkpoints)) {
        DoSomeThingsToCheckpoints(pMap, the_time, CheckpointLine, 0);
    }
    if (gCurrent_race.race_spec->race_type >= kRaceType_Smash) {
        if (gINT_0068d6f4 < 0) {
            return;
        }
        ptr_v = &gVector2_0068d8b0;
        tmp = gFLOAT_0074abc4;
    } else if ((gNet_mode != eNet_mode_none
            || gCurrent_race.race_spec->race_type == kRaceType_Carma1
            || gCurrent_race.race_spec->race_type == kRaceType_Cars) && gTarget_lock_car_2 != NULL) {
        ptr_v = &gVector2_0068d6d8;
        tmp = gFLOAT_0074ab90;
    } else {
        return;
    }
    if (tmp > gFLOAT_0074abb8) {
        BrMatrix23TApplyV(&tv, ptr_v, &gMatrix23_0068c880);
        tmp = sqrtf(tmp) - (float)gCurrent_graf_data->field_0x51c;
        BrVector2Normalise(&tv, &tv);
        if (fabsf(tmp * tv.v[0]) > (float)gINT_0074abd4) {
            tmp *= (float)gINT_0074abd4 / fabsf(tmp * tv.v[0]);
        }
        if (gMini_map_visible || gMap_view == 2) {
            FancyDrawLine(pMap,
                gINT_0074abd4 + 8, gINT_0074abd0,
                (int)((float)gINT_0074abd4 - tmp * tv.v[0] + 8.f),
                (int)((float)gINT_0074abd0 - tmp * tv.v[1]),
                52, 75);
        }
    }
}

void C2_HOOK_FASTCALL DoNearestOpponentRelativeheightMarkerStuff(br_pixelmap* pMap) {
    int half_height;
    int border_height;
    br_scalar delta_height;
    int ym;
    int yt;

    if ((gMini_map_visible || gMap_view == 2)
            && gTarget_lock_car_2 != NULL) {
//        y = (int)(((gPlayer_car_master_actor->t.t.translate.t.v[1] - gTarget_lock_car_2->pos.v[1]) *
//                (float)gCurrent_graf_data->field_0x518 * 0.5f * 0.46f);
        half_height = pMap->height / 2;
        border_height = (int)(pMap->height * 0.05f);
        BrPixelmapLine(pMap, 1, border_height, 3, border_height, RGB565_TO_BACKSCREEN_COLOUR(7, 46, 7));
        BrPixelmapLine(pMap, 1, pMap->height - border_height, 3, pMap->height - border_height, RGB565_TO_BACKSCREEN_COLOUR(7, 46, 7));
        BrPixelmapLine(pMap, 0, border_height + 1, 0, pMap->height - (border_height + 1), RGB565_TO_BACKSCREEN_COLOUR(7, 46, 7));
        BrPixelmapLine(pMap, 4, border_height + 1, 4, pMap->height - (border_height + 1), RGB565_TO_BACKSCREEN_COLOUR(7, 46, 7));
        BrPixelmapLine(pMap, 0, half_height, 4, half_height, RGB565_TO_BACKSCREEN_COLOUR(31, 62, 31));

        BrPixelmapPixelSet(pMap, 0, border_height, RGB565_TO_BACKSCREEN_COLOUR(6, 42, 6));
        BrPixelmapPixelSet(pMap, 4, border_height, RGB565_TO_BACKSCREEN_COLOUR(6, 42, 6));
        BrPixelmapPixelSet(pMap, 0, pMap->height - border_height, RGB565_TO_BACKSCREEN_COLOUR(6, 42, 6));
        BrPixelmapPixelSet(pMap, 4, pMap->height - border_height, RGB565_TO_BACKSCREEN_COLOUR(6, 42, 6));

        delta_height = gPlayer_car_master_actor->t.t.translate.t.v[1] - gTarget_lock_car_2->pos.v[1];
        if (fabsf(delta_height) > 14.9999997f / WORLD_SCALE) {
            delta_height = (float)sign((int)delta_height) * 14.9999997f / WORLD_SCALE;
        }
        ym = half_height;
        if (fabsf(delta_height * 0.46f) >= 0.05f) {
            ym = (int)((float)(half_height - border_height) * delta_height * 0.46f + (float)half_height);
        }
        yt = border_height + 1;
        if (ym > border_height) {
            yt = ym;
            if (ym >= pMap->height - border_height) {
                yt = pMap->height - border_height - 1;
            }
        }
        if (yt < half_height) {
            BrPixelmapLine(pMap, 1, yt, 1, half_height - 1, RGB565_TO_BACKSCREEN_COLOUR(0, 38, 31));
            BrPixelmapLine(pMap, 2, yt, 2, half_height - 1, RGB565_TO_BACKSCREEN_COLOUR(6, 0, 31));
            BrPixelmapLine(pMap, 3, yt, 3, half_height - 1, 0x15);
        } else if (yt > half_height) {
            BrPixelmapLine(pMap, 1, half_height + 1, 1, yt, RGB565_TO_BACKSCREEN_COLOUR(0, 38, 31));
            BrPixelmapLine(pMap, 2, half_height + 1, 2, yt, RGB565_TO_BACKSCREEN_COLOUR(6, 0, 31));
            BrPixelmapLine(pMap, 3, half_height + 1, 3, yt, 0x15);
        }
    }
}

#ifndef CARPOCALYPSE2_MATCHING
/* The part of MapOverlay that only draws into gMap_overlay (main memory): no device pixelmap, no GL. */
static void PrepareMapImage(void) {
    br_matrix23 mat23;

    BrMatrix34ApplyP(&gOrigin_map, &gPlayer_car_master_actor->t.t.translate.t,  &gCurrent_race.map_transformation);
    gOrigin_headup_map.v[0] = gOrigin_map.v[0] - (float)(gINT_0074ab94 / 2);
    gOrigin_headup_map.v[1] = gOrigin_map.v[1] - (float)(gINT_0074abec / 2);
    gINT_0068c878 = (int)(gOrigin_headup_map.v[0] + .5);
    gINT_0068c874 = (int)(gOrigin_headup_map.v[1] + .5);
    if (gINT_0068c878 < 0 || gINT_0068c874 < 0
            || gINT_0068c878 > gCurrent_race.map_image->width
            || gINT_0068c874 > gCurrent_race.map_image->height) {
        BrPixelmapFill(gMap_overlay, 0);
    }
    if (gINT_0074ab94 > gINT_0074abec) {
        gINT_0068c858 = (gINT_0074ab94 - gINT_0074abec) / 2;
        gINT_0068d890 = 0;
        BrPixelmapRectangleCopy(gMap_overlay,
            0, 0,
            gCurrent_race.map_image,
            gINT_0068c878, gINT_0068c874 - gINT_0068c858,
            gINT_0074ab94, gINT_0074ab94);
    } else {
        gINT_0068c858 = 0;
        gINT_0068d890 = (gINT_0074abec - gINT_0074ab94) / 2;
        BrPixelmapRectangleCopy(gMap_overlay,
            0, 0,
            gCurrent_race.map_image,
            gINT_0068c878 - gINT_0068d890, gINT_0068c874,
            gINT_0074abec, gINT_0074abec);
    }
    gCurrent_race.map_transformation.m[3][0] -= gOrigin_headup_map.v[0] - (float)gINT_0068d890;
    gCurrent_race.map_transformation.m[3][1] -= gOrigin_headup_map.v[1] - (float)gINT_0068c858;
    BrMatrix34Mul(&gCar_in_map_space,
        &gProgram_state.current_car.car_master_actor->t.t.mat,
        &gCurrent_race.map_transformation);
    mat23.m[0][0] = gCar_in_map_space.m[0][0];
    mat23.m[0][1] = gCar_in_map_space.m[0][1];
    mat23.m[1][0] = gCar_in_map_space.m[2][0];
    mat23.m[1][1] = gCar_in_map_space.m[2][1];
    mat23.m[2][0] = 0.f;
    mat23.m[2][1] = 0.f;
    BrMatrix23LPNormalise(&gMatrix23_0068c880, &mat23);
    DoMapOverlays(gMap_overlay);
    gCurrent_race.map_transformation.m[3][0] += gOrigin_headup_map.v[0] - (float)gINT_0068d890;
    gCurrent_race.map_transformation.m[3][1] += gOrigin_headup_map.v[1] - (float)gINT_0068c858;
}
#ifdef __vita__
static int map_prepared;
static int map_wide = -1; /* the layout gHeadup_map_* are set for */
static struct { int x, y, w, h; } map_original;
/* The head-up map's place and size for the coming HUD: in the wide layout (vita_widehud.h) it is drawn into an
 * image of its own, from its top left corner on. */
static void C2WideMapLayout(void) {
    const int wide = C2WideHUDNow();
    if (wide == map_wide || (map_wide < 0 && !wide)) {
        return;
    }
    if (wide) {
        map_original.x = gHeadup_map_x;
        map_original.y = gHeadup_map_y;
        map_original.w = gHeadup_map_w;
        map_original.h = gHeadup_map_h;
    }
    map_wide = wide;
    gHeadup_map_x_float = (float)(wide ? 0 : map_original.x);
    gHeadup_map_y_float = (float)(wide ? 0 : map_original.y);
    gHeadup_map_w_float = (float)(wide ? C2_WIDEMAP_SIZE : map_original.w);
    gHeadup_map_h_float = (float)(wide ? C2_WIDEMAP_SIZE : map_original.h);
    if (gMap_overlay != NULL) {
        BrPixelmapFree(gMap_overlay);
        gMap_overlay = NULL;
    }
    C2WideMapOn = wide;
    InitMap();
}
/* The rotated map, with nothing below it: it overwrites its rectangle of the back screen. */
static struct {
    tU16* pixels;
    int size, w, h, ready;
} map_rotated;

/* The parts of the HUD that only compute and draw into images in main memory (damage, dial, head-up map), done by
 * the third core while the second one still draws the last frame and the main thread waits for it, or goes on. */
static struct {
    int job, map_job, pending, map_pending;
    int instruments, map;
    tU32 time;
    int instruments_done;
} hud_ahead;
static void HUDAheadJob(void) {
    C2VitaPrepareDamageHUD(hud_ahead.time);
    if (hud_ahead.instruments) {
        DoInstruments(hud_ahead.time);
        C2VitaHUDPrepareMap(gCurrent_rev);
    }
}
static void HUDAheadMapJob(void) {
    {
        PrepareMapImage();
        if (map_rotated.w > 0) {
            br_pixelmap image;
            memset(&image, 0, sizeof(image));
            image.type = gBack_screen->type;
            image.pixels = map_rotated.pixels;
            image.row_bytes = (br_int_16)(map_rotated.w * 2);
            image.width = (br_uint_16)map_rotated.w;
            image.height = (br_uint_16)map_rotated.h;
            DRPixelmapRotatedAndFeatheredCopy(&gMatrix23_0068c880, &image, 0, 0, gMap_overlay,
                gINT_0068d890 + gINT_0074ab8c, gINT_0068c858 + gINT_0074ab88,
                gHeadup_map_w, gHeadup_map_h, gMap_trans);
        }
    }
}
/* When the game logic has moved everything; gMap_view != 2. Only for the HUD that is drawn next. */
void C2VitaHUDAheadStart(tU32 pThe_time) {
    const int cockpit = gProgram_state.cockpit_on;
    C2VitaHUDAheadWait();
    C2VitaHUDAheadMapWait();
    hud_ahead.time = pThe_time;
    C2WideMapLayout();
    hud_ahead.instruments_done = map_prepared = map_rotated.ready = map_rotated.w = 0;
    /* only the dial with its digits is an image: a needle or texts go to the screen */
    hud_ahead.instruments = gCar_to_view != NULL && gHeadup_detail_level != 0 && gHeadup_detail_level != 3
        && (gCar_to_view->driver <= 5 || gProgram_state.current_car.speedo_radius_2[cockpit] < 0);
    hud_ahead.map = gCurrent_race.map_image != NULL && gMap_view == 1 && !gPed_676914 && gNet_mode == eNet_mode_none;
    if (hud_ahead.map && gMini_map_visible && gMap_overlay != NULL && gBack_screen->type != BR_PMT_INDEX_8) {
        int w = gHeadup_map_w / 2 * 2, h = gHeadup_map_h / 2 * 2;
        if (w > 0 && h > 0 && w * h > map_rotated.size) {
            free(map_rotated.pixels);
            map_rotated.pixels = malloc(w * h * sizeof(tU16));
            map_rotated.size = map_rotated.pixels != NULL ? w * h : 0;
        }
        if (w > 0 && h > 0 && w * h <= map_rotated.size) {
            map_rotated.w = w;
            map_rotated.h = h;
        }
    }
    hud_ahead.job = C2VitaHelperRun(HUDAheadJob);
    if (hud_ahead.job == 0) {
        HUDAheadJob();
    }
    hud_ahead.pending = 1;
    if (hud_ahead.map) {
        hud_ahead.map_job = C2VitaHelperRun(HUDAheadMapJob);
        if (hud_ahead.map_job == 0) {
            HUDAheadMapJob();
        }
        hud_ahead.map_pending = 1;
    }
}
/* The images of the coming HUD are being made, or are ready. */
int C2VitaHUDAheadPending(void) {
    return hud_ahead.pending;
}
/* For the damage image and the dial. */
void C2VitaHUDAheadWait(void) {
    if (hud_ahead.pending) {
        C2VitaHelperWait(hud_ahead.job);
        hud_ahead.pending = 0;
        hud_ahead.instruments_done = hud_ahead.instruments;
    }
}
/* For the head-up map. */
void C2VitaHUDAheadMapWait(void) {
    if (hud_ahead.map_pending) {
        C2VitaHelperWait(hud_ahead.map_job);
        hud_ahead.map_pending = 0;
        map_prepared = 1;
        map_rotated.ready = map_rotated.w > 0;
    }
}
int C2VitaHUDInstrumentsDone(void) {
    int done = hud_ahead.instruments_done;
    hud_ahead.instruments_done = 0;
    return done;
}
#endif
#endif
// FUNCTION: CARMA2_HW 0x004950b0
void C2_HOOK_FASTCALL MapOverlay(void) {
#ifdef CARPOCALYPSE2_MATCHING
    tU32 the_time;
    br_uint_16 original_base_x;
    br_matrix23 mat23;
    br_vector3 player_pos;

    BrMatrix34ApplyP(&gOrigin_map, &gPlayer_car_master_actor->t.t.translate.t,  &gCurrent_race.map_transformation);
    gOrigin_headup_map.v[0] = gOrigin_map.v[0] - (float)(gINT_0074ab94 / 2);
    gOrigin_headup_map.v[1] = gOrigin_map.v[1] - (float)(gINT_0074abec / 2);
    gINT_0068c878 = (int)(gOrigin_headup_map.v[0] + .5);
    gINT_0068c874 = (int)(gOrigin_headup_map.v[1] + .5);
    if (gINT_0068c878 < 0 || gINT_0068c874 < 0
            || gINT_0068c878 > gCurrent_race.map_image->width
            || gINT_0068c874 > gCurrent_race.map_image->height) {
        BrPixelmapFill(gMap_overlay, 0);
    }
    if (gINT_0074ab94 > gINT_0074abec) {
        gINT_0068c858 = (gINT_0074ab94 - gINT_0074abec) / 2;
        gINT_0068d890 = 0;
        BrPixelmapRectangleCopy(gMap_overlay,
            0, 0,
            gCurrent_race.map_image,
            gINT_0068c878, gINT_0068c874 - gINT_0068c858,
            gINT_0074ab94, gINT_0074ab94);
    } else {
        gINT_0068c858 = 0;
        gINT_0068d890 = (gINT_0074abec - gINT_0074ab94) / 2;
        BrPixelmapRectangleCopy(gMap_overlay,
            0, 0,
            gCurrent_race.map_image,
            gINT_0068c878 - gINT_0068d890, gINT_0068c874,
            gINT_0074abec, gINT_0074abec);
    }
    gCurrent_race.map_transformation.m[3][0] -= gOrigin_headup_map.v[0] - (float)gINT_0068d890;
    gCurrent_race.map_transformation.m[3][1] -= gOrigin_headup_map.v[1] - (float)gINT_0068c858;
    BrMatrix34Mul(&gCar_in_map_space,
        &gProgram_state.current_car.car_master_actor->t.t.mat,
        &gCurrent_race.map_transformation);
    mat23.m[0][0] = gCar_in_map_space.m[0][0];
    mat23.m[0][1] = gCar_in_map_space.m[0][1];
    mat23.m[1][0] = gCar_in_map_space.m[2][0];
    mat23.m[1][1] = gCar_in_map_space.m[2][1];
    mat23.m[2][0] = 0.f;
    mat23.m[2][1] = 0.f;
    BrMatrix23LPNormalise(&gMatrix23_0068c880, &mat23);
    DoMapOverlays(gMap_overlay);
    gCurrent_race.map_transformation.m[3][0] += gOrigin_headup_map.v[0] - (float)gINT_0068d890;
    gCurrent_race.map_transformation.m[3][1] += gOrigin_headup_map.v[1] - (float)gINT_0068c858;
    the_time = PDGetTotalTime();
    PossibleLock(1);
    if (gMini_map_visible && gMap_overlay != NULL) {
        DRPixelmapRotatedAndFeatheredCopy(&gMatrix23_0068c880,
            gBack_screen,
            gHeadup_map_x + 8, gHeadup_map_y,
            gMap_overlay,
            gINT_0068d890 + gINT_0074ab8c, gINT_0068c858 + gINT_0074ab88,
            gHeadup_map_w, gHeadup_map_h,
            gMap_trans);
    }
    InitMap();

    original_base_x = gMini_map->base_x;
    gMini_map->base_x = gMini_map->base_x / 2;
    DoDirectionFinderStuff(gMini_map);
    gMini_map->base_x = original_base_x;
    if (gMini_map_visible) {
        if (gCurrent_race.race_spec->race_type == kRaceType_Carma1
                || gCurrent_race.race_spec->race_type == kRaceType_Checkpoints) {

            DoSomeThingsToCheckpoints(gMini_map, the_time, DrawOffsetCheckpoint, 1);
        }
        if (gMini_map->type == BR_PMT_INDEX_8) {
            gMini_map->base_x = 0;
        } else {
            gMini_map->base_x /= 2;
        }
        player_pos.v[0] = (float)(gHeadup_map_w / 2 + gHeadup_map_x + 8);
        player_pos.v[1] = (float)(gHeadup_map_h / 2 + gHeadup_map_y);
        player_pos.v[2] = gMini_map_arrow_z;
        DrawArrow(gBack_screen, 0, &player_pos, CarArrowColour(&gProgram_state.current_car, eVehicle_self));
    }
    DoNearestOpponentRelativeheightMarkerStuff(gMini_map);
    gMini_map->base_x = original_base_x;
    PossibleUnlock(1);
    if (gHeadup_detail_level > 2) {
        DoOpponentStatusHeadup();
    }
#else
    tU32 the_time;
    br_uint_16 original_base_x;
    br_vector3 player_pos;
    br_pixelmap* screen = gBack_screen;

#ifdef __vita__
    C2VitaHUDAheadMapWait();
    if (map_wide != C2WideHUD && !(map_wide < 0 && !C2WideHUD)) {
        C2WideMapLayout();
        map_prepared = map_rotated.ready = 0;
    }
    if (C2WideHUD) {
        screen = C2WideMapImage();
    }
    if (map_prepared) {
        map_prepared = 0;
    } else
#endif
    PrepareMapImage();
    the_time = PDGetTotalTime();
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    {
        /* port: everything below writes around the head-up map (rotated map, its marker bar,
         * arrow and markers through gMini_map): the GL driver flushes only that part of the 2D
         * overlay (backbuf.c), with a margin */
        extern void C2GLOverlayHint(int x, int y, int w, int h);
        if (!C2WideHUD)
        C2GLOverlayHint(gHeadup_map_x - 32, gHeadup_map_y - 32, gHeadup_map_w + 8 + 64, gHeadup_map_h + 64);
    }
#endif
#ifdef __vita__
    if (!C2WideHUD)
#endif
    PossibleLock(1);
#ifdef __vita__
    C2VitaPhasePush(C2VP_M_ROTATE);
#endif
    if (gMini_map_visible && gMap_overlay != NULL) {
#ifdef __vita__
        if (map_rotated.ready) {
            int y;
            map_rotated.ready = 0;
            for (y = 0; y < map_rotated.h; y++) {
                memcpy((tU8*)screen->pixels + (gHeadup_map_y + y) * screen->row_bytes + (gHeadup_map_x + 8) * 2,
                    map_rotated.pixels + y * map_rotated.w, map_rotated.w * sizeof(tU16));
            }
        } else
#endif
        DRPixelmapRotatedAndFeatheredCopy(&gMatrix23_0068c880,
            screen,
            gHeadup_map_x + 8, gHeadup_map_y,
            gMap_overlay,
            gINT_0068d890 + gINT_0074ab8c, gINT_0068c858 + gINT_0074ab88,
            gHeadup_map_w, gHeadup_map_h,
            gMap_trans);
    }
#ifdef __vita__
    C2VitaPhasePop();
#endif
#ifdef __vita__
    C2VitaPhasePush(C2VP_M_MARKERS);
#endif
    InitMap();

    original_base_x = gMini_map->base_x;
    gMini_map->base_x = gMini_map->base_x / 2;
    DoDirectionFinderStuff(gMini_map);
    gMini_map->base_x = original_base_x;
    if (gMini_map_visible) {
        if (gCurrent_race.race_spec->race_type == kRaceType_Carma1
                || gCurrent_race.race_spec->race_type == kRaceType_Checkpoints) {

            DoSomeThingsToCheckpoints(gMini_map, the_time, DrawOffsetCheckpoint, 1);
        }
        if (gMini_map->type == BR_PMT_INDEX_8) {
            gMini_map->base_x = 0;
        } else {
            gMini_map->base_x /= 2;
        }
        player_pos.v[0] = (float)(gHeadup_map_w / 2 + gHeadup_map_x + 8);
        player_pos.v[1] = (float)(gHeadup_map_h / 2 + gHeadup_map_y);
        player_pos.v[2] = gMini_map_arrow_z;
        DrawArrow(screen, 0, &player_pos, CarArrowColour(&gProgram_state.current_car, eVehicle_self));
    }
    DoNearestOpponentRelativeheightMarkerStuff(gMini_map);
    gMini_map->base_x = original_base_x;
#ifdef __vita__
    if (C2WideHUD) {
        if (gMini_map_visible) {
            C2WideMapDraw();
        }
    } else
#endif
    PossibleUnlock(1);
#if defined(__vita__) && !defined(CARPOCALYPSE2_MATCHING)
    {
        extern void C2GLOverlayHint(int x, int y, int w, int h);
        C2GLOverlayHint(0, 0, 0, 0);
    }
#endif
#ifdef __vita__
    C2VitaPhasePop();
#endif
#ifdef __vita__
    C2VitaPhasePush(C2VP_M_STATUS);
#endif
    if (gHeadup_detail_level > 2) {
        DoOpponentStatusHeadup();
    }
#ifdef __vita__
    C2VitaPhasePop();
#endif
#endif
}

void C2_HOOK_FASTCALL FinishMap(void) {

    gBack_screen->origin_x = gBack_original_origin_x;
    gBack_screen->origin_y = gBack_original_origin_y;
    gBack_screen->base_x = gBack_original_base_x;
    gBack_screen->base_y = gBack_original_base_y;
}

// FUNCTION: CARMA2_HW 0x00496d80
void C2_HOOK_FASTCALL MapStuffAfterRender(void) {
    if (gCurrent_race.map_image == NULL) {
        return;
    }
    if (gMap_view == 2) {
        BrVector2Set(&gOrigin_headup_map, 0.f, 0.f);
        DoMapOverlays(gBack_screen);
        FinishMap();
    }
    else if (gMap_view == 1) {
      if (!gPed_676914
                && !(gNet_mode != eNet_mode_none && gCurrent_net_game->type == eNet_game_type_foxy && gThis_net_player_index == gIt_or_fox)) {

            MapOverlay();
        }
    }
}
void C2_HOOK_FASTCALL LoadHeadupMessageFile(void) {
    FILE* f;
    tPath_name path;
    int i;
    int count;

    PathCat(path, gApplication_path, "SCROLLERS.TXT");
    f = DRfopen(path, "rt");
    if (f == NULL) {
        BrFailure("Couldn't open ", path);
    }
    /*
     * # of Headup scrolly messages
     * Format:  Font index, Message string
     * N.B use underscore "_" where you want a space in the string
     **/
    count = GetAnInt(f);

    C2_HOOK_BUG_ON(sizeof(tHud_message) != 0x88);
    C2_HOOK_BUG_ON(CARPOCALYPSE2_ASIZE(gHud_messages) != 46);

    if (count > CARPOCALYPSE2_ASIZE(gHud_messages)) {
        BrFailure("Error - Too many Headup messages ", path);
    }
    for (i = 0; i < count; i++) {
        char s[256];
        char *str;
        tHud_message *hud_message;
        int len;
        int j;

        hud_message = &gHud_messages[i];
        GetALineAndDontArgue(f, s);

        str = strtok(s, "\t ,/");
        sscanf(str, "%d", &hud_message->font1);

        str = strtok(NULL, "\t ,/");
        sscanf(str, "%d", &hud_message->font2);

        str = strtok(NULL, "\t ,/");
        strcpy(hud_message->message, str);

        len = strlen(hud_message->message);
        for (j = 0; j < len; j++) {
            if (hud_message->message[j] == '_') {
                hud_message->message[j] = ' ';
            }
        }
    }
    PFfclose(f);
}

// FUNCTION: CARMA2_HW 0x00449070
void C2_HOOK_FASTCALL TimerStringGlobalTimer(char* pStr, undefined4 pArg3) {

    TimerString(gTimer, pStr, pArg3, 0, 0);
}

#ifdef __vita__
static void C2VitaResetHUDCache(void) {
    int i;
    for (i = 0; i < 3; ++i) {
        gPrev_ps_apo_levels[i] = gPrev_ps_drawn_levels[i] = -1;
        gPS_apo_level_changed[i] = 1;
    }
    C2VitaHUDReset();
}
#endif

// FUNCTION: CARMA2_HW 0x00449090
void C2_HOOK_FASTCALL InitHeadups(void) {
#ifdef CARPOCALYPSE2_MATCHING
    int i;

    C2_HOOK_BUG_ON(CARPOCALYPSE2_ASIZE(gHeadups) != 37);
    for (i = 0; i < (int)CARPOCALYPSE2_ASIZE(gHeadups); i++) {
        gHeadups[i].type = eHeadup_unused;
    }

    gBR_fonts[0] = BrFontProp4x6;
    gBR_fonts[1] = BrFontProp7x9;
    gBR_fonts[2] = gFont_7;
    gBR_fonts[3] = gHeadup_font;
    gRevs[ 0] = LoadPixelmap("rev1.tif");
    gRevs[ 1] = LoadPixelmap("rev2.tif");
    gRevs[ 2] = LoadPixelmap("rev3.tif");
    gRevs[ 3] = LoadPixelmap("rev4.tif");
    gRevs[ 4] = LoadPixelmap("rev5.tif");
    gRevs[ 5] = LoadPixelmap("rev6.tif");
    gRevs[ 6] = LoadPixelmap("rev7.tif");
    gRevs[ 7] = LoadPixelmap("rev8.tif");
    gRevs[ 8] = LoadPixelmap("rev9.tif");
    gRevs[ 9] = LoadPixelmap("rev10.tif");
    gRevs[10] = LoadPixelmap("rev11.tif");
    gRevs[11] = LoadPixelmap("rev12.tif");
    gRevs[12] = LoadPixelmap("rev13.tif");
    gPowerbar = LoadPixelmap("powerbar.tif");

    gArmour_colour_map = BrPixelmapAllocate(BR_PMT_RGBA_4444,
        gPowerbar->width, gPowerbar->height,
        NULL, 0);
    gArmour_colour_map->identifier = BrResStrDup(gArmour_colour_map, "Armour_area");
    BrMapAdd(gArmour_colour_map);

    gPower_colour_map = LoadPixelmap("powerbar.tif");
    BrMapAdd(gPower_colour_map);

    gOffensive_colour_map = LoadPixelmap("powerbar.tif");
    BrMapAdd(gOffensive_colour_map);

    gIcon_test = LoadPixelmap("icontest.tif");

    gCurrent_rev = gRevs[0];
    BrMapAdd(gRevs[0]);

    gHud_curve1 = LoadPixelmap("hudcurve1.tif");
    BrMapAdd(gHud_curve1);
    gHud_curve2 = LoadPixelmap("hudcurve2.tif");
    BrMapAdd(gHud_curve2);
    gHud_curve3 = LoadPixelmap("hudcurve3.tif");
    BrMapAdd(gHud_curve3);

    gGrey_top5 = LoadPixelmap("greytop5.tif");
    gDamage_hud = BrPixelmapAllocate(BR_PMT_RGBA_4444,
        gGrey_top5->width, gGrey_top5->height,
        NULL, 0);
    BrMapAdd(gDamage_hud);
    BrMapUpdate(gDamage_hud, BR_MAPU_ALL);

    gStatbarHUD5_material->colour_map = gDamage_hud;
    BrMaterialUpdate(gStatbarHUD5_material, BR_MATU_COLOURMAP);

    gTimer_lhs = LoadPixelmap("timerlhs.tif");
    BrMapAdd(gTimer_lhs);
    gTimerLeftHUD_material->colour_map = gTimer_lhs;
    BrMaterialUpdate(gTimerLeftHUD_material, BR_MATU_COLOURMAP);
    gTimerLeftHUD_model->vertices[1].p.v[0] = (float)gTimerLeftHUD_dim_x;
    gTimerLeftHUD_model->vertices[0].p.v[0] = gTimerLeftHUD_model->vertices[1].p.v[0];
    gTimerLeftHUD_model->vertices[3].p.v[1] = -(float)gTimerLeftHUD_dim_y;
    gTimerLeftHUD_model->vertices[0].p.v[1] = gTimerLeftHUD_model->vertices[3].p.v[1];
    gTimerLeftHUD_model->vertices[3].p.v[0] = (float)gTimerLeftHUD_dim_w + gTimerLeftHUD_model->vertices[1].p.v[0];
    gTimerLeftHUD_model->vertices[2].p.v[0] = gTimerLeftHUD_model->vertices[3].p.v[0];
    gTimerLeftHUD_model->vertices[2].p.v[1] = gTimerLeftHUD_model->vertices[3].p.v[1] - (float)gTimerLeftHUD_dim_h;
    gTimerLeftHUD_model->vertices[1].p.v[1] = gTimerLeftHUD_model->vertices[2].p.v[1];
    BrModelUpdate(gTimerLeftHUD_model, BR_MODU_VERTEX_POSITIONS);

    gHud_timer_rhs = LoadPixelmap("timerrhs.tif");
    BrMapAdd(gHud_timer_rhs);
    gTimerRightHUD_material->colour_map = gHud_timer_rhs;
    BrMaterialUpdate(gTimerRightHUD_material, BR_MATU_COLOURMAP);

    gTimerRightHUD_model->vertices[1].p.v[0] = (float)gTimerRightHUD_dim_x;
    gTimerRightHUD_model->vertices[0].p.v[0] = gTimerRightHUD_model->vertices[1].p.v[0];
    gTimerRightHUD_model->vertices[3].p.v[1] = -(float)gTimerRightHUD_dim_y;
    gTimerRightHUD_model->vertices[0].p.v[1] = gTimerRightHUD_model->vertices[3].p.v[1];
    gTimerRightHUD_model->vertices[3].p.v[0] = (float)gTimerRightHUD_dim_w + gTimerRightHUD_model->vertices[1].p.v[0];
    gTimerRightHUD_model->vertices[2].p.v[0] = gTimerRightHUD_model->vertices[3].p.v[0];
    gTimerRightHUD_model->vertices[2].p.v[1] = gTimerRightHUD_model->vertices[3].p.v[1] - (float)gTimerRightHUD_dim_h;
    gTimerRightHUD_model->vertices[1].p.v[1] = gTimerRightHUD_model->vertices[2].p.v[1];
    BrModelUpdate(gTimerRightHUD_model, BR_MODU_VERTEX_POSITIONS);

    gIcon_armour = LoadPixelmap("iconarmour.tif");
    gIcon_power = LoadPixelmap("iconpower.tif");
    gIcon_offense = LoadPixelmap("iconoffense.tif");
    gIcon_greyBloc1 = LoadPixelmap("greybloc1.tif");
    gIcon_litBloc1 = LoadPixelmap("litbloc1.tif");
    gIcon_grnBlock1 = LoadPixelmap("grnblock1.tif");

    {
        FILE* f;
        tPath_name path;
        int i;
        int count;

        PathCat(path, gApplication_path, "SCROLLERS.TXT");
        f = DRfopen(path, "rt");
        if (f == NULL) {
            BrFailure("Couldn't open ", path);
        }
        /*
         * # of Headup scrolly messages
         * Format:  Font index, Message string
         * N.B use underscore "_" where you want a space in the string
         **/
        count = GetAnInt(f);

        C2_HOOK_BUG_ON(sizeof(tHud_message) != 0x88);
        C2_HOOK_BUG_ON(CARPOCALYPSE2_ASIZE(gHud_messages) != 46);

        if (count > (int)CARPOCALYPSE2_ASIZE(gHud_messages)) {
            BrFailure("Error - Too many Headup messages ", path);
        }
        for (i = 0; i < count; i++) {
            char s[256];
            char *str;
            tHud_message *hud_message;
            int len;
            int j;

            hud_message = &gHud_messages[i];
            GetALineAndDontArgue(f, s);

            str = strtok(s, "\t ,/");
            sscanf(str, "%d", &hud_message->font1);

            str = strtok(NULL, "\t ,/");
            sscanf(str, "%d", &hud_message->font2);

            str = strtok(NULL, "\t ,/");
            strcpy(hud_message->message, str);

            len = strlen(hud_message->message);
            for (j = 0; j < len; j++) {
                if (hud_message->message[j] == '_') {
                    hud_message->message[j] = ' ';
                }
            }
        }
        PFfclose(f);
    }
#else
    int i;

    C2_HOOK_BUG_ON(CARPOCALYPSE2_ASIZE(gHeadups) != 37);
    for (i = 0; i < CARPOCALYPSE2_ASIZE(gHeadups); i++) {
        gHeadups[i].type = eHeadup_unused;
    }

    gBR_fonts[0] = BrFontProp4x6;
    gBR_fonts[1] = BrFontProp7x9;
    gBR_fonts[2] = gFont_7;
    gBR_fonts[3] = gHeadup_font;
    gRevs[ 0] = LoadPixelmap("rev1.tif");
    gRevs[ 1] = LoadPixelmap("rev2.tif");
    gRevs[ 2] = LoadPixelmap("rev3.tif");
    gRevs[ 3] = LoadPixelmap("rev4.tif");
    gRevs[ 4] = LoadPixelmap("rev5.tif");
    gRevs[ 5] = LoadPixelmap("rev6.tif");
    gRevs[ 6] = LoadPixelmap("rev7.tif");
    gRevs[ 7] = LoadPixelmap("rev8.tif");
    gRevs[ 8] = LoadPixelmap("rev9.tif");
    gRevs[ 9] = LoadPixelmap("rev10.tif");
    gRevs[10] = LoadPixelmap("rev11.tif");
    gRevs[11] = LoadPixelmap("rev12.tif");
    gRevs[12] = LoadPixelmap("rev13.tif");
    gPowerbar = LoadPixelmap("powerbar.tif");

    gArmour_colour_map = BrPixelmapAllocate(BR_PMT_RGBA_4444,
        gPowerbar->width, gPowerbar->height,
        NULL, 0);
    gArmour_colour_map->identifier = BrResStrDup(gArmour_colour_map, "Armour_area");
    BrMapAdd(gArmour_colour_map);

    gPower_colour_map = LoadPixelmap("powerbar.tif");
    BrMapAdd(gPower_colour_map);

    gOffensive_colour_map = LoadPixelmap("powerbar.tif");
    BrMapAdd(gOffensive_colour_map);
#ifdef __vita__
    C2VitaResetHUDCache();
#endif

    gIcon_test = LoadPixelmap("icontest.tif");

    gCurrent_rev = gRevs[0];
    BrMapAdd(gRevs[0]);

    gHud_curve1 = LoadPixelmap("hudcurve1.tif");
    BrMapAdd(gHud_curve1);
    gHud_curve2 = LoadPixelmap("hudcurve2.tif");
    BrMapAdd(gHud_curve2);
    gHud_curve3 = LoadPixelmap("hudcurve3.tif");
    BrMapAdd(gHud_curve3);

    gGrey_top5 = LoadPixelmap("greytop5.tif");
    gDamage_hud = BrPixelmapAllocate(BR_PMT_RGBA_4444,
        gGrey_top5->width, gGrey_top5->height,
        NULL, 0);
    BrMapAdd(gDamage_hud);
    BrMapUpdate(gDamage_hud, BR_MAPU_ALL);

    gStatbarHUD5_material->colour_map = gDamage_hud;
    BrMaterialUpdate(gStatbarHUD5_material, BR_MATU_COLOURMAP);

    gTimer_lhs = LoadPixelmap("timerlhs.tif");
    BrMapAdd(gTimer_lhs);
    gTimerLeftHUD_material->colour_map = gTimer_lhs;
    BrMaterialUpdate(gTimerLeftHUD_material, BR_MATU_COLOURMAP);
    gTimerLeftHUD_model->vertices[1].p.v[0] = (float)gTimerLeftHUD_dim_x;
    gTimerLeftHUD_model->vertices[0].p.v[0] = gTimerLeftHUD_model->vertices[1].p.v[0];
    gTimerLeftHUD_model->vertices[3].p.v[1] = (float)-gTimerLeftHUD_dim_y;
    gTimerLeftHUD_model->vertices[0].p.v[1] = gTimerLeftHUD_model->vertices[3].p.v[1];
    gTimerLeftHUD_model->vertices[3].p.v[0] = (float)gTimerLeftHUD_dim_w + gTimerLeftHUD_model->vertices[1].p.v[0];
    gTimerLeftHUD_model->vertices[2].p.v[0] = gTimerLeftHUD_model->vertices[3].p.v[0];
    gTimerLeftHUD_model->vertices[2].p.v[1] = gTimerLeftHUD_model->vertices[3].p.v[1] - (float)gTimerLeftHUD_dim_h;
    gTimerLeftHUD_model->vertices[1].p.v[1] = gTimerLeftHUD_model->vertices[2].p.v[1];
    BrModelUpdate(gTimerLeftHUD_model, BR_MODU_VERTEX_POSITIONS);

    gHud_timer_rhs = LoadPixelmap("timerrhs.tif");
    BrMapAdd(gHud_timer_rhs);
    gTimerRightHUD_material->colour_map = gHud_timer_rhs;
    BrMaterialUpdate(gTimerRightHUD_material, BR_MATU_COLOURMAP);

    gTimerRightHUD_model->vertices[1].p.v[0] = (float)gTimerRightHUD_dim_x;
    gTimerRightHUD_model->vertices[0].p.v[0] = gTimerRightHUD_model->vertices[1].p.v[0];
    gTimerRightHUD_model->vertices[3].p.v[1] = (float)-gTimerRightHUD_dim_y;
    gTimerRightHUD_model->vertices[0].p.v[1] = gTimerRightHUD_model->vertices[3].p.v[1];
    gTimerRightHUD_model->vertices[3].p.v[0] = (float)gTimerRightHUD_dim_w + gTimerRightHUD_model->vertices[1].p.v[0];
    gTimerRightHUD_model->vertices[2].p.v[0] = gTimerRightHUD_model->vertices[3].p.v[0];
    gTimerRightHUD_model->vertices[2].p.v[1] = gTimerRightHUD_model->vertices[3].p.v[1] - (float)gTimerRightHUD_dim_h;
    gTimerRightHUD_model->vertices[1].p.v[1] = gTimerRightHUD_model->vertices[2].p.v[1];
    BrModelUpdate(gTimerRightHUD_model, BR_MODU_VERTEX_POSITIONS);

    gIcon_armour = LoadPixelmap("iconarmour.tif");
    gIcon_power = LoadPixelmap("iconpower.tif");
    gIcon_offense = LoadPixelmap("iconoffense.tif");
    gIcon_greyBloc1 = LoadPixelmap("greybloc1.tif");
    gIcon_litBloc1 = LoadPixelmap("litbloc1.tif");
    gIcon_grnBlock1 = LoadPixelmap("grnblock1.tif");

    LoadHeadupMessageFile();
#endif
}

// FUNCTION: CARMA2_HW 0x00449630
void C2_HOOK_FASTCALL ClearHeadup(int pIndex) {

    gHeadups[pIndex].type = eHeadup_unused;
}

// FUNCTION: CARMA2_HW 0x00449650
void C2_HOOK_FASTCALL ClearHeadupSlot(int pSlot_index) {
    int i;
    tHeadup* the_headup;

    the_headup = gHeadups;
    for (i = 0; i < (int)CARPOCALYPSE2_ASIZE(gHeadups); i++, the_headup++) {
        if (the_headup->type != eHeadup_unused && the_headup->slot_index == pSlot_index) {
            ClearHeadup(i);
            return;
        }
    }
}

// FUNCTION: CARMA2_HW 0x00449690
void C2_HOOK_FASTCALL ClearHeadups(void) {
    int i;

    for (i = 0; i < (int)CARPOCALYPSE2_ASIZE(gHeadups); i++) {
        if (gHeadups[i].type != eHeadup_unused) {
            ClearHeadup(i);
        }
    }
    gLast_fancy_index = -1;
    gLast_credit_headup__displays = -1;
    gLast_time_credit_headup = -1;
    gLast_earn_time = 0;
    for (i = 0; i < (int)CARPOCALYPSE2_ASIZE(gOld_times); i++) {
        gOld_times[i] = 0;
    }
    gLast_fancy_time = 0;
    gLast_time_earn_time = 0;
    gQueued_headup_count = 0;
    gLast_centre_headup = 0;
}

// FUNCTION: CARMA2_HW 0x00449fa0
int C2_HOOK_FASTCALL FindAHeadupHoleWoofBarkSoundsABitRude(int pSlot_index) {
    int i;
    int empty_one;
    tHeadup* the_headup;

    the_headup = gHeadups;
    empty_one = -1;
    for (i = 0; i < (int)CARPOCALYPSE2_ASIZE(gHeadups); i++, the_headup++) {
        if (pSlot_index >= 0 && the_headup->slot_index == pSlot_index) {
            return i;
        } else if (the_headup->type == eHeadup_unused) {
            empty_one = i;
        }
    }
    return empty_one;
}

void C2_HOOK_FASTCALL KillOldestQueuedHeadup(void) {

    C2_HOOK_BUG_ON(sizeof(tQueued_headup) != 0x10c);

    gQueued_headup_count -= 1;
    memmove(&gQueued_headups[0], &gQueued_headups[1], gQueued_headup_count * sizeof(tQueued_headup));
}

// FUNCTION: CARMA2_HW 0x004497b0
void C2_NAKED C2_HOOK_FASTCALL ClearQueuedHeadups(void) {
#ifndef CARPOCALYPSE2_MATCHING
    while (gQueued_headup_count != 0) {
        KillOldestQueuedHeadup();
    }
#else
    __asm {
        mov eax, dword ptr [gQueued_headup_count]
        push ebx
        mov ecx, eax
        push esi
        shl ecx, 5
        add ecx, eax
        push edi
        lea edx, [eax + ecx*2]
        shl edx, 2
        test eax, eax
        je clear_queued_done

    clear_queued_loop:
        sub edx, 0x10c
        mov esi, offset gQueued_headups + 0x10c
        mov ecx, edx
        mov edi, offset gQueued_headups
        mov ebx, ecx
        dec eax
        shr ecx, 2
        rep movsd
        mov ecx, ebx
        and ecx, 3
        test eax, eax
        rep movsb
        jne clear_queued_loop

    clear_queued_done:
        pop edi
        pop esi
        mov dword ptr [gQueued_headup_count], eax
        pop ebx
        ret
    }
#endif
}

// FUNCTION: CARMA2_HW 0x00449830
void C2_HOOK_FASTCALL DoPSPowerHeadup(int pLevel, const char* pAPO_str) {
#ifdef CARPOCALYPSE2_MATCHING
    int changed;
    br_pixelmap* dest_pm;
    br_pixelmap* icon;
    br_pixelmap* block;
    int count_slots;
    int level;
    int i;
    int j;
    int delta_x = 2;

    switch (pAPO_str[0]) {
    case 'A':
        dest_pm = gArmour_colour_map;
        icon = gIcon_armour;
        count_slots = gProgram_state.current_car.power_up_slots[0];
        changed = pLevel != gPrev_ps_apo_levels[0] || count_slots != gPrev_ps_drawn_levels[0];
        gPS_apo_level_changed[0] = changed;
        gPrev_ps_apo_levels[0] = pLevel;
        gPrev_ps_drawn_levels[0] = count_slots;
        break;
    case 'P':
        dest_pm = gPower_colour_map;
        icon = gIcon_power;
        count_slots = gProgram_state.current_car.power_up_slots[1];
        changed = pLevel != gPrev_ps_apo_levels[1] || count_slots != gPrev_ps_drawn_levels[1];
        gPS_apo_level_changed[1] = changed;
        gPrev_ps_apo_levels[1] = pLevel;
        gPrev_ps_drawn_levels[1] = count_slots;
        break;
    case 'O':
        dest_pm = gOffensive_colour_map;
        icon = gIcon_offense;
        count_slots = gProgram_state.current_car.power_up_slots[2];
        /* Offense redraws use the cached power slot count. */
        changed = pLevel != gPrev_ps_apo_levels[2] || count_slots != gPrev_ps_drawn_levels[1];
        gPS_apo_level_changed[2] = changed;
        gPrev_ps_drawn_levels[2] = count_slots;
        gPrev_ps_apo_levels[2] = pLevel;
        break;
    default:
        return;
    }

    if (changed) {
        DRPixelmapCopy(dest_pm, gPowerbar);
        DRPixelmapRectangleMaskedCopy(dest_pm, (br_int_16)delta_x, 0, icon, 0, 0,
            (br_int_16)icon->width, (br_int_16)icon->height);
        count_slots -= pLevel;
        level = pLevel;
        for (i = 0; i < 15; i += 5) {
            for (j = 0; j < 10; ++j) {
                if (level > 0) {
                    block = gIcon_litBloc1;
                } else if (count_slots > 0) {
                    block = gIcon_grnBlock1;
                } else {
                    block = gIcon_greyBloc1;
                }
                DRPixelmapRectangleMaskedCopy(
                    dest_pm,
                    (br_int_16)(j * block->width + delta_x + icon->width + 2),
                    (br_int_16)i,
                    block, 0, 0, (br_int_16)block->width, (br_int_16)block->height);
                if (level > 0) {
                    --level;
                } else if (count_slots > 0) {
                    --count_slots;
                }
            }
            delta_x -= 2;
        }

        switch (pAPO_str[0]) {
        case 'A':
            BrMapUpdate(gArmour_colour_map, BR_MAPU_ALL);
            gArmour_material->colour_map = gArmour_colour_map;
            BrMaterialUpdate(gArmour_material, BR_MATU_COLOURMAP);
            break;
        case 'P':
            BrMapUpdate(gPower_colour_map, BR_MAPU_ALL);
            gPower_material->colour_map = gPower_colour_map;
            BrMaterialUpdate(gPower_material, BR_MATU_COLOURMAP);
            break;
        case 'O':
            BrMapUpdate(gOffensive_colour_map, BR_MAPU_ALL);
            gOffence_material->colour_map = gOffensive_colour_map;
            BrMaterialUpdate(gOffence_material, BR_MATU_COLOURMAP);
            break;
        }
    }
    gArmour_actor->render_style = BR_RSTYLE_FACES;
    gPower_actor->render_style = BR_RSTYLE_FACES;
    gOffense_actor->render_style = BR_RSTYLE_FACES;
#else
    int changed;
    br_pixelmap *dest_pm;
    br_pixelmap *icon;
    int count_slots;
    int level;
    int i;
    int j;
    int delta;
    int delta_x = 2;

    if (pAPO_str[0] == 'A') {
        dest_pm = gArmour_colour_map;
        icon = gIcon_armour;
        count_slots = gProgram_state.current_car.power_up_slots[0];
        if (pLevel != gPrev_ps_apo_levels[0]
                || gProgram_state.current_car.power_up_slots[0] != gPrev_ps_drawn_levels[0]) {
            gPS_apo_level_changed[0] = 1;
        } else {
#ifdef __vita__
            gPS_apo_level_changed[0] = 0;
#else
            gPS_apo_level_changed[0] = 1;
#endif
        }
        gPrev_ps_drawn_levels[0] = gProgram_state.current_car.power_up_slots[0];
        gPrev_ps_apo_levels[0] = pLevel;
        changed = gPS_apo_level_changed[0];
    } else if (pAPO_str[0] == 'P') {
        dest_pm = gPower_colour_map;
        icon = gIcon_power;
        count_slots = gProgram_state.current_car.power_up_slots[1];
        if (pLevel != gPrev_ps_apo_levels[1]
                || gProgram_state.current_car.power_up_slots[1] != gPrev_ps_drawn_levels[1]) {
            gPS_apo_level_changed[1] = 1;
        } else {
#ifdef __vita__
            gPS_apo_level_changed[1] = 0;
#else
            gPS_apo_level_changed[1] = 1;
#endif
        }
        gPrev_ps_drawn_levels[1] = gProgram_state.current_car.power_up_slots[1];
        gPrev_ps_apo_levels[1] = pLevel;
        changed = gPS_apo_level_changed[1];
    } else if (pAPO_str[0] == 'O') {
        dest_pm = gOffensive_colour_map;
        icon = gIcon_offense;
        count_slots = gProgram_state.current_car.power_up_slots[2];
        if (pLevel != gPrev_ps_apo_levels[2]
                || gProgram_state.current_car.power_up_slots[2] != gPrev_ps_drawn_levels[2]) {
            gPS_apo_level_changed[2] = 1;
        } else {
#ifdef __vita__
            gPS_apo_level_changed[2] = 0;
#else
            gPS_apo_level_changed[2] = 1;
#endif
        }
        gPrev_ps_drawn_levels[2] = gProgram_state.current_car.power_up_slots[2];
        gPrev_ps_apo_levels[2] = pLevel;
        changed = gPS_apo_level_changed[2];
    }
    if (changed) {
        DRPixelmapCopy(dest_pm, gPowerbar);
        DRPixelmapRectangleMaskedCopy(dest_pm, delta_x, 0, icon, 0, 0, icon->width, icon->height);
        count_slots = count_slots - pLevel;
        level = pLevel;

        /* Draw staggered APO levels */
        for (i = 0; i < 15; i += 5) {
            for (j = 0; j < 10; j++) {
                delta = delta_x;
                if (level > 0) {
                    DRPixelmapRectangleMaskedCopy(dest_pm,
                        j * gIcon_litBloc1->width + delta + icon->width + 2, i,
                        gIcon_litBloc1, 0, 0, gIcon_litBloc1->width, gIcon_litBloc1->height);
                    level -= 1;
                } else if (count_slots > 0) {
                    DRPixelmapRectangleMaskedCopy(dest_pm,
                        j * gIcon_grnBlock1->width + delta + icon->width + 2, i,
                        gIcon_grnBlock1, 0, 0, gIcon_grnBlock1->width, gIcon_grnBlock1->height);
                    count_slots -= 1;
                } else {
                    DRPixelmapRectangleMaskedCopy(dest_pm,
                      j * gIcon_greyBloc1->width + delta + icon->width + 2, i,
                      gIcon_greyBloc1, 0, 0, gIcon_greyBloc1->width, gIcon_greyBloc1->height);
                }
            }
            delta -= 2;
        }
        switch (pAPO_str[0]) {
        case 'A':
            BrMapUpdate(gArmour_colour_map, BR_MAPU_ALL);
            gArmour_material->colour_map = gArmour_colour_map;
            BrMaterialUpdate(gArmour_material, BR_MATU_COLOURMAP);
            break;
        case 'P':
            BrMapUpdate(gPower_colour_map, BR_MAPU_ALL);
            gPower_material->colour_map = gPower_colour_map;
            BrMaterialUpdate(gPower_material, BR_MATU_COLOURMAP);
            break;
        case 'O':
            BrMapUpdate(gOffensive_colour_map, BR_MAPU_ALL);
            gOffence_material->colour_map = gOffensive_colour_map;
            BrMaterialUpdate(gOffence_material, BR_MATU_COLOURMAP);
            break;
        }
    }
    gArmour_actor->render_style = BR_RSTYLE_FACES;
    gPower_actor->render_style = BR_RSTYLE_FACES;
    gOffense_actor->render_style = BR_RSTYLE_FACES;
#endif
}

// FUNCTION: CARMA2_HW 0x00449800
void C2_HOOK_FASTCALL DoPSPowerupHeadups(void) {
    DoPSPowerHeadup(gProgram_state.current_car.power_up_levels[0], "A");
    DoPSPowerHeadup(gProgram_state.current_car.power_up_levels[1], "P");
    DoPSPowerHeadup(gProgram_state.current_car.power_up_levels[2], "O");
}

// FUNCTION: CARMA2_HW 0x004496f0
void C2_HOOK_FASTCALL DimAFewBits(void) {
    int i;

#define DIM_INDEX gProgram_state.cockpit_on && gProgram_state.cockpit_image_index >= 0
    for (i = 0; i < gProgram_state.current_car.dim_count[DIM_INDEX]; i++) {
        DimRectangle(
            gBack_screen,
            gProgram_state.current_car.dim_left[DIM_INDEX][i],
            gProgram_state.current_car.dim_top[DIM_INDEX][i],
            gProgram_state.current_car.dim_right[DIM_INDEX][i],
            gProgram_state.current_car.dim_bottom[DIM_INDEX][i],
            1);
    }
#undef DIM_INDEX
}

// FUNCTION: CARMA2_HW 0x0047cbd0
void C2_HOOK_CDECL DimRectangle(br_pixelmap* pPixelmap, int pLeft, int pTop, int pRight, int pBottom, int pKnock_out_corners) {
#ifdef CARPOCALYPSE2_MATCHING
    tU8* ptr;
    tU8* depth_table_ptr;
    tU8* right_ptr;
    int y;
    int line_skip;
    int width;

    if (gDevious_2d) {
        DeviouslyDimRectangle(pPixelmap, pLeft, pTop, pRight, pBottom, pKnock_out_corners);
        return;
    }
    ptr = (tU8*)pPixelmap->pixels + pLeft + pPixelmap->row_bytes * pTop;
    line_skip = pPixelmap->row_bytes - pRight + pLeft;
    depth_table_ptr = (tU8*)gDepth_shade_table->pixels + gDepth_shade_table->row_bytes * gDim_amount;
    width = pRight - pLeft;
    if (pKnock_out_corners) {
        ptr++;
        for (right_ptr = ptr + width - 2; ptr < right_ptr; ptr++) {
            *ptr = depth_table_ptr[*ptr];
        }
        ptr += line_skip + 1;
        for (y = pTop + 1; y < pBottom - 1; y++, ptr += line_skip) {
            for (right_ptr = ptr + width; ptr < right_ptr; ptr++) {
                *ptr = depth_table_ptr[*ptr];
            }
        }
        ptr++;
        for (right_ptr = ptr + width - 2; ptr < right_ptr; ptr++) {
            *ptr = depth_table_ptr[*ptr];
        }
    } else {
        for (y = pTop; y < pBottom; y++) {
            for (right_ptr = ptr + width; ptr < right_ptr; ptr++) {
                *ptr = depth_table_ptr[*ptr];
            }
            ptr += line_skip;
        }
    }
#else
    tU8* ptr;
    tU8* depth_table_ptr;
    tU8* right_ptr;
    int x;
    int y;
    int line_skip;
    int width;

    /* SDL/hi-color builds have no blending rasterizer, so the devious 3D
     * dim quad would render opaque and cover the HUD. Darken the RGB565
     * pixels directly instead (halving matches the quad's designed 0x80
     * opacity). Matching builds are unaffected. */
    if (pPixelmap->type == BR_PMT_RGB_565 && !(gPort_blended_2d && gDevious_2d)) {
        br_uint_16* row;
        int stride;
        int r, g, b;

        if (pLeft < 0) {
            pLeft = 0;
        }
        if (pTop < 0) {
            pTop = 0;
        }
        if (pRight > pPixelmap->width) {
            pRight = pPixelmap->width;
        }
        if (pBottom > pPixelmap->height) {
            pBottom = pPixelmap->height;
        }
        if (pLeft >= pRight || pTop >= pBottom) {
            return;
        }
        stride = pPixelmap->row_bytes / 2;
        for (y = pTop; y < pBottom; y++) {
            int x0 = pLeft;
            int x1 = pRight;
            if (pKnock_out_corners && (y == pTop || y == pBottom - 1)) {
                x0++;
                x1--;
            }
            row = ((br_uint_16*)pPixelmap->pixels) + y * stride;
            for (x = x0; x < x1; x++) {
                br_uint_16 pixel = row[x];
                r = (pixel >> 11) & 31;
                g = (pixel >> 5) & 63;
                b = pixel & 31;
                row[x] = (br_uint_16)((r >> 1) << 11 | (g >> 1) << 5 | (b >> 1));
            }
        }
        return;
    }

    if (gDevious_2d) {
        DeviouslyDimRectangle(pPixelmap, pLeft, pTop, pRight, pBottom, pKnock_out_corners);
        return;
    }

    ptr = (tU8*)pPixelmap->pixels + pLeft + pPixelmap->row_bytes * pTop;
    line_skip = pPixelmap->row_bytes - pRight + pLeft;
    depth_table_ptr = gDepth_shade_table->pixels;
    x = gDepth_shade_table->row_bytes * gDim_amount;
    width = pRight - pLeft;

    if (pKnock_out_corners) {
        ptr++;
        for (right_ptr = ptr + width - 2; ptr < right_ptr; ptr++) {
            *ptr = depth_table_ptr[*ptr + x];
        }
        ptr += line_skip + 1;
        for (y = pTop + 1; y < (pBottom - 1); y++, ptr += line_skip) {
            for (right_ptr = ptr + width; ptr < right_ptr; ptr++) {
                *ptr = depth_table_ptr[*ptr + x];
            }
        }
        ptr++;
        for (right_ptr = ptr + width - 2; ptr < right_ptr; ptr++) {
            *ptr = depth_table_ptr[*ptr + x];
        }
    } else {
        for (y = pTop; y < pBottom; y++) {
            for (right_ptr = ptr + width; ptr < right_ptr; ptr++) {
                *ptr = depth_table_ptr[*ptr + x];
            }
            ptr += line_skip;
        }
    }
#endif
}

// FUNCTION: CARMA2_HW 0x0047cce0
void C2_HOOK_FASTCALL DimRectangleClipped(br_pixelmap* pPixelmap, int pLeft, int pTop, int pRight, int pBottom, int pKnock_out_corners) {

    if (pLeft < 0) {
        pLeft = 0;
    }
    if (pTop < 0) {
        pTop = 0;
    }
    if (pRight > pPixelmap->width) {
        pRight = pPixelmap->width;
    }
    if (pBottom > pPixelmap->height) {
        pBottom = pPixelmap->height;
    }
    if (pLeft < pRight && pTop < pBottom) {
        DimRectangle(pPixelmap, pLeft, pTop, pRight, pBottom, pKnock_out_corners);
    }
}

// FUNCTION: CARMA2_HW 0x0047ca50
void C2_HOOK_FASTCALL DrawRectangleOutline(br_pixelmap* pMap, int pLeft, int pTop, int pRight, int pBottom, br_uint_32 pColour) {
    BrPixelmapLine(pMap, pLeft + 1, pTop, pRight - 1, pTop, pColour);
    BrPixelmapLine(pMap, pLeft + 1, pBottom, pRight - 1, pBottom, pColour);
    BrPixelmapLine(pMap, pLeft, pTop + 1, pLeft, pBottom - 1, pColour);
    BrPixelmapLine(pMap, pRight, pTop + 1, pRight, pBottom - 1, pColour);
}

// FUNCTION: CARMA2_HW 0x0047c9c0
void C2_HOOK_FASTCALL DrawRectangleOutlineWithPalette(br_pixelmap* pMap, int pLeft, int pTop, int pRight, int pBottom, br_uint_32 pColour) {
    if (gBack_screen->type != BR_PMT_INDEX_8) {
        pColour = PaletteEntry16Bit(gRender_palette, pColour);
    }
    BrPixelmapLine(pMap, pLeft, pTop, pRight, pTop, pColour);
    BrPixelmapLine(pMap, pLeft, pBottom, pRight, pBottom, pColour);
    BrPixelmapLine(pMap, pLeft, pTop, pLeft, pBottom, pColour);
    BrPixelmapLine(pMap, pRight, pTop, pRight, pBottom, pColour);
}

// FUNCTION: CARMA2_HW 0x0047cad0
void C2_HOOK_FASTCALL DeviouslyDimRectangle(br_pixelmap* pPixelmap, int pLeft, int pTop, int pRight, int pBottom, int pKnock_out_corners) {

    gDim_model->vertices[1].p.v[0] = (float)pLeft;
    gDim_model->vertices[0].p.v[0] = gDim_model->vertices[1].p.v[0];
    gDim_model->vertices[3].p.v[0] = (float)pRight;
    gDim_model->vertices[2].p.v[0] = gDim_model->vertices[3].p.v[0];
    gDim_model->vertices[3].p.v[1] = -(float)pTop;
    gDim_model->vertices[0].p.v[1] = gDim_model->vertices[3].p.v[1];
    gDim_model->vertices[2].p.v[1] = -(float)pBottom;
    gDim_model->vertices[1].p.v[1] = gDim_model->vertices[2].p.v[1];
    BrModelUpdate(gDim_model, BR_MODU_VERTEX_POSITIONS);
    gDim_actor->render_style = BR_RSTYLE_FACES;
    if (gDim_actor->prev == NULL) {
        BrActorAdd(g2d_camera, gDim_actor);
    }
    BrZbsSceneRender(g2d_camera, g2d_camera, gBack_screen, gDepth_buffer);
    if (gDim_actor->parent != NULL) {
        BrActorRemove(gDim_actor);
    }
    gDim_actor->render_style = BR_RSTYLE_NONE;
}

#ifndef CARPOCALYPSE2_MATCHING
/* Paint only the HUD-owned software image. No upload, stored-state mutation,
 * glyph draw or write to the world overlay occurs here. */
static int PrepareDamageScreen(tU32 pThe_time) {
    int i;
    int y_pitch;
    int the_step;
    int the_wobble_x;
    int the_wobble_y;
    int the_num_damage_units;
    br_pixelmap* the_image;
    tDamage_unit* the_damage;

    if (&gProgram_state.current_car != gCar_to_view) {
        return 0;
    }
    if (gProgram_state.cockpit_on && gProgram_state.cockpit_image_index >= 0) {
        if (gProgram_state.which_view != eView_forward) {
            return 0;
        }
        the_wobble_x = gScreen_wobble_x;
        the_wobble_y = gScreen_wobble_y;
    } else {
        the_wobble_x = gProgram_state.current_car.damage_x_offset;
        the_wobble_y = gProgram_state.current_car.damage_y_offset;
    }

    DRPixelmapCopy(gDamage_hud, gGrey_top5);

    the_num_damage_units = CARPOCALYPSE2_ASIZE(gProgram_state.current_car.damage_units);

    for (i = 0; i < the_num_damage_units; i++) {
        the_damage = &gProgram_state.current_car.damage_units[i];
        if (i != eDamage_driver) {
            the_image = the_damage->images;
            the_step = 5 * the_damage->damage_level / 100;
            y_pitch = (the_image->height / 2) / 5;
            DRPixelmapRectangleMaskedCopy(
                gDamage_hud,
                the_wobble_x + gProgram_state.current_car.damage_units[i].x_coord,
                the_wobble_y + gProgram_state.current_car.damage_units[i].y_coord,
                the_image,
                0,
                y_pitch * (2 * the_step + ((pThe_time / the_damage->periods[the_step]) & 1)),
                the_image->width,
                y_pitch);
        }
    }
    return 1;
}
#ifdef __vita__
static int damage_prepared, damage_visible;
void C2VitaPrepareDamageHUD(tU32 pThe_time) {
    damage_visible = PrepareDamageScreen(pThe_time);
    damage_prepared = 1;
}
#endif
#endif

// FUNCTION: CARMA2_HW 0x0044a9d0
void C2_HOOK_FASTCALL DoDamageScreen(tU32 pThe_time) {
#ifdef CARPOCALYPSE2_MATCHING
    int i;
    int y_pitch;
    int the_step;
    int the_wobble_x;
    int the_wobble_y;
    int the_num_damage_units;
    br_pixelmap* the_image;
    tDamage_unit* the_damage;

    if (&gProgram_state.current_car != gCar_to_view) {
        return;
    }
    if (gProgram_state.cockpit_on && gProgram_state.cockpit_image_index >= 0) {
        if (gProgram_state.which_view != eView_forward) {
            return;
        }
        the_wobble_x = gScreen_wobble_x;
        the_wobble_y = gScreen_wobble_y;
    } else {
        the_wobble_x = gProgram_state.current_car.damage_x_offset;
        the_wobble_y = gProgram_state.current_car.damage_y_offset;
    }

    DRPixelmapCopy(gDamage_hud, gGrey_top5);

    the_num_damage_units = CARPOCALYPSE2_ASIZE(gProgram_state.current_car.damage_units);

    for (i = 0; i < the_num_damage_units; i++) {
        the_damage = &gProgram_state.current_car.damage_units[i];
        if (i != eDamage_driver) {
            the_image = the_damage->images;
            the_step = 5 * the_damage->damage_level / 100;
            y_pitch = (the_image->height / 2) / 5;
            DRPixelmapRectangleMaskedCopy(
                gDamage_hud,
                the_wobble_x + gProgram_state.current_car.damage_units[i].x_coord,
                the_wobble_y + gProgram_state.current_car.damage_units[i].y_coord,
                the_image,
                0,
                y_pitch * (2 * the_step + ((pThe_time / the_damage->periods[the_step]) & 1)),
                the_image->width,
                y_pitch);
        }
    }
#else
#ifdef __vita__
    if (C2VitaModelJobsEnabled == 4 && damage_prepared) {
        damage_prepared = 0;
        if (!damage_visible) return;
    } else
#endif
    if (!PrepareDamageScreen(pThe_time)) return;
    /* The soft rasterizer caches prepared textures, so flag the damage bar
     * map dirty after repainting it every frame (same as the APO bars);
     * otherwise the quad keeps showing its stale initial contents.
     * Matching builds are unaffected. */
#ifdef __vita__
    if (gDamage_hud->stored == NULL || C2VitaDamageHUDChanged(gDamage_hud->pixels,
            (size_t)gDamage_hud->row_bytes * gDamage_hud->height)) {
        if (!C2VitaHUDRecordUpload(gDamage_hud))
        C2VitaHUDMapUpload(gDamage_hud);
    }
#else
    BrMapUpdate(gDamage_hud, BR_MAPU_ALL);
#endif
#ifdef __vita__
    if (!C2VitaHUDRecordBind(gStatbarHUD5_material, gDamage_hud))
    C2VitaHUDUpdateMaterial(gStatbarHUD5_material, gDamage_hud);
#else
    gStatbarHUD5_material->colour_map = gDamage_hud;
    BrMaterialUpdate(gStatbarHUD5_material, BR_MATU_COLOURMAP);
#endif
#endif
}

// FUNCTION: CARMA2_HW 0x0044b050
void C2_HOOK_FASTCALL DrawCockpitHands(void) {
    int i;
    br_pixelmap* image;

    if (gProgram_state.current_car_index != gProgram_state.current_car.index
            || !gProgram_state.cockpit_on
            || gProgram_state.cockpit_image_index < 0
            || gProgram_state.which_view != eView_forward) {
        return;
    }

    i = (int)floor((double)(gProgram_state.current_car.number_of_hands_images
        * (gFLOAT_00589d7c - gProgram_state.current_car.steering_angle * gFLOAT_00589d78))
        * gDOUBLE_00589d80);
    if (i < 0) {
        i = 0;
    } else if (i >= gProgram_state.current_car.number_of_hands_images) {
        i = gProgram_state.current_car.number_of_hands_images - 1;
    }

    image = gProgram_state.current_car.lhands_images[i];
    if (image != NULL) {
        DRPixelmapRectangleMaskedCopy(gBack_screen,
            (br_int_16)(gProgram_state.current_car.lhands_x[i] + gScreen_wobble_x),
            (br_int_16)(gProgram_state.current_car.lhands_y[i] + gScreen_wobble_y),
            image, 0, 0, image->width, image->height);
    }

    image = gProgram_state.current_car.rhands_images[i];
    if (image != NULL) {
        DRPixelmapRectangleMaskedCopy(gBack_screen,
            (br_int_16)(gProgram_state.current_car.rhands_x[i] + gScreen_wobble_x),
            (br_int_16)(gProgram_state.current_car.rhands_y[i] + gScreen_wobble_y),
            image, 0, 0, image->width, image->height);
    }
}

int C2_HOOK_FASTCALL IsHeadupTextClever(char* pText) {

    while (*pText) {
        if (*(signed char*)pText < 0) {
            return 1;
        }
        pText++;
    }
    return 0;
}

// FUNCTION: CARMA2_HW 0x0044a220
int C2_HOOK_FASTCALL MungeHeadupWidth(tHeadup* pHeadup) {
    int width;

    C2_HOOK_BUG_ON(sizeof(tHeadup) != 356);

#ifndef CARPOCALYPSE2_MATCHING
    C2_HOOK_BUG_ON((int)&((tHeadup*)0)->data.text_info.text != 0x4c);
    C2_HOOK_BUG_ON((int)&((tHeadup*)0)->data.coloured_text_info.coloured_font != 0x148);
#endif

    width = 0;
    if (pHeadup->type == eHeadup_box_text) {
        return 0;
    } else if (pHeadup->type == eHeadup_coloured_text) {

        pHeadup->clever = IsHeadupTextClever(pHeadup->data.text_info.text);
        if (pHeadup->justification == eJust_left) {
            pHeadup->x = pHeadup->original_x;
        } else if (pHeadup->justification == eJust_right) {
            if (pHeadup->clever) {
                width = DRTextCleverWidth(
                    pHeadup->data.coloured_text_info.coloured_font,
                    pHeadup->data.text_info.text);
            } else {
                width = DRTextWidth(
                    pHeadup->data.coloured_text_info.coloured_font,
                    pHeadup->data.text_info.text);
            }
            pHeadup->x = pHeadup->original_x - width;
        } else if (pHeadup->justification == eJust_centre) {
            if (pHeadup->clever) {
                width = DRTextCleverWidth(
                    pHeadup->data.coloured_text_info.coloured_font,
                    pHeadup->data.text_info.text);
            } else {
                width = DRTextWidth(
                    pHeadup->data.coloured_text_info.coloured_font,
                    pHeadup->data.text_info.text);
            }
            pHeadup->x = pHeadup->original_x - width / 2;
        }
    } else if (pHeadup->type ==eHeadup_fancy) {
        return 0;
    } else {
        pHeadup->clever = 0;
        if (pHeadup->justification == eJust_left) {
            pHeadup->x = pHeadup->original_x;
        } else if (pHeadup->justification == eJust_right) {
            width = BrPixelmapTextWidth(gBack_screen, pHeadup->data.text_info.font, pHeadup->data.text_info.text);
            pHeadup->x = pHeadup->original_x - width;
        } else if (pHeadup->justification == eJust_centre) {
            width = BrPixelmapTextWidth(gBack_screen, pHeadup->data.text_info.font, pHeadup->data.text_info.text);
            pHeadup->x = pHeadup->original_x - width / 2;
        }
    }
    return width;
}

// FUNCTION: CARMA2_HW 0x00449fd0
int C2_HOOK_FASTCALL NewTextHeadupSlot2(int pSlot_index, int pFlash_rate, int pLifetime, int pFont_index, const char* pText, int pQueue_it) {
    int index;
    tHeadup* the_headup;
    tHeadup_slot* headup_slot;
    tU32 time;

    time = PDGetTotalTime();
    if (pQueue_it && pSlot_index == 4 && time - gLast_centre_headup < 1000) {
        if (gQueued_headup_count == 4) {
            KillOldestQueuedHeadup();
        }
        gQueued_headups[gQueued_headup_count].flash_rate = pFlash_rate;
        gQueued_headups[gQueued_headup_count].lifetime = pLifetime;
        gQueued_headups[gQueued_headup_count].font_index = pFont_index;
        strcpy(gQueued_headups[gQueued_headup_count].text, pText);
        gQueued_headup_count++;
        return -1;
    }
    index = FindAHeadupHoleWoofBarkSoundsABitRude(pSlot_index);
    if (index < 0) {
        return index;
    }
    if (pSlot_index == 4) {
        gLast_centre_headup = time;
    }
    headup_slot = &gProgram_state.current_car.headup_slots[gProgram_state.cockpit_on][pSlot_index];
    the_headup = &gHeadups[index];
    the_headup->data.coloured_text_info.coloured_font = &gFonts[-pFont_index];
    if (pSlot_index == 4) {
        the_headup->type = eHeadup_box_text;
    } else {
        the_headup->type = eHeadup_coloured_text;
    }
    strcpy(the_headup->data.coloured_text_info.text, pText);

    the_headup->slot_index = pSlot_index;
    the_headup->justification = headup_slot->justification;
    if (pSlot_index < 0) {
        the_headup->cockpit_anchored = 0;
    } else {
        the_headup->cockpit_anchored = headup_slot->cockpit_anchored;
    }
    the_headup->field_0x3c = headup_slot->field_0x28;
    the_headup->dimmed_background = headup_slot->dimmed_background;
    the_headup->dim_left = headup_slot->dim_left;
    the_headup->dim_top = headup_slot->dim_top;
    the_headup->dim_right = headup_slot->dim_right;
    the_headup->dim_bottom = headup_slot->dim_bottom;
    the_headup->original_x = headup_slot->x;
    the_headup->right_edge = MungeHeadupWidth(the_headup) + the_headup->x;
    the_headup->y = headup_slot->y;
    if (pFlash_rate) {
        the_headup->flash_period = 1000 / pFlash_rate;
    } else {
        the_headup->flash_period = 0;
    }
    the_headup->last_flash = 0;
    the_headup->flash_state = 0;
    if (pLifetime) {
        the_headup->end_time = GetTotalTime() + pLifetime;
    } else {
        the_headup->end_time = 0;
    }
    return index;
}

// FUNCTION: CARMA2_HW 0x0044a380
int C2_HOOK_FASTCALL NewTextHeadupSlot(int pSlot_index, int pFlash_rate, int pLifetime, int pFont_index, const char* pText) {

    return NewTextHeadupSlot2(pSlot_index, pFlash_rate, pLifetime, pFont_index, pText, 1);
}

// FUNCTION: CARMA2_HW 0x0044a3a0
int C2_HOOK_FASTCALL NewImageHeadupSlot(int pSlot_index, int pFlash_rate, int pLifetime, int pImage_index) {
    int index;
    int width;
    tHeadup* the_headup;
    tHeadup_slot* headup_slot;

    index = FindAHeadupHoleWoofBarkSoundsABitRude(pSlot_index);
    if (index >= 0) {
        headup_slot = &gProgram_state.current_car.headup_slots[gProgram_state.cockpit_on][pSlot_index];
        the_headup = &gHeadups[index];
        the_headup->type = eHeadup_image;
        the_headup->slot_index = pSlot_index;
        the_headup->justification = headup_slot->justification;
        if (pSlot_index >= 0) {
            the_headup->cockpit_anchored = headup_slot->cockpit_anchored;
        } else {
            the_headup->cockpit_anchored = 0;
        }
        the_headup->dimmed_background = headup_slot->dimmed_background;
        the_headup->dim_left = headup_slot->dim_left;
        the_headup->dim_top = headup_slot->dim_top;
        the_headup->dim_right = headup_slot->dim_right;
        the_headup->dim_bottom = headup_slot->dim_bottom;
        the_headup->original_x = headup_slot->x;

        switch (headup_slot->justification) {
        case eJust_left:
            the_headup->x = the_headup->original_x;
            break;
        case eJust_right:
            width = DRTextWidth(&gFonts[gHud_messages[pImage_index].font1], gHud_messages[pImage_index].message);
            the_headup->x = the_headup->original_x + width;
            break;
        case eJust_centre:
            width = DRTextWidth(&gFonts[gHud_messages[pImage_index].font1], gHud_messages[pImage_index].message);
            the_headup->x = the_headup->original_x + width / 2;
            break;
        }
        the_headup->y = headup_slot->y;
        if (pFlash_rate != 0) {
            the_headup->flash_period = 1000 / pFlash_rate;
        } else {
            the_headup->flash_period = 0;
        }
        the_headup->last_flash = 0;
        the_headup->flash_state = 0;
        if (pLifetime != 0) {
            the_headup->end_time = GetTotalTime() + pLifetime;
        } else {
            the_headup->end_time = 0;
        }
        strcpy(the_headup->data.image_info.text, gHud_messages[pImage_index].message);
        the_headup->data.image_info.font_index = gHud_messages[pImage_index].font2;
        the_headup->data.image_info.font = &gFonts[gHud_messages[pImage_index].font1];
        switch (the_headup->justification) {
        case eJust_left:
            the_headup->data.image_info.field_0x104 = 0;
            width = DRTextWidth(the_headup->data.image_info.font, the_headup->data.image_info.text);
            the_headup->data.image_info.field_0x10c = -width;
            break;
        case eJust_right:
            width = DRTextWidth(the_headup->data.image_info.font, the_headup->data.image_info.text);
            the_headup->data.image_info.field_0x104 = width;
            the_headup->data.image_info.field_0x10c = 0;
            break;
        case eJust_centre:
            width = DRTextWidth(the_headup->data.image_info.font, the_headup->data.image_info.text);
            the_headup->data.image_info.field_0x104 = width / 2;
            width = DRTextWidth(the_headup->data.image_info.font, the_headup->data.image_info.text);
            the_headup->data.image_info.field_0x10c = -(width / 2);
            break;
        }
    }
    return index;
}

// FUNCTION: CARMA2_HW 0x0044a600
void C2_HOOK_FASTCALL DoFancyHeadup(int pIndex) {
    tU32 the_time;
    int temp_ref;
    int center;
    int width;
    tHeadup* the_headup;

    center = gCurrent_graf_data->width / 2;
    the_time = GetTotalTime();
    if (gMap_view == 2) {
        return;
    }
    if (gLast_fancy_index >= 0 && the_time - gLast_fancy_time <= 2000 && pIndex < gLast_fancy_index) {
        return;
    }
    temp_ref = NewImageHeadupSlot(6, 0, 2000, pIndex + 10);
    if (temp_ref >= 0) {
        gLast_fancy_index = pIndex;
        gLast_fancy_headup = temp_ref;
        gLast_fancy_time = the_time;

        the_headup = &gHeadups[temp_ref];
        the_headup->type = eHeadup_fancy;
        the_headup->data.fancy_info.fancy_stage = 0;
        the_headup->data.fancy_info.field_0x108 = 0;
        switch (the_headup->justification) {
        case eJust_left:
            the_headup->data.fancy_info.offset = center;
            width = DRTextWidth(the_headup->data.fancy_info.font, the_headup->data.fancy_info.text);
            the_headup->data.fancy_info.end_offset = -width;
            break;
        case eJust_right:
            width = DRTextWidth(the_headup->data.fancy_info.font, the_headup->data.fancy_info.text);
            the_headup->data.fancy_info.end_offset = center;
            the_headup->data.fancy_info.offset = center + width;
            break;
        case eJust_centre:
            width = DRTextWidth(the_headup->data.fancy_info.font, the_headup->data.fancy_info.text);
            the_headup->data.fancy_info.offset = center + width / 2;
            width = DRTextWidth(the_headup->data.fancy_info.font, the_headup->data.fancy_info.text);
            the_headup->data.fancy_info.end_offset = -center - width / 2;
            break;
        }
    }
}

// C2PORT-NONMATCHING: best 56.70% | difftest PASS 2000 trials (spec difftest/specs/0044a740_UpdateHeadupPositions.json) | reason register-allocation
// FUNCTION: CARMA2_HW 0x0044a740
void C2_HOOK_FASTCALL UpdateHeadupPositions(void) {
    register int cockpit_on;
    int* pHeadup_fields;
    int x_delta;
    int side_a;
    int y_delta;
    int side_b;
    register int cockpit_image_index;
    int count;
    tHeadup_slot* pHeadup_slots;

    cockpit_on = gProgram_state.cockpit_on;
    pHeadup_fields = &gHeadups[0].slot_index;
    count = 0x25;
    cockpit_image_index = gProgram_state.cockpit_image_index;
    pHeadup_slots = &gProgram_state.current_car.headup_slots[0][0];
    do {
        if (pHeadup_fields[-6] != eHeadup_unused) {
            if (cockpit_on != 0 && cockpit_image_index >= 0) {
                side_a = 1;
            } else {
                side_a = 0;
            }
            if (cockpit_on != 0 && cockpit_image_index >= 0) {
                side_b = 0;
            } else {
                side_b = 1;
            }
            x_delta = pHeadup_slots[pHeadup_fields[0] + side_a * 0x14].x - pHeadup_slots[pHeadup_fields[0] + side_b * 0x14].x;
            pHeadup_fields[-3] += x_delta;
            if (cockpit_on != 0 && cockpit_image_index >= 0) {
                side_a = 1;
            } else {
                side_a = 0;
            }
            if (cockpit_on != 0 && cockpit_image_index >= 0) {
                side_b = 0;
            } else {
                side_b = 1;
            }
            y_delta = pHeadup_slots[pHeadup_fields[0] + side_a * 0x14].y - pHeadup_slots[pHeadup_fields[0] + side_b * 0x14].y;
            pHeadup_fields[-5] += x_delta;
            pHeadup_fields[-4] += y_delta;
            pHeadup_fields[2] += x_delta;
            cockpit_image_index = gProgram_state.cockpit_image_index;
            pHeadup_fields[3] += y_delta;
            pHeadup_fields[4] += x_delta;
            pHeadup_fields[5] += y_delta;
        }
        pHeadup_fields += 0x59;
        count--;
    } while (count != 0);
}

// FUNCTION: CARMA2_HW 0x0044a860
void C2_HOOK_FASTCALL MoveHeadupTo(int pHeadup_index, int pX, int pY) {
    tHeadup* the_headup;
    int delta_x;

    if (pHeadup_index >= 0) {
        the_headup = &gHeadups[pHeadup_index];
        delta_x = the_headup->x - the_headup->original_x;
        the_headup->original_x = pX;
        the_headup->x = delta_x + pX;
        the_headup->y = pY;
    }
}

// FUNCTION: CARMA2_HW 0x0044a8a0
void C2_HOOK_FASTCALL PlaceHeadupAt(int pHeadup_index, int pX, int pY) {

    if (pHeadup_index >= 0) {
        tHeadup* headup = &gHeadups[pHeadup_index];

        headup->justification = 0;
        headup->original_x = pX;
        headup->x = pX;
        headup->y = pY;
    }
}

// FUNCTION: CARMA2_HW 0x00449b10
void C2_HOOK_FASTCALL DoHeadups(tU32 pThe_time) {
    int i;
    int x_offset;
    int y_offset;
    tHeadup* the_headup;
    br_pixelmap* render_screen;
#ifdef __vita__
    unsigned vita_deferred = 0;
    static unsigned vita_hud_frames;
#endif

    if (gNet_mode != eNet_mode_none) {
        DoNetScores();
    }
    if (gQueued_headup_count && PDGetTotalTime() - gLast_centre_headup >= 1000) {
        NewTextHeadupSlot2(4,
            gQueued_headups[0].flash_rate,
            gQueued_headups[0].lifetime,
            gQueued_headups[0].font_index,
            gQueued_headups[0].text,
            1);
        if (gQueued_headup_count) {
            gQueued_headup_count -= 1;
            memmove(&gQueued_headups[0], &gQueued_headups[1], gQueued_headup_count * sizeof(tQueued_headup));
        }
    }
    if (gHeadup_detail_level == 0 || gHeadup_detail_level == 3) {
        if (gTimer_headup >= 0) {
            the_headup = &gHeadups[gTimer_headup];
            x_offset = the_headup->x - the_headup->original_x;
            the_headup->original_x = 634;
            the_headup->y = 2;
            the_headup->x = x_offset + 634;
        }
    } else {
        if (gTimer_headup >= 0) {
            the_headup = &gHeadups[gTimer_headup];
            x_offset = the_headup->x - the_headup->original_x;
            the_headup->original_x = 389;
            the_headup->y = 13;
            the_headup->x = x_offset + 389;
        }
    }

    for (i = 0; i < CARPOCALYPSE2_ASIZE(gHeadups); i++) {
        the_headup = &gHeadups[i];
        render_screen = gRender_screen;
        if (the_headup->type != eHeadup_unused
                && (gProgram_state.which_view == eView_forward || !the_headup->cockpit_anchored)
                && (the_headup->type == eHeadup_image
                    || the_headup->type == eHeadup_fancy
                    || (the_headup->type == eHeadup_text && the_headup->data.text_info.text[0] != '\0')
                    || ((the_headup->type == eHeadup_coloured_text || the_headup->type == eHeadup_box_text)
                        && the_headup->data.text_info.text[0] != '\0'))) {
            if (the_headup->type == eHeadup_fancy || the_headup->end_time == 0 || pThe_time < the_headup->end_time) {
                if (the_headup->flash_period == 0
                        || Flash(the_headup->flash_period, &the_headup->last_flash, &the_headup->flash_state)) {

                    switch (the_headup->type) {
                    case eHeadup_text:
                        if (the_headup->cockpit_anchored) {
                            y_offset = gScreen_wobble_y;
                        } else {
                            y_offset = 0;
                        }
                        if (the_headup->cockpit_anchored) {
                            x_offset = gScreen_wobble_x;
                        } else {
                            x_offset = 0;
                        }
                        BrPixelmapText(
                            render_screen,
                            x_offset + the_headup->x,
                            y_offset + the_headup->y,
                            the_headup->data.text_info.colour,
                            the_headup->data.text_info.font,
                            the_headup->data.text_info.text);
                        break;
                    case eHeadup_coloured_text:
#ifdef __vita__
                        /* The final RedrawHeadupTexts pass renders these same
                         * stateless slots after panels. DR text now uses GPU
                         * glyph actors; queuing it here draws it twice and
                         * consumes the256 actors needed by image/fancy text.
                         * Flash/expiry processing above still runs unchanged. */
                        if (!gRender_poly_text) {
                            ++vita_deferred;
                            break;
                        }
#endif
                        if (gHeadup_detail_level == 2 || gHeadup_detail_level == 5
                                || (i != gCredits_won_headup
                                    && i != gPed_kill_count_headup
                                    && i != gCar_kill_count_headup
                                    && i != gLaps_headup)) {
                            if (the_headup->clever) {
                                if (the_headup->cockpit_anchored) {
                                    y_offset = gScreen_wobble_y;
                                } else {
                                    y_offset = 0;
                                }
                                if (the_headup->cockpit_anchored) {
                                    x_offset = gScreen_wobble_x;
                                } else {
                                    x_offset = 0;
                                }
                                DRPixelmapCleverText(
                                        render_screen,
                                        x_offset + the_headup->x,
                                        y_offset + the_headup->y,
                                        the_headup->data.coloured_text_info.coloured_font,
                                        the_headup->data.coloured_text_info.text,
                                        the_headup->right_edge);
                            } else {
                                if (the_headup->cockpit_anchored) {
                                    y_offset = gScreen_wobble_y;
                                } else {
                                    y_offset = 0;
                                }
                                if (the_headup->cockpit_anchored) {
                                    x_offset = gScreen_wobble_x;
                                } else {
                                    x_offset = 0;
                                }
                                DRPixelmapText(
                                        render_screen,
                                        x_offset + the_headup->x,
                                        y_offset + the_headup->y,
                                        the_headup->data.coloured_text_info.coloured_font,
                                        the_headup->data.coloured_text_info.text,
                                        the_headup->right_edge);
                            }
                        }
                        break;
                    case eHeadup_image:
                        PolyFontText(the_headup->data.image_info.text,
                             the_headup->original_x + the_headup->data.image_info.field_0x104,
                             the_headup->y,
                             the_headup->data.image_info.font_index, eJust_centre, 0);
                        break;

                    case eHeadup_fancy:
                        switch (the_headup->data.fancy_info.fancy_stage) {
                        case 0:
                            the_headup->data.fancy_info.offset -= 325 * gFrame_period / 1000;
                            if (the_headup->data.fancy_info.offset <= 0) {
                                the_headup->data.fancy_info.offset = 0;
                                the_headup->data.fancy_info.fancy_stage = 1;
                                the_headup->data.fancy_info.start_time = GetTotalTime();
                            }
                            PolyFontText(the_headup->data.fancy_info.text,
                                the_headup->original_x + the_headup->data.fancy_info.offset,
                                the_headup->y,
                                the_headup->data.fancy_info.font_index,
                                eJust_centre,
                                0);
                            break;
                        case 1:
                            if (pThe_time - the_headup->data.fancy_info.start_time > 1000) {
                                the_headup->data.fancy_info.fancy_stage = 2;
                                the_headup->data.fancy_info.start_time = GetTotalTime();
                            }
                            PolyFontText(the_headup->data.fancy_info.text,
                                the_headup->original_x,
                                the_headup->y,
                                the_headup->data.fancy_info.font_index,
                                eJust_centre,
                                0);
                            break;
                        case 2:
                            the_headup->data.fancy_info.offset -= 325 * gFrame_period / 1000;
                            if (the_headup->data.fancy_info.offset <= the_headup->data.fancy_info.end_offset) {
                                ClearHeadup(i);
                            } else {
                                PolyFontText(the_headup->data.fancy_info.text,
                                    the_headup->original_x + the_headup->data.fancy_info.offset,
                                    the_headup->y,
                                    the_headup->data.fancy_info.font_index,
                                    eJust_centre,
                                    0);
                            }
                            break;
                        default:
                            break;
                        }
                        break;

                    case eHeadup_box_text:
                        if (the_headup->cockpit_anchored) {
                            y_offset = gScreen_wobble_y;
                        } else {
                            y_offset = 0;
                        }
                        if (the_headup->cockpit_anchored) {
                            x_offset = gScreen_wobble_x;
                        } else {
                            x_offset = 0;
                        }
                        OoerrIveGotTextInMeBoxMissus(
                            the_headup->data.coloured_text_info.coloured_font - gFonts,
                            the_headup->data.coloured_text_info.text,
                            render_screen,
                            render_screen->width / 10,
                            y_offset + the_headup->y,
                            9 * render_screen->width / 10,
                            y_offset + the_headup->y + 60,
                            1);
                        break;
                    default:
                        break;
                    }
                }
            } else {
                ClearHeadup(i);
            }
        }
    }
#ifdef __vita__
    if (++vita_hud_frames <= 8 || vita_hud_frames % 120 == 0)
        C2VitaLog("VITA HUD DEDUP frame=%u deferred_slots=%u\n", vita_hud_frames, vita_deferred);
#endif

}

#ifndef CARPOCALYPSE2_MATCHING
/* One part of the texts: pShow gives the part of every slot (Vita only, elsewhere all are drawn). */
static void DrawHeadupTexts(tU32 pThe_time, const unsigned char* pShow, int pPart) {
    int i;
    int x_offset;
    int y_offset;
    tHeadup* the_headup;

    for (i = 0; i < CARPOCALYPSE2_ASIZE(gHeadups); i++) {
        the_headup = &gHeadups[i];
        if ((the_headup->type == eHeadup_text || the_headup->type == eHeadup_coloured_text)
                && (gProgram_state.which_view == eView_forward || !the_headup->cockpit_anchored)
                && the_headup->data.text_info.text[0] != '\0') {
            if (the_headup->type == eHeadup_fancy || the_headup->end_time == 0 || pThe_time < the_headup->end_time) {
#ifdef __vita__
                if (pShow[i] == pPart) {
#else
                if (the_headup->flash_period == 0
                        || Flash(the_headup->flash_period, &the_headup->last_flash, &the_headup->flash_state)) {
#endif
                    if (the_headup->type == eHeadup_text) {
                        if (the_headup->cockpit_anchored) {
                            y_offset = gScreen_wobble_y;
                        } else {
                            y_offset = 0;
                        }
                        if (the_headup->cockpit_anchored) {
                            x_offset = gScreen_wobble_x;
                        } else {
                            x_offset = 0;
                        }
#if defined(__vita__) || defined(C2_GLYPH_BATCH)
                        /* A CPU write must stay between the surrounding glyph
                         * draws. Its next sceneBegin will flush the overlay. */
                        C2VitaTextBatchFlush();
#endif
                        BrPixelmapText(
                            gRender_screen,
                            x_offset + the_headup->x,
                            y_offset + the_headup->y,
                            the_headup->data.text_info.colour,
                            the_headup->data.text_info.font,
                            the_headup->data.text_info.text);
                    } else {
                        if (gHeadup_detail_level == 2 || gHeadup_detail_level == 5
                                || (i != gCredits_won_headup
                                    && i != gPed_kill_count_headup
                                    && i != gCar_kill_count_headup
                                    && i != gLaps_headup)) {
                            if (the_headup->clever) {
                                if (the_headup->cockpit_anchored) {
                                    y_offset = gScreen_wobble_y;
                                } else {
                                    y_offset = 0;
                                }
                                if (the_headup->cockpit_anchored) {
                                    x_offset = gScreen_wobble_x;
                                } else {
                                    x_offset = 0;
                                }
                                DRPixelmapCleverText(
                                        gRender_screen,
                                        x_offset + the_headup->x,
                                        y_offset + the_headup->y,
                                        the_headup->data.coloured_text_info.coloured_font,
                                        the_headup->data.coloured_text_info.text,
                                        the_headup->right_edge);
                            } else {
                                if (the_headup->cockpit_anchored) {
                                    y_offset = gScreen_wobble_y;
                                } else {
                                    y_offset = 0;
                                }
                                if (the_headup->cockpit_anchored) {
                                    x_offset = gScreen_wobble_x;
                                } else {
                                    x_offset = 0;
                                }
                                DRPixelmapText(
                                        gRender_screen,
                                        x_offset + the_headup->x,
                                        y_offset + the_headup->y,
                                        the_headup->data.coloured_text_info.coloured_font,
                                        the_headup->data.coloured_text_info.text,
                                        the_headup->right_edge);
                            }
                        }
                    }
                }
            }
        }
    }
}

/* Port builds draw coloured/plain HUD text straight into pixels (see the
 * software DRPixelmapText), which has no depth buffer, so the opaque HUD
 * quads rendered by StopRenderingHeadups cover it wherever they overlap
 * (notably the timer digits under the timer panels). The original routed
 * this text through glyph actors that depth-test nearer than the quads.
 * Redraw the stateless pixel-text slots once more after the HUD pass so
 * they end up on top, matching the original look. Matching builds are
 * unaffected. Image/fancy/box slots are skipped here: image glyphs were
 * already rendered inside the pass, and fancy/box carry per-frame state. */
void C2_HOOK_FASTCALL RedrawHeadupTexts(tU32 pThe_time) {
#ifdef __vita__
    /* A text that changes many times a second (the credits counting up) is drawn on its own after the
     * others, so that it does not throw away their pages. */
    static struct { unsigned hash, changed, before; } history[CARPOCALYPSE2_ASIZE(gHeadups)];
    static unsigned redraws;
    int restless = 0;
    int i;
    tHeadup* the_headup;
    /* What is shown this frame (Flash keeps state: asked once), and a key of everything the texts depend
     * on: while it stays the same, last frame's glyph pages are drawn again (vita_text.c). */
    static unsigned char key[6144];
    unsigned char show[CARPOCALYPSE2_ASIZE(gHeadups)];
    unsigned at = 0;
    int cacheable = 1;
    unsigned long long t0 = C2VitaNowNS();
    memset(&C2VitaTextCost, 0, sizeof(C2VitaTextCost));
    redraws++;
    key[at++] = (unsigned char)(1 + C2WideHUD);
    for (i = 0; i < (int)CARPOCALYPSE2_ASIZE(gHeadups); i++) {
        the_headup = &gHeadups[i];
        show[i] = (the_headup->type == eHeadup_text || the_headup->type == eHeadup_coloured_text)
                && (gProgram_state.which_view == eView_forward || !the_headup->cockpit_anchored)
                && the_headup->data.text_info.text[0] != '\0'
                && (the_headup->end_time == 0 || pThe_time < the_headup->end_time)
                && (the_headup->flash_period == 0
                        || Flash(the_headup->flash_period, &the_headup->last_flash, &the_headup->flash_state));
        if (!show[i]) {
            continue;
        }
        if (the_headup->type == eHeadup_coloured_text) {
            const unsigned char* c = (const unsigned char*)the_headup->data.coloured_text_info.text;
            unsigned hash = 2166136261u;
            while (*c) {
                hash = (hash ^ *c++) * 16777619u;
            }
            if (hash != history[i].hash) {
                history[i].hash = hash;
                history[i].before = history[i].changed;
                history[i].changed = redraws;
            }
            if (redraws - history[i].changed < 20 && history[i].changed - history[i].before < 20) {
                show[i] = 2;
                restless = 1;
                continue;
            }
        }
        if (the_headup->type == eHeadup_text) {
            cacheable = 0; /* drawn into the 2D overlay */
        } else {
            size_t length = strlen(the_headup->data.coloured_text_info.text) + 1;
            int look[6];
            look[0] = i;
            look[1] = the_headup->x + (the_headup->cockpit_anchored ? gScreen_wobble_x : 0);
            look[2] = the_headup->y + (the_headup->cockpit_anchored ? gScreen_wobble_y : 0);
            look[3] = (int)(intptr_t)the_headup->data.coloured_text_info.coloured_font;
            look[4] = the_headup->clever;
            look[5] = gHeadup_detail_level;
            if (at + sizeof(look) + length + 64 > sizeof(key)) {
                cacheable = 0;
                continue;
            }
            memcpy(key + at, look, sizeof(look));
            at += sizeof(look);
            memcpy(key + at, the_headup->data.coloured_text_info.text, length);
            at += (unsigned)length;
        }
    }
    if (C2PortGetShowFps()) {
        const char* fps = C2PortFpsText();
        size_t length = strlen(fps) + 1;
        memcpy(key + at, fps, length);
        at += (unsigned)length;
    }
    if (!cacheable || !C2VitaTextCacheReplay(key, at)) {
        C2VitaTextBatchBegin();
        if (cacheable) {
            C2VitaTextCacheRecord(key, at);
        }
        DrawHeadupTexts(pThe_time, show, 1);
        if (C2PortGetShowFps()) {
            C2PortDrawFpsCounter();
        }
        C2VitaTextBatchEnd();
        C2VitaTextCacheRecordEnd();
    }
    if (restless) {
        C2VitaTextBatchBegin();
        DrawHeadupTexts(pThe_time, show, 2);
        C2VitaTextBatchEnd();
    }
    C2VitaSlowText(C2VitaNowNS() - t0, &C2VitaTextCost);
#else
#ifdef C2_GLYPH_BATCH
    C2VitaTextBatchBegin();
#endif
    DrawHeadupTexts(pThe_time, NULL, 1);
    if (C2PortGetShowFps()) {
        C2PortDrawFpsCounter();
    }
#ifdef C2_GLYPH_BATCH
    C2VitaTextBatchEnd();
#endif
#endif
}

/* Options > Graphics > FPS COUNTER (port only), saved as '0'/'1' in SHOWFPS.CFG. */
#ifdef __vita__
#define C2_SHOWFPS_CFG "ux0:/data/c2port/SHOWFPS.CFG"
#else
#define C2_SHOWFPS_CFG "SHOWFPS.CFG"
#endif
static int gC2_show_fps = -1;

int C2PortGetShowFps(void) {
    if (gC2_show_fps < 0) {
        FILE* f = fopen(C2_SHOWFPS_CFG, "rb");
        gC2_show_fps = f != NULL && fgetc(f) == '1';
        if (f != NULL) {
            fclose(f);
        }
    }
    return gC2_show_fps;
}

void C2PortSetShowFps(int pOn) {
    FILE* f;

    pOn = pOn != 0;
    if (pOn == C2PortGetShowFps()) {
        return;
    }
    gC2_show_fps = pOn;
    f = fopen(C2_SHOWFPS_CFG, "wb");
    if (f != NULL) {
        fputc('0' + pOn, f);
        fclose(f);
    }
}

/* gFrame_rate is CalculateFrameRate's 31-frame average in tenths of a frame per second;
 * the shown value is refreshed twice a second so it stays readable. */
const char* C2PortFpsText(void) {
    static tU32 last_update;
    static char text[16];
    tU32 now;

    now = PDGetTotalTime();
    if (text[0] == '\0' || now - last_update >= 500) {
        last_update = now;
#ifdef __vita__
        {
            /* the pictures that reached the screen: the mean of the single frames' rates reads far above 60 when the
             * frames' times go up and down (the display then only shows them evenly) */
            extern unsigned C2VitaDisplayImages, C2VitaDisplayMissed;
            static unsigned images0, missed0;
            unsigned images = C2VitaDisplayImages, missed = C2VitaDisplayMissed;
            unsigned refreshes = images - images0 + missed - missed0;
            sprintf(text, "%u FPS", refreshes != 0 ? ((images - images0) * 60 + refreshes / 2) / refreshes : 0);
            images0 = images;
            missed0 = missed;
        }
#else
        sprintf(text, "%d FPS", (gFrame_rate + 5) / 10);
#endif
    }
    return text;
}
void C2PortDrawFpsCounter(void) {
    DRPixelmapText(gRender_screen, 6, 96, &gFonts[6], C2PortFpsText(), gRender_screen->width);
}
#endif

// FUNCTION: CARMA2_HW 0x0044aad0
void C2_HOOK_FASTCALL DoInstruments(tU32 pThe_time) {
    char buffer[8];
    br_pixelmap* speedo_image;
    int the_wobble_x;
    int the_wobble_y;
    int gear;
    br_uint_16 gear_height;
    double the_angle;
    double the_angle2;
    float sin_angle;
    double cos_angle;
    double speed_mph;

    if (gCar_to_view != NULL && gCar_to_view->driver > 5) {
        speed_mph = gCar_to_view->speedo_speed * gFLOAT_00589d28 * 2250.0;
        if (speed_mph < 0.0f) {
            speed_mph = 0.0f;
        }
        if (gHeadup_detail_level == 0 || gHeadup_detail_level == 3) {
            if (!gAction_replay_mode) {
                sprintf(buffer, "%03i", (int)speed_mph);
                PolyFontText(buffer, 1, 1, kPolyfont_ingame_medium_green, eJust_left, 0);
            }
        } else {
            if (gProgram_state.cockpit_on && gProgram_state.cockpit_image_index >= 0) {
                if (gProgram_state.which_view != eView_forward) {
                    return;
                }
                the_wobble_x = gScreen_wobble_x;
                the_wobble_y = gScreen_wobble_y;
            } else {
                the_wobble_x = 0;
                the_wobble_y = 0;
            }
            if (gProgram_state.current_car.tacho_radius_2[gProgram_state.cockpit_on] >= 0) {
                int rev;

                rev = div((int)gCar_to_view->revs, div(gCar_to_view->red_line, 11).quot).quot;
                if (rev < 0) {
                    rev = 0;
                } else if (rev > 11) {
                    rev = 11;
                }
                gCurrent_rev = gRevs[rev];
            } else {
                speedo_image = gRevs[div((int)gCar_to_view->revs, 11).quot];
                BrPixelmapRectangleCopy(gCurrent_rev,
                    gProgram_state.current_car.tacho_x[gProgram_state.cockpit_on] + the_wobble_x,
                    gProgram_state.current_car.tacho_y[gProgram_state.cockpit_on] + the_wobble_y,
                    speedo_image, 0, 0, speedo_image->width, speedo_image->height);

            }
            if (!gProgram_state.cockpit_on || gProgram_state.cockpit_image_index < 0 || gProgram_state.which_view == eView_forward) {

                gear = gCar_to_view->gear;
                if (gear < 0) {
                    gear = -1;
                }
                gear_height = gProgram_state.current_car.gears_image->height / 8;
                DRPixelmapRectangleMaskedCopy(gCurrent_rev,
                    gProgram_state.current_car.gear_x[gProgram_state.cockpit_on] + the_wobble_x,
                    gProgram_state.current_car.gear_y[gProgram_state.cockpit_on] + the_wobble_y,
                    gProgram_state.current_car.gears_image,
                    0, (gear + 1) * gear_height,
                    gProgram_state.current_car.gears_image->width,
                    gear_height);
            }
            speedo_image = gProgram_state.current_car.speedo_image[gProgram_state.cockpit_on];
            if (gProgram_state.current_car.speedo_radius_2[gProgram_state.cockpit_on] < 0) {
                if (speedo_image != NULL) {
                    DrawNumberAt(speedo_image,
                        gCurrent_rev,
                        gProgram_state.current_car.speedo_x[gProgram_state.cockpit_on] + the_wobble_x,
                        gProgram_state.current_car.speedo_y[gProgram_state.cockpit_on] + the_wobble_y,
                        gProgram_state.current_car.speedo_x_pitch[gProgram_state.cockpit_on],
                        gProgram_state.current_car.speedo_y_pitch[gProgram_state.cockpit_on],
                        (int)speed_mph, 3, 1);
                }
                return;
            }
            if (speedo_image != NULL && (!gProgram_state.cockpit_on || gProgram_state.cockpit_image_index < 0)) {
                DRPixelmapRectangleMaskedCopy(gCurrent_rev,
                    gProgram_state.current_car.speedo_x[gProgram_state.cockpit_on] + the_wobble_x,
                    gProgram_state.current_car.speedo_y[gProgram_state.cockpit_on] + the_wobble_y,
                    speedo_image, 0, 0, speedo_image->width, speedo_image->height);
            }
            if (speed_mph > gProgram_state.current_car.max_speed) {
                the_angle = gProgram_state.current_car.speedo_end_angle[gProgram_state.cockpit_on] * 0.017453292519943295;
            } else {
                the_angle = (gProgram_state.current_car.speedo_start_angle[gProgram_state.cockpit_on]
                    + (gProgram_state.current_car.speedo_end_angle[gProgram_state.cockpit_on] - gProgram_state.current_car.speedo_start_angle[gProgram_state.cockpit_on]) * speed_mph
                        / gProgram_state.current_car.max_speed) * 0.017453292519943295;
            }
            if (the_angle < 0.0) {
                the_angle += CARPOCALYPSE2_TAU;
            } else if (the_angle >= CARPOCALYPSE2_TAU) {
                the_angle -= CARPOCALYPSE2_TAU;
            }
            the_angle2 = CARPOCALYPSE2_PI_OVER_2 - the_angle;
            if (the_angle2 < 0.0) {
                the_angle2 += CARPOCALYPSE2_TAU;
            }
            if (the_angle2 > CARPOCALYPSE2_3PI_OVER_2) {
                cos_angle = gCosine_array[-(int)((CARPOCALYPSE2_TAU - the_angle2) * -40.74366543152521)];
            } else if (the_angle2 > CARPOCALYPSE2_PI) {
                cos_angle = -gCosine_array[-(int)((the_angle2 - CARPOCALYPSE2_PI) * -40.74366543152521)];
            } else if (the_angle2 > CARPOCALYPSE2_PI_OVER_2) {
                cos_angle = -gCosine_array[-(int)((CARPOCALYPSE2_PI - the_angle2) * -40.74366543152521)];
            } else {
                cos_angle = gCosine_array[-(int)(the_angle2 * -40.74366543152521)];
            }

            if (the_angle > CARPOCALYPSE2_3PI_OVER_2) {
                sin_angle = gCosine_array[-(int)((CARPOCALYPSE2_TAU - the_angle) * -40.74366543152521)];
            } else if (the_angle > CARPOCALYPSE2_PI) {
                sin_angle = -gCosine_array[-(int)((the_angle - CARPOCALYPSE2_PI) * -40.74366543152521)];
            } else if (the_angle > CARPOCALYPSE2_PI_OVER_2) {
                sin_angle = -gCosine_array[-(int)((CARPOCALYPSE2_PI - the_angle) * -40.74366543152521)];
            } else {
                sin_angle = gCosine_array[-(int)(the_angle * -40.74366543152521)];
            }

            PoshDrawLine(
                gBack_screen,
                (int)((double)gProgram_state.current_car.speedo_radius_1[gProgram_state.cockpit_on] * sin_angle
                + (double)the_wobble_x
                + (double)gProgram_state.current_car.speedo_centre_x[gProgram_state.cockpit_on]),
                (float)the_angle,
                (int)((double)gProgram_state.current_car.speedo_centre_y[gProgram_state.cockpit_on]
                - (double)gProgram_state.current_car.speedo_radius_1[gProgram_state.cockpit_on] * cos_angle
                + (double)the_wobble_y),
                (int)((double)gProgram_state.current_car.speedo_radius_2[gProgram_state.cockpit_on] * sin_angle
                + (double)the_wobble_x
                + (double)gProgram_state.current_car.speedo_centre_x[gProgram_state.cockpit_on]),
                (int)((double)gProgram_state.current_car.speedo_centre_y[gProgram_state.cockpit_on]
                - (double)gProgram_state.current_car.speedo_radius_2[gProgram_state.cockpit_on] * cos_angle
                + (double)the_wobble_y),
                gProgram_state.current_car.speedo_needle_colour[gProgram_state.cockpit_on]);
        }
    }
}

// C2PORT-NONMATCHING: best 36.04% | difftest PASS 2000 trials (spec difftest/specs/0047c740_PoshDrawLine.json) | reason BRender-inline-codegen
// FUNCTION: CARMA2_HW 0x0047c740
void C2_HOOK_FASTCALL PoshDrawLine(br_pixelmap* pDestn, int pX1, float pAngle, int pY1, int pX2, int pY2, int pColour) {

    // FIXME: order of arguments is non-sensical (pX1 and pAngle should be switched)
    if (pColour >= 0) {
        if (gBack_screen->type != BR_PMT_INDEX_8) {
            pColour = PaletteEntry16Bit(gRender_palette, pColour);
        }
        BrPixelmapLine(pDestn, pX1, pY1, pX2, pY2, pColour);
        return;
    }
    {
        if (pAngle >= 0.785 && pAngle <= 5.498 && (pAngle <= 2.356 || pAngle >= 3.926)) {
            if ((pAngle <= 0.785 || pAngle >= 1.57) && (pAngle <= 3.926 || pAngle >= 4.712)) {
                DRDrawLine(pDestn, pX1 - 1, pY1, pX2 - 1, pY2, -pColour - 1);
                DRDrawLine(pDestn, pX1 + 1, pY1, pX2 + 1, pY2, 1 - pColour);
            } else {
                DRDrawLine(pDestn, pX1 - 1, pY1, pX2 - 1, pY2, 1 - pColour);
                DRDrawLine(pDestn, pX1 + 1, pY1, pX2 + 1, pY2, -pColour - 1);
            }
        } else {
            DRDrawLine(pDestn, pX1, pY1 + 1, pX2, pY2 + 1, -pColour - 1);
            DRDrawLine(pDestn, pX1, pY1 - 1, pX2, pY2 - 1, 1 - pColour);
        }
        DRDrawLine(pDestn, pX1, pY1, pX2, pY2, -pColour);
    }
}

// FUNCTION: CARMA2_HW 0x0044ba60
int C2_HOOK_FASTCALL HighResHeadupWidth(int pWidth) {
    int result;

    if (gDevious_2d == 0 || gTexture_power_of_2 == 0) {
        return pWidth;
    }
    result = 1;
    while (result < pWidth) {
        result <<= 1;
    }
    return result;
}

// FUNCTION: CARMA2_HW 0x0044ba90
int C2_HOOK_FASTCALL HighResHeadupHeight(int pHeight) {
    int result;

    if (gDevious_2d == 0 || gTexture_power_of_2 == 0) {
        return pHeight;
    }
    result = 1;
    while (result < pHeight) {
        result <<= 1;
    }
    return result;
}

// DrawThisCarIconNow


// FUNCTION: CARMA2_HW 0x0044a920
void C2_HOOK_FASTCALL ChangeHeadupFont(int pHeadup_index, int pFont) {

    if (pHeadup_index >= 0) {
        gHeadups[pHeadup_index].data.image_info.font = &gFonts[-pFont];
    }
}

// FUNCTION: CARMA2_HW 0x0044a950
void C2_HOOK_FASTCALL ChangeHeadupImage(int pHeadup_index, int pImage_index) {
    tHeadup* headup;
    br_pixelmap* image;
    int justification;

    if (pHeadup_index >= 0) {
        image = gHeadup_images[pImage_index];
        headup = &gHeadups[pHeadup_index];
        justification = headup->justification;
        *(br_pixelmap**)headup->data.image_info.text = image;
        switch (justification) {
        case eJust_left:
            headup->x = headup->original_x;
            break;
        case eJust_right:
            headup->x = headup->original_x - image->width;
            return;
        case eJust_centre:
            headup->x = headup->original_x - (image->width >> 1);
            return;
        default:
            return;
        }
    }
}

// FUNCTION: CARMA2_HW 0x0044a8d0
void C2_HOOK_FASTCALL ChangeHeadupText(int pHeadup_index, char* pNew_text) {
    tHeadup* the_headup;

    if (pHeadup_index >= 0) {
        the_headup = &gHeadups[pHeadup_index];
        strcpy(the_headup->data.text_info.text, pNew_text);
        MungeHeadupWidth(the_headup);
    }
}

