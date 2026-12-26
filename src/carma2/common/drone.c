#include "drone.h"

#include "compress.h"
#include "car.h"
#include "displays.h"
#include "errors.h"
#include "finteray.h"
#include "globvars.h"
#include "globvrpb.h"
#include "loading.h"
#include "opponent.h"
#include "pedestrn.h"
#include "physics.h"
#include "piping.h"
#include "platform.h"
#include "utility.h"
#include "world.h"

#include <brender/brender.h>

#include <stdio.h>
#include "c2_string.h"

#include "carpocalypse2_macros.h"

#include <stdarg.h>
#include "drone.h"

extern void C2_HOOK_CDECL FUN_00528130(br_uint_32* pDestination, br_uint_32 pValue, int pCount);

extern const br_scalar gFLOAT_00589318;
extern const br_scalar gFLOAT_0058931c;
extern const br_scalar gFLOAT_00589320;
// GLOBAL: CARMA2_HW 0x006820d0
int gCount_drones;

// GLOBAL: CARMA2_HW 0x00682178
tDrone_form gDrone_forms[64];

// GLOBAL: CARMA2_HW 0x0068450c
int gCount_drone_forms;

// GLOBAL: CARMA2_HW 0x00594738
tDrone_state_function* gDrone_state_functions[6] = {
    NULL,
    DroneStateFuncReset,
    DroneStateFuncControlledMovement,
    DroneStateFuncPhysicsActive,
    DroneStateFuncStationaryPassive,
    NULL,
};

// GLOBAL: CARMA2_HW 0x006820b8
int gDrones_unmodified;

// GLOBAL: CARMA2_HW 0x00684500
int gCount_rendered_drones;

// GLOBAL: CARMA2_HW 0x006844f8
int gCurrent_selected_drone;

// GLOBAL: CARMA2_HW 0x006820d4
int gINT_006820d4;

// GLOBAL: CARMA2_HW 0x006844fc
int gINT_006844fc;

// GLOBAL: CARMA2_HW 0x00681fb0
int gINT_00681fb0;

// GLOBAL: CARMA2_HW 0x00684504
tDrone_spec* gDrone_specs;

// GLOBAL: CARMA2_HW 0x0068452c
int gShow_drone_paths;

// GLOBAL: CARMA2_HW 0x00681fb4
int gCount_active_drones;

// GLOBAL: CARMA2_HW 0x00684514
int gFrame;

// GLOBAL: CARMA2_HW 0x00684508
tDrone_path_node* gDrone_path_nodes;

// GLOBAL: CARMA2_HW 0x00684510
int gCount_drone_path_nodes;

// GLOBAL: CARMA2_HW 0x006820c0
br_vector3 gRender_bounds_centre;

// GLOBAL: CARMA2_HW 0x00594760
tDrone_form_within_rendering_distance_cbfn* gDrone_form_within_rendering_distance_functions[4] = {
    DroneCarWithinRenderingDistance,
    DronePlaneWithinRenderingDistance,
    DroneTrainWithinRenderingDistance,
    DronePlaneWithinRenderingDistance,
};

// GLOBAL: CARMA2_HW 0x00594750
tDrone_form_within_processing_distance_cbfn* gDrone_form_within_processing_distance_functions[4] = {
    DroneCarWithinProcessingDistance,
    DronePlaneWithinProcessingDistance,
    DroneTrainWithinProcessingDistance,
    DronePlaneWithinProcessingDistance,
};

// GLOBAL: CARMA2_HW 0x005947c0
br_vector3 gDefault_drone_direction = {{ 0.f, 0.f, -1.f }};

// GLOBAL: CARMA2_HW 0x00684520
br_model* gElasticatey_drone_path_model;

// GLOBAL: CARMA2_HW 0x00684528
br_actor* gDrone_path_model_actor;

// GLOBAL: CARMA2_HW 0x00684530
int gDrone_paths_elasticating;

// GLOBAL: CARMA2_HW 0x005947b0
int gSelected_drone_path_node_index = -1;

// GLOBAL: CARMA2_HW 0x005947b4
int gSelected_edit_drone_path = -1;

// GLOBAL: CARMA2_HW 0x006820cc
tU32 gNext_drone_edit_path_munge;

// GLOBAL: CARMA2_HW 0x006820d8
tDrone_crush_data gDrone_crush_data;

// GLOBAL: CARMA2_HW 0x005947b8
int gSelected_drone_path_index = -1;

// GLOBAL: CARMA2_HW 0x005947bc
int gSelected_drone_form_index = -1;

// GLOBAL: CARMA2_HW 0x00589dd4
const float gDrone_select_max_distance_squared = 2.0f;

// GLOBAL: CARMA2_HW 0x00684378
char gDrone_selection_buffer[256];

// GLOBAL: CARMA2_HW 0x00684518
int gTraffic_disabled;

// GLOBAL: CARMA2_HW 0x0068451c
br_model* gStatic_drone_path_model;

// GLOBAL: CARMA2_HW 0x00589dc4
float gDrone_render_zero = 0.0f;

// GLOBAL: CARMA2_HW 0x00684524
br_actor* gStatic_drone_path_model_actor;

// GLOBAL: CARMA2_HW 0x00684534
int gDrone_path_output_ready;

// GLOBAL: CARMA2_HW 0x00684538
int gStatic_drone_path_model_vertex_capacity;

// GLOBAL: CARMA2_HW 0x0068453c
int gStatic_drone_path_model_face_capacity;

// GLOBAL: CARMA2_HW 0x00681fb8
tPath_name gDrone_path_output_name;

// FUNCTION: CARMA2_HW 0x00452810
void C2_HOOK_FASTCALL SetDroneRender(int pIndex, int pRender) {
    if (gAction_replay_mode && ARGetReplayRate() < gDrone_render_zero) {
        pRender = (pRender == 0);
        DoNotDprintf("B DRONERENDER");
    } else {
        DoNotDprintf("F DRONERENDER");
    }
    gDrone_specs[pIndex].actor->render_style = (pRender == 0) ? BR_RSTYLE_NONE : BR_RSTYLE_FACES;
}

// FUNCTION: CARMA2_HW 0x0044cfc0
void C2_HOOK_CDECL DoNotDprintf(const char* format, ...) {
// Disabled because too noisy
#if 0
    va_list ap;

    va_start(ap, format);
    vfprintf(stderr, format, ap);
    fputc('\n', stderr);
    va_end(ap);
#endif
}

// FUNCTION: CARMA2_HW 0x00451210
void C2_HOOK_FASTCALL InitDroneSpec(tDrone_spec* pDrone_spec, int pNode) {

    C2_HOOK_BUG_ON(sizeof(*pDrone_spec) != 0x5d8);

    DoNotDprintf("InitDroneSpec() - INITIALISING DRONE SPEC");
    memset(pDrone_spec, 0, sizeof(*pDrone_spec));
    pDrone_spec->field_0xa_pathnode_id = pNode;
    pDrone_spec->field_0x8_pathnode_id = pNode;
    pDrone_spec->field_0xe = -1;
    pDrone_spec->field_0xc = -1;
    BrVector3Set(&pDrone_spec->field_0x18, 0.f, 0.f, 0.f);
    BrVector3Copy(&pDrone_spec->pos, &gDrone_path_nodes[pNode].position);
    pDrone_spec->field_0xdc = 0;
    pDrone_spec->field_0xf4 = -1;
    pDrone_spec->current_state = 0;
    pDrone_spec->field_0x5d4 = 0;
    pDrone_spec->form = &gDrone_forms[gDrone_path_nodes[pNode].type];
    pDrone_spec->field_0xe4 = 1.0f;
    pDrone_spec->field_0x48 = 1.0f;
}

// C2PORT-NONMATCHING: best 26.60% | difftest PASS 2000 trials (spec difftest/specs/00451070_PreprocessDronePaths.json) | reason equivalent path preprocessing has different loop and x87 codegen
// FUNCTION: CARMA2_HW 0x00451070
void C2_HOOK_FASTCALL PreprocessDronePaths(void) {
    int i;
    for (i = 0; i < gCount_drone_path_nodes; i++) {
        tDrone_path_node* node;
        int j;

        node = &gDrone_path_nodes[i];
        for (j = 0; j < node->count_sections; j++) {
            tDrone_path_node_section* section;

            section = &node->sections[j];
            BrVector3Sub(&section->field_0x04, &gDrone_path_nodes[section->node1].position, &node->position);
            section->field_0x1c = BrVector3Length(&section->field_0x04);
            BrVector3Normalise(&section->field_0x10, &section->field_0x04);
        }
    }
}

void C2_HOOK_FASTCALL AllocateAndInitDrones(void) {
    int i;
    int drone_i;

    C2_HOOK_BUG_ON(sizeof(tDrone_spec) != 0x5d8);

    gDrone_specs = BrMemAllocate(gCount_drones * sizeof(tDrone_spec), kMem_drone_specs);
    drone_i = 0;
    for (i = 0; i < gCount_drone_path_nodes; i++) {
        tDrone_path_node* node;

        node = &gDrone_path_nodes[i];
        if (node->type >= 0) {
            InitDroneSpec(&gDrone_specs[drone_i], i);
            gDrone_specs[drone_i].id = drone_i;
            drone_i += 1;
        }
    }
}

// FUNCTION: CARMA2_HW 0x00450bf0
void C2_HOOK_FASTCALL LoadInDronePaths(FILE* pF) {
    char s[256];

    DoNotDprintf("Start of LoadInDronePaths()...");
    for (;;) {
        if (!GetALineAndDontArgue(pF, s)) {
            PDFatalError("Corrupt race text file - No drone path info");
            break;
        }
        if (strcmp(s, "START OF DRONE PATHS") == 0) {
            break;
        }
    }
    gCount_drones = 0;
    gCount_drone_path_nodes = 0;
    if (gNet_mode == eNet_mode_none && !gTraffic_disabled) {
        int version;

        /* version */
        version = GetAnInt(pF);

        if (version > 0) {
            int i;

            if (version != 2) {
                PDFatalError("Drones paths are not version 2");
            }

            C2_HOOK_BUG_ON(sizeof(tDrone_path_node) != 0x134);

            /* n_nodes */
            gCount_drone_path_nodes = GetAnInt(pF);
            if (gCount_drone_path_nodes != 0) {
                gDrone_path_nodes = BrMemAllocate(gCount_drone_path_nodes * sizeof(tDrone_path_node), kMem_drone_paths);
            }
            for (i = 0; i < gCount_drone_path_nodes; i++) {
                br_scalar float_buffer[4];
                tDrone_path_node *node = &gDrone_path_nodes[i];
                int j;

                GetNScalars(pF, 3, float_buffer);
                node->position.v[0] = float_buffer[0];
                node->position.v[1] = float_buffer[1];
                node->position.v[2] = float_buffer[2];

                s[0] = '\0';
                GetAString(pF, s);
                Uppercaseificate(s, s);
                node->type = -1;
                if (strlen(s) == 0) {
                    sprintf(s, "Corrupt race text file - drone type corrupt in drone node %d", i);
                    PDFatalError(s);
                }

                if (strcmp(s, "NONE") != 0) {
                    for (j = 0; j < gCount_drone_forms; j++) {
                        if (strcmp(gDrone_forms[j].name, s) == 0) {
                            node->type = j;
                        }
                    }
                    if (node->type < 0) {
                        char s2[256];

                        sprintf(s2, "ERROR - '%s' no such drone type in drone node %d", s, i);
                        PDFatalError(s2);
                    }
                }
                GetNScalars(pF, 1, float_buffer);
                node->field_0x12e = (int)float_buffer[0];

                C2_HOOK_BUG_ON(CARPOCALYPSE2_ASIZE(node->sections) != 8);

                node->count_sections = GetAnInt(pF);
                if (node->count_sections > CARPOCALYPSE2_ASIZE(node->sections)) {

                    sprintf(s, "ERROR - drone node %d has too many sections", i);
                    PDFatalError(s);
                }

                C2_HOOK_BUG_ON(sizeof(tDrone_path_node_section) != 0x24);
                for (j = 0; j < node->count_sections; j++) {
                    tDrone_path_node_section *section = &node->sections[j];

                    GetNScalars(pF, 4, float_buffer);
                    section->node1 = (int)float_buffer[0];
                    section->node2 = (int)float_buffer[1];
                    section->field_0x21 = (int)float_buffer[2];
                    section->type = (int)float_buffer[3];
                    if (section->type > 7) {
                        PDEnterDebugger("Weird type for drone section");
                    }
                }
                if (node->type >= 0) {
                    /* FIXME: use constant for drone limit */
                    if (gCount_drones >= 200) {
                        sprintf(s, "Too many drones in race (limit %d)", 200);
                        PDFatalError(s);
                    }
                    gCount_drones += 1;
                }
            }
        }
    }
    for (;;) {
        const char *str = GetALineAndDontArgue(pF, s);
        if (str == NULL) {
            break;
        }
        if (strcmp(s, "END OF DRONE PATHS") == 0) {
            break;
        }
    }
    PreprocessDronePaths();
    AllocateAndInitDrones();
    DoNotDprintf("End of LoadInDronePaths(), totals:");
    DoNotDprintf("Nodes: %d", gCount_drone_path_nodes);
}

// FUNCTION: CARMA2_HW 0x004516b0
void C2_HOOK_FASTCALL DoDefaultDroneStateAction(tDrone_spec* pDrone_spec) {

    if (gDrone_state_functions[pDrone_spec->current_state] != NULL) {
        gDrone_state_functions[pDrone_spec->current_state](pDrone_spec, eDrone_state_DEFAULT);
    }
}

void C2_HOOK_FASTCALL NewDroneState(tDrone_spec* pDrone_spec, int pNew_state) {
    DoNotDprintf("NewDroneState() Drone %d, Current state %d, New state %d",
        pDrone_spec->id, pDrone_spec->current_state, pNew_state);
    if (pDrone_spec->current_state != pNew_state) {
        if (gDrone_state_functions[pDrone_spec->current_state] != NULL) {
            gDrone_state_functions[pDrone_spec->current_state](pDrone_spec, eDrone_state_STOP);
        }
        pDrone_spec->time_last_munge = gTime_stamp_for_this_munging;
        pDrone_spec->prev_states[1] = pDrone_spec->prev_states[0];
        pDrone_spec->prev_states[0] = pDrone_spec->current_state;
        pDrone_spec->current_state = pNew_state;
        if (gDrone_state_functions[pNew_state] != NULL) {
            gDrone_state_functions[pNew_state](pDrone_spec, eDrone_state_START);
        }
    }
}

#pragma auto_inline(off)
// FUNCTION: CARMA2_HW 0x00428d40
int C2_HOOK_FASTCALL TestObjectOverlap(tPhysics_object* pCollision_1, tPhysics_object* pCollision_2) {
    tPhysics_shape* shape_2;
    tPhysics_shape* shape_1;

    shape_1 = pCollision_1->shape;
    shape_2 = pCollision_2->shape;
    if (CanPhysicsObjectsCollide(pCollision_1, pCollision_2)
            && BoundsOverlapTest__finteray((br_bounds*)&pCollision_1->field_0xf4, (br_bounds*)&pCollision_2->field_0xf4)
            && shape_1 != NULL) {
        shape_1_loop:
        if (shape_2 == NULL) {
            goto shape_1_next;
        }
        shape_2_loop:
        if (TestObjectOverlapRecurse(pCollision_1, pCollision_2, shape_1, shape_2)
                || TestObjectOverlapRecurse(pCollision_2, pCollision_1, shape_2, shape_1)) {
            return 1;
        }
        shape_2 = shape_2->common.next;
        if (shape_2 != NULL) {
            goto shape_2_loop;
        }
        shape_1_next:
        shape_1 = shape_1->common.next;
        if (shape_1 != NULL) {
            goto shape_1_loop;
        }
        return 0;
    }
    return 0;
}
#pragma auto_inline(on)

int C2_HOOK_FASTCALL DroneHasCollided(tDrone_spec* pDrone_spec) {
    tPhysics_object* collision = gList_collision_infos;
    for (collision = gList_collision_infos; collision != NULL; collision = collision->next) {
        if (&pDrone_spec->collision_info != collision && TestObjectOverlap(&pDrone_spec->collision_info, collision)) {
            return 1;
        }
    }
    return 0;
}

// C2PORT-NONMATCHING: best 35.35% | difftest PASS 2000 trials (spec difftest/specs/0044f980_InitDroneCollisionObject.json) | reason x87-order,stack-layout
// FUNCTION: CARMA2_HW 0x0044f980
void C2_HOOK_FASTCALL InitDroneCollisionObject(tDrone_spec *pDrone_spec) {
    br_bounds3 bnds;
    tPhysics_shape* original_shape;

#ifdef CARPOCALYPSE2_FIX_BUGS
    original_shape = NULL;
#endif

    BrActorToBounds(&bnds, pDrone_spec->actor);
    bnds.min.v[1] += .001f;
    if (pDrone_spec->field_0x46) {
        original_shape = pDrone_spec->collision_info.shape;
    }
    memset(&pDrone_spec->collision_info, 0, sizeof(pDrone_spec->collision_info));
    if (pDrone_spec->field_0x46) {
        pDrone_spec->collision_info.shape = original_shape;
    } else {
        pDrone_spec->collision_info.shape = (tPhysics_shape*)AllocateBoxCollisionShape(kMem_drone_collision_stuff);
        pDrone_spec->collision_info.shape->box.common.bb = bnds;
        pDrone_spec->collision_info.shape->box.common.field_0x1c = bnds;
        pDrone_spec->collision_info.shape->box.common.next = NULL;
        pDrone_spec->field_0x46 = 1;
    }
    pDrone_spec->collision_info.flags_0x238 = 16;
    pDrone_spec->collision_info.owner = pDrone_spec;
    pDrone_spec->collision_info.actor = pDrone_spec->actor;
    pDrone_spec->collision_info.M =  pDrone_spec->form->M;
    BrVector3Set(&pDrone_spec->collision_info.cmpos, .0f, .09f, .0f);
    BrVector3Set(&pDrone_spec->collision_info.field_0x54, .0f, -.4f / WORLD_SCALE, .0f);
    BrMatrix34Copy(&pDrone_spec->collision_info.transform_matrix, &pDrone_spec->actor->t.t.mat);
    pDrone_spec->collision_info.box_face_ref = gFace_num__car - 2;
    pDrone_spec->collision_info.field_0x1a0 = 0x100000;
    FillInShape(pDrone_spec->collision_info.shape);
    UpdateCollisionObject(&pDrone_spec->collision_info);
    GetNewBoundingBox(&pDrone_spec->collision_info.field_0xf4,
        &pDrone_spec->collision_info.bb1,
        &pDrone_spec->collision_info.transform_matrix);
    bnds.max.v[0] -= bnds.min.v[0];
    bnds.max.v[1] -= bnds.min.v[1];
    bnds.max.v[2] -= bnds.min.v[2];
    pDrone_spec->collision_info.I.v[0] = BR_MUL(BR_ADD(BR_SQR(bnds.max.v[2]), BR_SQR(bnds.max.v[1])), pDrone_spec->collision_info.M / 12.f);
    pDrone_spec->collision_info.I.v[1] = BR_MUL(BR_ADD(BR_SQR(bnds.max.v[2]), BR_SQR(bnds.max.v[0])), pDrone_spec->collision_info.M / 12.f);
    pDrone_spec->collision_info.I.v[2] = BR_MUL(BR_ADD(BR_SQR(bnds.max.v[1]), BR_SQR(bnds.max.v[0])), pDrone_spec->collision_info.M / 12.f);
    // FIXME: is this calculation correct?
    pDrone_spec->collision_info.cmpos.v[0] = bnds.min.v[0] + .01f * pDrone_spec->form->center.v[1] * bnds.max.v[0];
    pDrone_spec->collision_info.cmpos.v[1] = bnds.min.v[1] + .01f * pDrone_spec->form->center.v[2] * bnds.max.v[1];
    pDrone_spec->collision_info.cmpos.v[2] = bnds.min.v[2] + .01f * pDrone_spec->form->center.v[0] * bnds.max.v[2];
    if (pDrone_spec->form->type == kDroneType_train) {
        pDrone_spec->collision_info.world_friction = -.75;
    }
    pDrone_spec->collision_info.disable_move_rotate = 1;
    pDrone_spec->collision_info.field_0xed = 1;
    pDrone_spec->collision_info.flags |= 0x40;
    pDrone_spec->collision_info.drivable_on = !!(pDrone_spec->form->flags & 0x8);
    BrVector3SetFloat(&pDrone_spec->collision_info.v, .0f, .0f, .0f);
    BrVector3SetFloat(&pDrone_spec->collision_info.omega, .0f, .0f, .0f);
    BrVector3SetFloat(&pDrone_spec->collision_info.rotate_omega, .0f, .0f, .0f);
    BrVector3SetFloat(&pDrone_spec->collision_info.velocity_car_space, .0f, .0f, .0f);
}

// FUNCTION: CARMA2_HW 0x00451620
void C2_HOOK_FASTCALL CrappyLittleVector3DPrintf(const char* pMessage, br_vector3* pPosition) {
    DoNotDprintf("%d: %s: %3.3f, %3.3f, %3.3f", gFrame, pMessage, pPosition->v[0], pPosition->v[1], pPosition->v[2]);
}

// C2PORT-NONMATCHING: best 36.55% | difftest PASS 2000 trials (spec difftest/specs/004518e0_CheckDroneSensiblePlace.json) | reason x87 geometry and local stack layout
// FUNCTION: CARMA2_HW 0x004518e0
int C2_HOOK_FASTCALL CheckDroneInSensiblePlaceBeforeStartingToProcessTheCuntingThing(tDrone_spec* pDrone) {
    br_bounds3 bnds;
    tPhysics_shape* original_shape;
    tPhysics_object* collision;

    if (gTime_stamp_for_this_munging <= pDrone->last_collide_check + 1000) {
        return 0;
    }

    pDrone->last_collide_check = gTime_stamp_for_this_munging;
    BrActorToBounds(&bnds, pDrone->actor);
    bnds.min.v[1] += .001f;
    if (pDrone->field_0x46) {
        original_shape = pDrone->collision_info.shape;
    }
    memset(&pDrone->collision_info, 0, sizeof(pDrone->collision_info));
    if (pDrone->field_0x46) {
        pDrone->collision_info.shape = original_shape;
    } else {
        pDrone->collision_info.shape = (tPhysics_shape*)AllocateBoxCollisionShape(kMem_drone_collision_stuff);
        pDrone->collision_info.shape->box.common.bb = bnds;
        pDrone->collision_info.shape->box.common.field_0x1c = bnds;
        pDrone->collision_info.shape->box.common.next = NULL;
        pDrone->field_0x46 = 1;
    }
    pDrone->collision_info.flags_0x238 = 16;
    pDrone->collision_info.owner = pDrone;
    pDrone->collision_info.actor = pDrone->actor;
    pDrone->collision_info.M = pDrone->form->M;
    BrVector3Set(&pDrone->collision_info.cmpos, 0.f, .09f, 0.f);
    BrVector3Set(&pDrone->collision_info.field_0x54, 0.f, -.4f / WORLD_SCALE, 0.f);
    BrMatrix34Copy(&pDrone->collision_info.transform_matrix, &pDrone->actor->t.t.mat);
    pDrone->collision_info.box_face_ref = gFace_num__car - 2;
    pDrone->collision_info.field_0x1a0 = 0x100000;
    FillInShape(pDrone->collision_info.shape);
    UpdateCollisionObject(&pDrone->collision_info);
    GetNewBoundingBox(&pDrone->collision_info.field_0xf4,
            &pDrone->collision_info.bb1,
            &pDrone->collision_info.transform_matrix);

    bnds.max.v[0] -= bnds.min.v[0];
    bnds.max.v[1] -= bnds.min.v[1];
    bnds.max.v[2] -= bnds.min.v[2];
    pDrone->collision_info.I.v[0] = BR_MUL(BR_ADD(BR_SQR(bnds.max.v[2]), BR_SQR(bnds.max.v[1])), pDrone->collision_info.M / 12.f);
    pDrone->collision_info.I.v[1] = BR_MUL(BR_ADD(BR_SQR(bnds.max.v[2]), BR_SQR(bnds.max.v[0])), pDrone->collision_info.M / 12.f);
    pDrone->collision_info.I.v[2] = BR_MUL(BR_ADD(BR_SQR(bnds.max.v[1]), BR_SQR(bnds.max.v[0])), pDrone->collision_info.M / 12.f);
    pDrone->collision_info.cmpos.v[0] = bnds.min.v[0] + .01f * pDrone->form->center.v[1] * bnds.max.v[0];
    pDrone->collision_info.cmpos.v[1] = bnds.min.v[1] + .01f * pDrone->form->center.v[2] * bnds.max.v[1];
    pDrone->collision_info.cmpos.v[2] = bnds.min.v[2] + .01f * pDrone->form->center.v[0] * bnds.max.v[2];
    if (pDrone->form->type == kDroneType_train) {
        pDrone->collision_info.world_friction = -.75;
    }
    pDrone->collision_info.disable_move_rotate = 1;
    pDrone->collision_info.field_0xed = 1;
    pDrone->collision_info.flags |= 0x40;
    pDrone->collision_info.drivable_on = !!(pDrone->form->flags & 0x8);
    BrVector3SetFloat(&pDrone->collision_info.v, 0.f, 0.f, 0.f);
    BrVector3SetFloat(&pDrone->collision_info.omega, 0.f, 0.f, 0.f);
    BrVector3SetFloat(&pDrone->collision_info.rotate_omega, 0.f, 0.f, 0.f);
    BrVector3SetFloat(&pDrone->collision_info.velocity_car_space, 0.f, 0.f, 0.f);

    for (collision = gList_collision_infos; collision != NULL; collision = collision->next) {
        if (&pDrone->collision_info != collision && TestObjectOverlap(&pDrone->collision_info, collision)) {
            return 0;
        }
    }
    return 1;
}

// FUNCTION: CARMA2_HW 0x00451650
int C2_HOOK_FASTCALL ReallyAddDroneToPHIL(tDrone_spec* pDrone) {

    if (PHILAddObject(&pDrone->collision_info)) {
        return 0;
    }
    PHILSetObjectProperty(&pDrone->collision_info, 0, 1.0);
    PHILSetObjectProperty(&pDrone->collision_info, 3, 1);
    PHILSetObjectProperty(&pDrone->collision_info, 7, 1);
    PHILSetObjectProperty(&pDrone->collision_info, 6, 1);
    return 1;
}

int C2_HOOK_FASTCALL AddDroneToPHIL(tDrone_spec* pDrone) {

    return ReallyAddDroneToPHIL(pDrone);
}

void C2_HOOK_FASTCALL UnPauseDroneState(tDrone_spec* pDrone) {

    if (gDrone_state_functions[pDrone->current_state] != NULL) {
        gDrone_state_functions[pDrone->current_state](pDrone, eDrone_state_DEFAULT);
    }
}

void C2_HOOK_FASTCALL StartProcessingThisDrone(tDrone_spec* pDrone) {
    tDrone_form* form = pDrone->form;

    if (!gShow_drone_paths && pDrone->field_0x44 == 0 && ((form->flags & 0x4) != 0 || gCount_active_drones < 12))  {

        if (CheckDroneInSensiblePlaceBeforeStartingToProcessTheCuntingThing(pDrone) && AddDroneToPHIL(pDrone)) {

            BrMatrix34Copy(&pDrone->collision_info.transform_matrix, &pDrone->actor->t.t.mat);
            pDrone->field_0x44 = 1;
            if ((pDrone->form->flags & 0x4) == 0) {
                gCount_active_drones += 1;
            }
            UnPauseDroneState(pDrone);
            DoNotDprintf("PROCESSING ON: Frame %d, Drone %d, state %d", gFrame, pDrone->id, pDrone->current_state);
            CrappyLittleVector3DPrintf("    Pos", &pDrone->actor->t.t.translate.t);
        }
    }
}

// FUNCTION: CARMA2_HW 0x0044f700
void C2_HOOK_FASTCALL InitDrones(void) {
    int i;

    C2_HOOK_BUG_ON(sizeof(tDrone_spec) != 1496);

    gDrones_unmodified = 1;
    gCount_rendered_drones = 0;
    gCurrent_selected_drone = 0;
    gINT_006820d4 = 0;
    gINT_006844fc = 0;
    gINT_00681fb0 = 0;

    for (i = 0; i < gCount_drones; i++) {
        tDrone_spec* drone = &gDrone_specs[i];
        tDrone_form* form = drone->form;

        NewDroneState(drone, 1);
        if (form->type == kDroneType_plane) {
            StartProcessingThisDrone(drone);
        }
    }
}

// FUNCTION: CARMA2_HW 0x004c5e70
void C2_HOOK_FASTCALL FreeThingForm(void* pData) {

    BrMemFree(pData);
}

// FUNCTION: CARMA2_HW 0x0044fc10
void C2_HOOK_FASTCALL DisposeDronesRaceStuff(void) {
    int i;

    if (gCount_drones == 0) {
        return;
    }

    for (i = 0; i < gCount_drones; i++) {

        if (gDrone_specs[i].actor->parent != NULL) {
            BrActorRemove(gDrone_specs[i].actor);
        }
        BrActorFree(gDrone_specs[i].actor);
        RemoveDroneFromPHIL(&gDrone_specs[i]);
        if (gDrone_specs[i].field_0x46) {
            FreeThingForm(gDrone_specs[i].collision_info.shape);
            gDrone_specs[i].field_0x46 = 0;
        }

        if (gDrone_specs[i].funk_grooves != NULL) {
            BrMemFree(gDrone_specs[i].funk_grooves);
            gDrone_specs[i].funk_grooves = NULL;
        }
    }

    for (i = 0; i < gCount_drone_forms; i++) {

        if (gDrone_forms[i].field_0x80 != NULL) {
            int j;

            BrMemFree(gDrone_forms[i].field_0x80);
            gDrone_forms[i].field_0x80 = NULL;
            for (j = 0; j < gDrone_forms[i].count_models; j++) {
                BrModelRemove(gDrone_forms[i].models[j]);
                gDrone_forms[i].models[j]->nfaces = 0;
                gDrone_forms[i].models[j]->faces = NULL;
                BrModelFree(gDrone_forms[i].models[j]);
            }
            if (gDrone_forms[i].models != NULL) {
                BrMemFree(gDrone_forms[i].models);
                gDrone_forms[i].models = NULL;
            }
        }
    }
    ClearOutStorageSpace(&gDroneStorage);
    BrMemFree(gDrone_specs);
    gDrone_specs = NULL;
    gCount_drones = 0;
    BrMemFree(gDrone_path_nodes);
    gDrone_path_nodes = NULL;
    gCount_drone_path_nodes = 0;
}

#pragma auto_inline(off)
// C2PORT-NONMATCHING: best 69.57% | difftest PASS 2000 trials (spec difftest/specs/004020e0_MakeAISimpleEditSectionHere.json) | reason VC5 x87 scheduling and register allocation
// FUNCTION: CARMA2_HW 0x004020e0
void C2_HOOK_FASTCALL MakeAISimpleEditSectionHere(br_model* pModel, int pVert_index, int pFace_index, tDrone_path_node* pNode, br_vector3* pPos, br_material* pMaterial1, br_material* pMaterial2) {
    float x1;
    float z1;
    float x2;
    float z2;
    float node_y;
    float pos_y;
    int offset;
    volatile tU32* value;

    x1 = pNode->position.v[0];
    z1 = pNode->position.v[2];
    node_y = pNode->position.v[1] - gFLOAT_00589318;
    x2 = pPos->v[0];
    z2 = pPos->v[2];
    pos_y = pPos->v[1] - gFLOAT_00589318;

    offset = pVert_index * 0x28;
    *(float*)((tU8*)pModel->vertices + offset) = x1;
    *(float*)((tU8*)pModel->vertices + offset + 4) = node_y;
    *(float*)((tU8*)pModel->vertices + offset + 8) = z1;
    value = (tU32*)((tU8*)pModel->vertices + offset);
    *value = *value;
    *(float*)((tU8*)pModel->vertices + offset + 4) = *(float*)((tU8*)pModel->vertices + offset + 4) - gFLOAT_0058931c;
    value = (tU32*)((tU8*)pModel->vertices + offset + 8);
    *value = *value;

    offset = (pVert_index + 1) * 0x28;
    *(float*)((tU8*)pModel->vertices + offset) = x2;
    *(float*)((tU8*)pModel->vertices + offset + 4) = pos_y;
    *(float*)((tU8*)pModel->vertices + offset + 8) = z2;
    value = (tU32*)((tU8*)pModel->vertices + offset);
    *value = *value;
    *(float*)((tU8*)pModel->vertices + offset + 4) = *(float*)((tU8*)pModel->vertices + offset + 4) - gFLOAT_0058931c;
    value = (tU32*)((tU8*)pModel->vertices + offset + 8);
    *value = *value;

    offset = (pVert_index + 2) * 0x28;
    *(float*)((tU8*)pModel->vertices + offset) = x1;
    *(float*)((tU8*)pModel->vertices + offset + 4) = node_y;
    *(float*)((tU8*)pModel->vertices + offset + 8) = z1;
    value = (tU32*)((tU8*)pModel->vertices + offset);
    *value = *value;
    *(float*)((tU8*)pModel->vertices + offset + 4) = *(float*)((tU8*)pModel->vertices + offset + 4) - gFLOAT_00589320;
    value = (tU32*)((tU8*)pModel->vertices + offset + 8);
    *value = *value;

    offset = (pVert_index + 3) * 0x28;
    *(float*)((tU8*)pModel->vertices + offset) = x2;
    *(float*)((tU8*)pModel->vertices + offset + 4) = pos_y;
    *(float*)((tU8*)pModel->vertices + offset + 8) = z2;
    value = (tU32*)((tU8*)pModel->vertices + offset);
    *value = *value;
    *(float*)((tU8*)pModel->vertices + offset + 4) = *(float*)((tU8*)pModel->vertices + offset + 4) - gFLOAT_00589320;
    value = (tU32*)((tU8*)pModel->vertices + offset + 8);
    *value = *value;

    offset = pFace_index * 0x28;
    *(tS16*)((tU8*)pModel->faces + offset) = pVert_index + 1;
    *(tS16*)((tU8*)pModel->faces + offset + 2) = pVert_index + 3;
    *(tS16*)((tU8*)pModel->faces + offset + 4) = pVert_index + 2;
    *(tU16*)((tU8*)pModel->faces + offset + 6) = 0xffff;
    *(tU32*)((tU8*)pModel->faces + offset + 8) = (tU32)pMaterial1;

    offset = (pFace_index + 1) * 0x28;
    *(tS16*)((tU8*)pModel->faces + offset) = pVert_index;
    *(tS16*)((tU8*)pModel->faces + offset + 2) = pVert_index + 1;
    *(tS16*)((tU8*)pModel->faces + offset + 4) = pVert_index + 2;
    *(tU16*)((tU8*)pModel->faces + offset + 6) = 0xffff;
    *(tU32*)((tU8*)pModel->faces + offset + 8) = (tU32)pMaterial2;
}
#pragma auto_inline(on)

// FUNCTION: CARMA2_HW 0x00451e70
void C2_HOOK_FASTCALL DoDroneFunkyGroovyThings(tDrone_spec *pDrone) {
    float delta_time;
    float flt_unk0;
    float flt_unk1;
    int left_turn;
    int i;

    if (gAction_replay_mode) {
        delta_time = gFrame_period / 1000.f;
    } else {
        delta_time = gDrone_delta_time;
    }
    if (gAction_replay_mode) {
        flt_unk0 = pDrone->field_0xe0;
        flt_unk1 = pDrone->field_0xe4;
        if (flt_unk1 < 0.f) {
            flt_unk1 = -flt_unk1;
            left_turn = 0;
        } else {
            left_turn = 1;
        }
    } else {
        flt_unk0 = pDrone->field_0x74;
        flt_unk1 = pDrone->field_0x48;
        left_turn = pDrone->left_turn;
    }
    if (pDrone->funk_grooves == NULL) {
        return;
    }
    if (!gAction_replay_mode && (pDrone->current_state == 3 || pDrone->current_state == 4)) {
        return;
    }
    for (i = 0; i < pDrone->funk_grooves->count; i++) {
        tFunk_groove* groove = &pDrone->funk_grooves->items[i];

        switch (groove->type) {
        case 0: /* steering */
            {
                float angle;
                if (groove->spinny.speed_control) {
                    angle = delta_time * flt_unk1 / groove->spinny.omega;
                } else {
                    angle = 0.f;
                }
                if (!groove->spinny.reverse) {
                    angle = -angle;
                }
                switch (groove->spinny.axis) {
                case 0:
                    BrMatrix34PreRotateX(&groove->actor->t.t.mat, (br_angle)(angle * 65536.f));
                    break;
                case 1:
                    BrMatrix34PreRotateY(&groove->actor->t.t.mat, (br_angle)(angle * 65536.f));
                    break;
                case 2:
                    BrMatrix34PreRotateZ(&groove->actor->t.t.mat, (br_angle)(angle * 65536.f));
                    break;
                }
            }
            break;
        case 1: /* spinning */
            {
                float f;
                float factor;
                float angle;
                if (gAction_replay_mode) {
                    if (pDrone->field_0xe8 < 0) {
                        f = 0;
                    } else {
                        f = pDrone->field_0xe8;
                    }
                    if (f > 10.f) {
                        f = 0.f;
                    } else if (pDrone->field_0xe8 < 0.f) {
                        f = (10.f - 0.f) * 0.014285714f;
                    } else {
                        f = (10.f - pDrone->field_0xe8) * 0.014285714f;
                    }
                } else {
                    if (pDrone->field_0xdc == 2) {
                        if (pDrone->h_radius < 0.f) {
                            f = 0.f;
                        } else {
                            f = pDrone->h_radius;
                        }
                        if (f > 10.f) {
                            f = 0.f;
                        } else if (pDrone->h_radius < 0.f) {
                            f = (10.f - 0.f) * 0.014285714f;
                        } else {
                            f = (10.f - pDrone->h_radius) * 0.014285714f;
                        }
                    } else {
                        f = 0.0;
                    }
                }
                if (flt_unk0 < .5f) {
                    factor = flt_unk0;
                } else {
                    factor = 1.f - flt_unk0;
                }
                angle = 2 * factor * f;
                if (groove->steering.reverse) {
                    angle = -angle;
                }
                if (left_turn) {
                    angle = -angle;
                }
                BrVector3Set((br_vector3*)groove->actor->t.t.mat.m[0], 1.f, 0.f, 0.f);
                BrVector3Set((br_vector3*)groove->actor->t.t.mat.m[1], 0.f, 1.f, 0.f);
                BrVector3Set((br_vector3*)groove->actor->t.t.mat.m[2], 0.f, 0.f, 1.f);
                BrMatrix34PreRotateY(&groove->actor->t.t.mat, (br_angle)(angle * 65536.f));
                if (pDrone->field_0xdc == 2) {
                    DoNotDprintf("STEERING GROOVE: rot %f, h_radius %f, reverse %d, left_turn %d",
                        angle, pDrone->h_radius, groove->steering.reverse, pDrone->left_turn);
                }
            }
            break;
        }
    }
}

void C2_HOOK_FASTCALL CrappyLittleDrivingStateInfoDprintf(void) {
}

int C2_HOOK_FASTCALL DroneOrientationChanged(tDrone_spec* pDrone, float pDot) {
    br_actor* actor;

    actor = pDrone->actor;

    if (BrVector3Dot((br_vector3*)pDrone->collision_info.transform_matrix.m[0], (br_vector3*)actor->t.t.mat.m[0]) < pDot) {
        return 1;
    }
    if (BrVector3Dot((br_vector3*)pDrone->collision_info.transform_matrix.m[1], (br_vector3*)actor->t.t.mat.m[1]) < pDot) {
        return 1;
    }
    if (BrVector3Dot((br_vector3*)pDrone->collision_info.transform_matrix.m[2], (br_vector3*)actor->t.t.mat.m[2]) < pDot) {
        return 1;
    }
    return 0;
}

// C2PORT-NONMATCHING: best 45.00% | difftest PASS 2000 trials (spec difftest/specs/00451ca0_ProcessThisDrone.json) | reason restored orientation-change OR displacement recovery; VC5 helper and debug branch layout differs
// FUNCTION: CARMA2_HW 0x00451ca0
void C2_HOOK_FASTCALL ProcessThisDrone(int pIndex) {
    tDrone_spec* drone;

    drone = &gDrone_specs[pIndex];
    BrVector3Copy(&drone->pos, &drone->actor->t.t.translate.t);
    if (gDrone_state_functions[drone->current_state] != NULL) {
        gDrone_state_functions[drone->current_state](drone, eDrone_state_RUN);
    }
    if (drone->field_0x45) {
        DoDroneFunkyGroovyThings(drone);
    }
    BrVector3Sub(&drone->field_0x18, &drone->actor->t.t.translate.t, &drone->pos);
    if (drone->field_0x44 && (DroneOrientationChanged(drone, .92f) || BrVector3Length(&drone->field_0x18) > 1.f)) {
        BrMatrix34Copy(&drone->collision_info.transform_matrix, &drone->actor->t.t.mat);
        DoNotDprintf("REASSERTING OBJECT MATRIX: v length %f, Frame %d, Drone %d, state %d: ",
            BrVector3Length(&drone->field_0x18), gFrame, drone->id, drone->current_state);
        if (drone->current_state == 2) {
            CrappyLittleDrivingStateInfoDprintf();
        }
    }
    BrVector3InvScale(&drone->field_0x18, &drone->field_0x18, gDrone_delta_time);
}

// FUNCTION: CARMA2_HW 0x00452ba0
int C2_HOOK_FASTCALL InitialiseEditModelsEtc(void) {
    int uVar1;
    tU16* puVar2;
    tS16* psVar6;
    int iVar4;
    int iVar7;
    int iVar8;
    int iVar5;
    int local_c;
    int local_8;
    int local_4;
    tU8 bVar3;
    tU32 uVar9;
    tU32 uVar10;
    tU32 uVar11;
    br_material* material1;
    br_material* material2;
    tDrone_path_node* node;
    br_vector3* other_position;

    if (gStatic_drone_path_model_actor == NULL) {
        gStatic_drone_path_model_actor = BrActorAllocate(BR_ACTOR_MODEL, NULL);
        BrActorAdd(gNon_track_actor, gStatic_drone_path_model_actor);
    }
    if (gDrone_path_model_actor == NULL) {
        gDrone_path_model_actor = BrActorAllocate(BR_ACTOR_MODEL, NULL);
        BrActorAdd(gNon_track_actor, gDrone_path_model_actor);
    }
    if (gStatic_drone_path_model == NULL) {
        gStatic_drone_path_model = BrModelAllocate("StaticDronePathModel", 3, 1);
        gStatic_drone_path_model->flags |= BR_MODF_DONT_WELD | BR_MODF_KEEP_ORIGINAL | BR_MODF_GENERATE_TAGS;
        BrModelAdd(gStatic_drone_path_model);
    }
    if (gElasticatey_drone_path_model == NULL) {
        gElasticatey_drone_path_model = BrModelAllocate("ElasticateyDronePathModel", 3, 1);
        gElasticatey_drone_path_model->flags |= BR_MODF_DONT_WELD | BR_MODF_KEEP_ORIGINAL | BR_MODF_GENERATE_TAGS;
        BrModelAdd(gElasticatey_drone_path_model);
    }
    if (gStatic_drone_path_model_actor == NULL || gDrone_path_model_actor == NULL || gStatic_drone_path_model == NULL || gElasticatey_drone_path_model == NULL) {
        return 0;
    }

    gStatic_drone_path_model_actor->model = gStatic_drone_path_model;
    gStatic_drone_path_model_actor->type = BR_ACTOR_MODEL;
    gStatic_drone_path_model_actor->render_style = gCount_drone_path_nodes != 0 ? BR_RSTYLE_FACES : BR_RSTYLE_NONE;
    gDrone_path_model_actor->model = gElasticatey_drone_path_model;
    gDrone_path_model_actor->type = BR_ACTOR_MODEL;
    gDrone_path_model_actor->render_style = gDrone_paths_elasticating != 0 ? BR_RSTYLE_FACES : BR_RSTYLE_NONE;

    FUN_00452f40(gElasticatey_drone_path_model, 2, 4);
    iVar7 = gCount_drone_path_nodes * 8;
    iVar8 = gCount_drone_path_nodes * 12;
    if (0 < gCount_drone_path_nodes) {
        puVar2 = (tU16*)((tU8*)gDrone_path_nodes + 0x12c);
        iVar4 = gCount_drone_path_nodes;
        do {
            uVar1 = *puVar2;
            if (uVar1 > 0) {
                iVar7 += uVar1 * 4;
                iVar8 += uVar1 * 2;
            }
            puVar2 += 0x9a;
            iVar4--;
        } while (iVar4 != 0);
    }
    if (iVar7 > gStatic_drone_path_model_vertex_capacity || iVar8 > gStatic_drone_path_model_face_capacity) {
        FUN_00452f40(gStatic_drone_path_model, iVar8, iVar7);
        gStatic_drone_path_model_vertex_capacity = iVar7;
        gStatic_drone_path_model_face_capacity = iVar8;
    } else {
        gStatic_drone_path_model->nvertices = (br_uint_16)iVar7;
        gStatic_drone_path_model->nfaces = (br_uint_16)iVar8;
    }

    iVar4 = 0;
    iVar8 = 0;
    iVar7 = 0;
    if (0 < gCount_drone_path_nodes) {
        node = gDrone_path_nodes;
        do {
            if (iVar7 != gSelected_edit_drone_path) {
                uVar9 = (tU32)gMat_dk_grn;
                uVar10 = (tU32)gMat_md_grn;
                uVar11 = (tU32)gMat_lt_grn;
                if ((node->field_0x12e & 1) != 0) {
                    uVar9 = (tU32)gMat_dk_yel;
                    uVar10 = (tU32)gMat_md_yel;
                    uVar11 = (tU32)gMat_lt_yel;
                }
            } else {
                uVar9 = (tU32)gMat_dk_turq;
                uVar10 = (tU32)gMat_lt_turq;
                uVar11 = (tU32)gMat_lt_turq;
            }
            BuildDronePathNodeMesh(gStatic_drone_path_model, iVar8, iVar4, &node->position, uVar9, uVar10, uVar11);
            iVar4 += 0xc;
            iVar8 += 8;
            iVar7++;
            node++;
        } while (iVar7 < gCount_drone_path_nodes);
    }

    local_4 = 0;
    if (0 < gCount_drone_path_nodes) {
        local_8 = 0;
        iVar5 = (int)gDrone_path_nodes;
        do {
            local_c = 0;
            node = (tDrone_path_node*)(iVar5 + local_8);
            psVar6 = (tS16*)((tU8*)node + 0xc);
            while (1) {
                bVar3 = node->field_0x12e & 1;
                if (bVar3 != 0) {
                    uVar1 = 1;
                } else {
                    uVar1 = node->count_sections;
                }
                if (local_c >= uVar1) {
                    break;
                }
                if (bVar3 == 0 || *psVar6 >= 0) {
                    if (bVar3 != 0) {
                        material1 = gMat_dk_yel;
                        material2 = gMat_lt_yel;
                    } else {
                        material1 = gMat_dk_grn;
                        material2 = gMat_lt_grn;
                    }
                    other_position = &gDrone_path_nodes[*psVar6].position;
                    MakeAISimpleEditSectionHere(gStatic_drone_path_model, iVar8, iVar4, node, other_position, material1, material2);
                    iVar8 += 4;
                    iVar4 += 2;
                    iVar5 = (int)gDrone_path_nodes;
                }
                local_c++;
                psVar6 += 0x12;
            }
            local_4++;
            local_8 += 0x134;
        } while (local_4 < gCount_drone_path_nodes);
    }

    if (iVar8 != 0) {
        BrModelUpdate(gStatic_drone_path_model, BR_MODU_ALL);
        WriteOutDronePaths();
        return 1;
    }
    gStatic_drone_path_model_actor->render_style = BR_RSTYLE_NONE;
    WriteOutDronePaths();
    return 1;
}
#pragma auto_inline(off)
// FUNCTION: CARMA2_HW 0x00452f40
void C2_HOOK_FASTCALL FUN_00452f40(br_model* pModel, int pFace_count, int pVertex_count) {
    br_vertex* new_vertices;
    br_face* new_faces;
    int vertex_size;
    int face_size;
    int offset;
    int i;

    vertex_size = pVertex_count * sizeof(br_vertex);
    new_vertices = BrResAllocate(pModel, vertex_size, BR_MEMORY_VERTICES);
    FUN_00528130((br_uint_32*)new_vertices, 0, vertex_size / sizeof(br_uint_32));
    if (pModel->nvertices != 0) {
        i = 0;
        offset = 0;
        while (i < (pModel->nvertices < pVertex_count ? pModel->nvertices : pVertex_count)) {
            memcpy(&new_vertices[i], &pModel->vertices[i], sizeof(br_vertex));
            i++;
            offset += sizeof(br_vertex);
        }
        BrResRemove(pModel->vertices);
        BrResFree(pModel->vertices);
    }
    pModel->nvertices = (br_uint_16)pVertex_count;
    pModel->vertices = new_vertices;

    face_size = pFace_count * sizeof(br_face);
    new_faces = BrResAllocate(pModel, face_size, BR_MEMORY_FACES);
    FUN_00528130((br_uint_32*)new_faces, 0, face_size / sizeof(br_uint_32));
    if (pModel->nfaces != 0) {
        i = 0;
        offset = 0;
        while (i < (pModel->nfaces < pFace_count ? pModel->nfaces : pFace_count)) {
            memcpy(&new_faces[i], &pModel->faces[i], sizeof(br_face));
            i++;
            offset += sizeof(br_face);
        }
        BrResRemove(pModel->faces);
        BrResFree(pModel->faces);
    }
    pModel->nfaces = (br_uint_16)pFace_count;
    pModel->faces = new_faces;
}
#pragma auto_inline(on)

void C2_HOOK_FASTCALL UpdateEditModels(void) {

    if (gDrone_path_model_actor != NULL && gElasticatey_drone_path_model != NULL && gDrone_paths_elasticating && gSelected_drone_path_node_index >= 0) {
        MakeAISimpleEditSectionHere(gElasticatey_drone_path_model, 0, 0,
            &gDrone_path_nodes[gSelected_drone_path_node_index],
            &gProgram_state.current_car.car_master_actor->t.t.translate.t,
            gMat_dk_grn, gMat_lt_grn);
        BrModelUpdate(gElasticatey_drone_path_model, BR_MATU_ALL);
    }
    if (gSelected_edit_drone_path >= 0 && gTime_stamp_for_this_munging > gNext_drone_edit_path_munge) {
        gSelected_edit_drone_path = -1;
        InitialiseEditModelsEtc();
    }
    if (gSelected_drone_path_index >= 0) {
        if (gTime_stamp_for_this_munging % 1000 <= 700) {
            gDrone_specs[gSelected_drone_path_index].actor->render_style = BR_RSTYLE_FACES;
        } else {
            gDrone_specs[gSelected_drone_path_index].actor->render_style = BR_RSTYLE_BOUNDING_FACES;
        }
    }
}

void C2_HOOK_FASTCALL DoDroneDistanceChecks(tDrone_spec* pDrone) {

    if (gTrack_drone_min_y - 50 > pDrone->actor->t.t.translate.t.v[1]) {
        NewDroneState(pDrone, 5);
    } else {
        int process_drone;

        CalcRenderBoundsCentre();
        process_drone = gDrone_form_within_rendering_distance_functions[pDrone->form->type](&pDrone->actor->t.t.translate.t);
#ifndef CARPOCALYPSE2_MATCHING
        { static int force = -1; if (force < 0) { const char* e = getenv("C2_DRONELOG"); force = e != NULL && e[0] == '2'; }
          if (force) process_drone = 1; } /* test only: every drone in range */
#endif
        pDrone->field_0x45 = process_drone;
        if (!process_drone) {
            if (pDrone->form->flags & 0x4) {
                process_drone = 1;
            } else {
                process_drone = gDrone_form_within_processing_distance_functions[pDrone->form->type](&pDrone->actor->t.t.translate.t);
            }
        }
        if (!process_drone) {
            StopProcessingThisDrone(pDrone, 0);
        } else if (!pDrone->field_0x45 || gFirst_drone_processing) {
            StartProcessingThisDrone(pDrone);
        }
        if (pDrone->field_0x45) {
            StartRenderingThisDrone(pDrone);
        } else {
            StopRenderingThisDrone(pDrone);
        }
    }
}

#ifndef CARPOCALYPSE2_MATCHING
/* port diagnostics: C2_DRONELOG=1 logs every drone's state/position every 2 s (DIAGNOST.TXT) */
static void C2LogDrones(void) {
    static int enabled = -1;
    static tU32 last;
    int i;
    if (enabled < 0) enabled = getenv("C2_DRONELOG") != NULL;
    if (!enabled || PDGetTotalTime() - last < 2000) return;
    last = PDGetTotalTime();
    dr_dprintf("DRONES count=%d unmodified=%d rendered=%d", gCount_drones, gDrones_unmodified, gCount_rendered_drones);
    for (i = 0; i < gCount_drones; i++) {
        tDrone_spec* d = &gDrone_specs[i];
        dr_dprintf("DRONE %d %.12s type=%d flags=%x state=%d proc=%d render=%d pos=%.1f,%.1f,%.1f speed=%.2f",
            i, d->form->name, d->form->type, d->form->flags, d->current_state, d->field_0x44, d->field_0x45,
            d->actor->t.t.translate.t.v[0], d->actor->t.t.translate.t.v[1], d->actor->t.t.translate.t.v[2], d->field_0x4c);
    }
}
#endif

// FUNCTION: CARMA2_HW 0x004512f0
void C2_HOOK_FASTCALL DoDronePerGameFrameStuff(void) {

#ifndef CARPOCALYPSE2_MATCHING
    C2LogDrones();
#endif
    UpdateEditModels();
    gINT_006844fc = 0;
    gINT_006820d4 = 0;
    if (gDrones_unmodified) {
        int i;

        for (i = 0; i < gCount_drones; i++) {
            tDrone_spec *drone = &gDrone_specs[i];

            DoDroneDistanceChecks(drone);
            if (drone->current_state != 5) {
                ProcessThisDrone(i);
            }
            DoNotDprintf("FINISHED processing Drone %d, state %d", drone->id, drone->current_state);
        }
    }
}

// FUNCTION: CARMA2_HW 0x004516d0
void C2_HOOK_FASTCALL StopRenderingThisDrone(tDrone_spec* pDrone_spec) {
    if (pDrone_spec->actor->render_style == BR_RSTYLE_FACES) {
        DoNotDprintf("STOP RENDERING: %d", pDrone_spec->id);
        gCount_rendered_drones -= 1;
        pDrone_spec->actor->render_style = BR_RSTYLE_NONE;
        PipeSingleDroneRender(pDrone_spec, 0);
    }
}

void C2_HOOK_FASTCALL RemoveDroneFromPHIL(tDrone_spec* pDrone) {
    ReallyRemoveDroneFromPHIL(pDrone);
}

void C2_HOOK_FASTCALL ReallyRemoveDroneFromPHIL(tDrone_spec* pDrone) {
    PHILRemoveObject(&pDrone->collision_info);
}

void C2_HOOK_FASTCALL PauseDroneState(tDrone_spec* pDrone) {
    if (gDrone_state_functions[pDrone->current_state] != NULL) {
        gDrone_state_functions[pDrone->current_state](pDrone, 2);
    }
}

// FUNCTION: CARMA2_HW 0x00451710
void C2_HOOK_FASTCALL StopProcessingThisDrone(tDrone_spec* pDrone, int pForce) {

    if (pDrone->field_0x44) {
        if (pForce || (!(pDrone->form->flags & 0x4) && pDrone->current_state != 3 && gCount_active_drones > 0)) {
            pDrone->field_0x44 = 0;
            gCount_active_drones -= 1;
            StopRenderingThisDrone(pDrone);
            RemoveDroneFromPHIL(pDrone);
            PauseDroneState(pDrone);
            DoNotDprintf("PROCESSING OFF: Frame %d, Drone %d, state %d", gFrame, pDrone->id, pDrone->current_state);
            CrappyLittleVector3DPrintf("     Pos", &pDrone->actor->t.t.translate.t);
        }
    }
}

void C2_HOOK_FASTCALL ResetDroneModel(tDrone_spec* pDrone) {

    C2_HOOK_BUG_ON(sizeof(pDrone->form->field_0x80[0]) != 1);

    if (pDrone->field_0xf4 >= 0) {
        ResetDroneCrushyModel(gDroneStorage.models[pDrone->form->model_index],
            pDrone->form->models[pDrone->field_0xf4]);
        pDrone->form->field_0x80[pDrone->field_0xf4] = 0;
        pDrone->field_0xf4 = -1;
        pDrone->model_actor->model = gDroneStorage.models[pDrone->form->model_index];
    }
}

void C2_HOOK_FASTCALL SemiInitDroneSpec(tDrone_spec* pDrone) {

    DoNotDprintf("SemiInitDroneSpec() - REINITIALISING DRONE SPEC");
    pDrone->field_0xa_pathnode_id = pDrone->field_0x8_pathnode_id;
    pDrone->field_0xe = -1;
    pDrone->field_0xc = -1;
    pDrone->field_0x14 = 0;
    pDrone->field_0x10 = 0;
    BrVector3Set(&pDrone->field_0x18, 0.f, 0.f, 0.f);
    BrVector3Copy(&pDrone->pos, &gDrone_path_nodes[pDrone->field_0xa_pathnode_id].position);
    pDrone->field_0xdc = 0;
    pDrone->field_0xe4 = 1.0;
    pDrone->field_0x48 = 1.0;
    ResetDroneModel(pDrone);
    pDrone->field_0x45 = gDrone_form_within_rendering_distance_functions[pDrone->form->type](&pDrone->actor->t.t.translate.t);
    pDrone->field_0x5d4 = 0;
    PipeDroneMatrix(pDrone);
}

// FUNCTION: CARMA2_HW 0x0044cc70
void C2_HOOK_FASTCALL DroneStateFuncReset(tDrone_spec* pDrone, tDroneStateFuncState state) {

    switch (state) {
    case eDrone_state_START:
        DoNotDprintf("DroneStateFuncReset() START");
        StopRenderingThisDrone(pDrone);
        StopProcessingThisDrone(pDrone, 1);
        SemiInitDroneSpec(pDrone);
        BrVector3Copy(&pDrone->actor->t.t.translate.t, &gDrone_path_nodes[pDrone->field_0x8_pathnode_id].position);
        break;
    case eDrone_state_RUN:
        DoNotDprintf("DroneStateFuncReset() RUN");
        if (!gShow_drone_paths) {
            NewDroneState(pDrone,2);
        }
        break;
    case eDrone_state_STOP:
        DoNotDprintf("DroneStateFuncReset() STOP");
        break;
    default:
        break;
    }
}

// C2PORT-NONMATCHING: best 43.87% | difftest PASS 2000 trials (spec difftest/specs/0044e410_AdvanceDroneSection.json) | reason stack/register allocation of the -1 constants and the IRandomBetween arg, not logic
// FUNCTION: CARMA2_HW 0x0044e410
static int C2_HOOK_FASTCALL AdvanceDroneSection(tDrone_spec* pDrone) {
    tDrone_path_node* node;
    tDrone_path_node_section* section;
    int pick;

    if (pDrone->field_0xc < 0) {
        node = &gDrone_path_nodes[pDrone->field_0xa_pathnode_id];
        if (node->count_sections != 0) {
            pick = IRandomBetween(0, node->count_sections - 1);
            pDrone->field_0x10 = &node->sections[pick];
        } else {
            pDrone->field_0x14 = 0;
            pDrone->field_0x10 = 0;
            pDrone->field_0xc = -1;
            pDrone->field_0xa_pathnode_id = -1;
        }
    } else {
        pDrone->field_0xa_pathnode_id = pDrone->field_0xc;
        pDrone->field_0x10 = pDrone->field_0x14;
    }

    section = pDrone->field_0x10;
    if (section != NULL) {
        pDrone->field_0xc = section->node1;
    } else {
        pDrone->field_0xc = -1;
    }
    if (pDrone->field_0xc < 0) {
        return 0;
    }

    node = &gDrone_path_nodes[pDrone->field_0xc];
    if (node->count_sections != 0) {
        pick = IRandomBetween(0, node->count_sections - 1);
        pDrone->field_0x14 = &node->sections[pick];
        pDrone->field_0xe = pDrone->field_0x14->node1;
        return 1;
    }
    pDrone->field_0x14 = 0;
    pDrone->field_0xe = -1;
    return 1;
}

// FUNCTION: CARMA2_HW 0x0044dac0
static void C2_HOOK_FASTCALL CalculateDrivingInfo(tDrone_spec* pDrone) {
    tDrone_form* form;
    float gap;
    float min_gap;
    float slope;
    float len_a_sq;
    float len_b_sq;
    float len_a;
    float len_b;
    float len_c;
    float sin_turn;
    float cos_turn;
    float len;
    float half_tan;
    float q;
    float max_offset;
    float cos_angle;
    float x;
    float z;
    int left_turn;
    br_angle tilt;
    br_vector3 a;
    br_vector3 b;
    br_vector3 n;
    br_vector3 axis;
    br_vector3 ta;
    br_vector3 tb;
    br_matrix34* to_flat;

    form = pDrone->form;
    if (form->type == 1) {
        min_gap = 0.1f;
        gap = 3.0f;
    } else {
        min_gap = 0.02f;
        gap = 0.5f;
    }
    pDrone->field_0xe0 = 0.f;
    pDrone->field_0x74 = 0.f;
    pDrone->field_0x68 = 1000.f;
    pDrone->corner_offset = 0.f;
    if (pDrone->field_0x14 != 0 && (form->flags & 1) != 0) {
        /* arc in the plane of (previous node, corner node, next node), tangent to both sections */
        BrVector3Sub(&a, &gDrone_path_nodes[pDrone->field_0xa_pathnode_id].position, &gDrone_path_nodes[pDrone->field_0xc].position);
        BrVector3Sub(&b, &gDrone_path_nodes[pDrone->field_0xe].position, &gDrone_path_nodes[pDrone->field_0xc].position);
        BrVector3Cross(&n, &b, &a);
        if (n.v[1] < 0.f) {
            BrVector3Negate(&n, &n);
        }
        len = (float)sqrt(n.v[0] * n.v[0] + n.v[1] * n.v[1] + n.v[2] * n.v[2]);
        if (len > 2.384185791015625e-07f) {
            BrVector3Scale(&n, &n, 1.f / len);
        } else {
            BrVector3Set(&n, 1.f, 0.f, 0.f);
        }
        axis.v[0] = -n.v[2];
        axis.v[1] = 0.f;
        axis.v[2] = n.v[0];
        len = (float)sqrt(axis.v[0] * axis.v[0] + axis.v[2] * axis.v[2]);
        if (len > 2.384185791015625e-07f) {
            axis.v[0] = axis.v[0] / len;
            axis.v[2] = axis.v[2] / len;
        } else {
            BrVector3Set(&axis, 1.f, 0.f, 0.f);
        }
        cos_angle = n.v[1] > 1.f ? 1.f : n.v[1];
        tilt = (br_angle)(int)(acos(cos_angle) * 10430.378350470453);
        slope = (float)(tilt * 9.587379924285257e-05);
        if (form->type != 1 && form->type != 3) {
            q = slope;
            if (q > 3.141592653589793) {
                q = 0.f;
            }
            if (q > 1.5707963267948966) {
                q = (float)(3.141592653589793 - q);
            }
            gap = (float)(1.0 - q * 0.6366197723675814) * (gap - min_gap) + min_gap;
        }
        to_flat = (br_matrix34*)&pDrone->field_0x78;
        BrMatrix34Rotate(to_flat, tilt, &axis);
        BrMatrix34LPInverse(&pDrone->corner_matrix, to_flat);
        BrMatrix34ApplyV(&ta, &a, to_flat);
        BrMatrix34ApplyV(&tb, &b, to_flat);
        len_a_sq = ta.v[0] * ta.v[0] + ta.v[2] * ta.v[2];
        len_b_sq = tb.v[0] * tb.v[0] + tb.v[2] * tb.v[2];
        if (len_a_sq != 0.f && len_b_sq != 0.f) {
            cos_turn = ta.v[0] * tb.v[0] + ta.v[2] * tb.v[2];
            sin_turn = tb.v[0] * ta.v[2] - ta.v[0] * tb.v[2];
            len = (float)sqrt(cos_turn * cos_turn + sin_turn * sin_turn);
            if (len > 2.384185791015625e-07f) {
                cos_turn = cos_turn / len;
                sin_turn = sin_turn / len;
            } else {
                cos_turn = 1.f;
                sin_turn = 0.f;
            }
            if (sin_turn > 0.f) {
                left_turn = 1;
            } else {
                left_turn = 0;
                sin_turn = -sin_turn;
            }
            if (sin_turn >= 0.04f) {
                half_tan = sin_turn / (cos_turn + 1.f);
                q = (cos_turn * gap + gap) / sin_turn;
                pDrone->corner_offset = (float)sqrt((half_tan * half_tan * gap + 2.f * q * half_tan - gap) * gap)
                    + half_tan * gap + q;
                max_offset = pDrone->corner_offset * pDrone->corner_offset * 9.f;
                if (max_offset > len_a_sq) {
                    pDrone->corner_offset = (float)sqrt(len_a_sq) * 0.33333334f;
                }
                max_offset = pDrone->corner_offset * pDrone->corner_offset * 9.f;
                if (max_offset > len_b_sq) {
                    pDrone->corner_offset = (float)sqrt(len_b_sq) * 0.33333334f;
                }
                pDrone->field_0x68 = half_tan * pDrone->corner_offset;
                if (left_turn) {
                    pDrone->field_0x54 = tb.v[0] * pDrone->corner_offset - tb.v[2] * pDrone->field_0x68;
                    pDrone->field_0x58 = tb.v[0] * pDrone->field_0x68 + tb.v[2] * pDrone->corner_offset;
                } else {
                    pDrone->field_0x54 = tb.v[0] * pDrone->corner_offset + tb.v[2] * pDrone->field_0x68;
                    pDrone->field_0x58 = tb.v[2] * pDrone->corner_offset - tb.v[0] * pDrone->field_0x68;
                }
                len_b = (float)sqrt(len_b_sq);
                pDrone->field_0x54 = pDrone->field_0x54 / len_b;
                pDrone->field_0x58 = pDrone->field_0x58 / len_b;
                pDrone->left_turn = (tU8)left_turn;
                len_c = (float)sqrt(pDrone->field_0x54 * pDrone->field_0x54 + pDrone->field_0x58 * pDrone->field_0x58);
                pDrone->field_0xe8 = len_c * (1.f - (float)sin(slope) * -7.f);
                pDrone->h_radius = pDrone->field_0xe8;

                /* start and end angle of the arc as seen from its centre */
                len_a = (float)sqrt(len_a_sq);
                if (len_a > 2.384185791015625e-07f) {
                    x = ta.v[0] / len_a;
                    z = ta.v[2] / len_a;
                } else {
                    x = 1.f;
                    z = 0.f;
                }
                x = x * pDrone->corner_offset - pDrone->field_0x54;
                z = z * pDrone->corner_offset - pDrone->field_0x58;
                cos_angle = x / pDrone->field_0x68;
                cos_angle = cos_angle < -1.f ? -1.f : cos_angle > 1.f ? 1.f : cos_angle;
                pDrone->field_0x5c = (float)acos(cos_angle);
                if (z < 0.f) {
                    pDrone->field_0x5c = (float)(6.283185307179586 - pDrone->field_0x5c);
                }
                if (len_b > 2.384185791015625e-07f) {
                    x = tb.v[0] / len_b;
                    z = tb.v[2] / len_b;
                } else {
                    x = 1.f;
                    z = 0.f;
                }
                x = x * pDrone->corner_offset - pDrone->field_0x54;
                z = z * pDrone->corner_offset - pDrone->field_0x58;
                cos_angle = x / pDrone->field_0x68;
                cos_angle = cos_angle < -1.f ? -1.f : cos_angle > 1.f ? 1.f : cos_angle;
                pDrone->field_0x64 = (float)acos(cos_angle);
                if (z < 0.f) {
                    pDrone->field_0x64 = (float)(6.283185307179586 - pDrone->field_0x64);
                }
                if (left_turn) {
                    while (pDrone->field_0x64 < pDrone->field_0x5c) {
                        pDrone->field_0x64 = (float)(pDrone->field_0x64 + 6.283185307179586);
                    }
                } else {
                    while (pDrone->field_0x64 > pDrone->field_0x5c) {
                        pDrone->field_0x5c = (float)(pDrone->field_0x5c + 6.283185307179586);
                    }
                }
                pDrone->field_0xdc = 1;
                pDrone->field_0x60 = pDrone->field_0x5c;
            }
        }
    }

    if (form->speed >= 0.f) {
        pDrone->field_0x50 = form->speed;
    } else {
        pDrone->field_0x50 = pDrone->field_0x68 * 0.5f;
        if (pDrone->field_0x50 < form->min_speed) {
            pDrone->field_0x50 = form->min_speed;
        }
        if (pDrone->field_0x50 > form->max_speed) {
            pDrone->field_0x50 = form->max_speed;
        }
    }
    DoNotDprintf("CalculateDrivingInfo called - centre node %d, radius %f, section after corner %p",
        pDrone->field_0xc, pDrone->field_0x68, (void*)pDrone->field_0x10);
}

typedef enum {
    eDDS_straight_start = 0,
    eDDS_straight_driving = 1,
    eDDS_corner = 2,
} tDrone_driving_state;

#pragma auto_inline(off)
// C2PORT-NONMATCHING: best 84.88% | difftest PASS 3000 trials x3 (specs difftest/specs/0044d2a0_MoveThisDronePlane{,_chain,_right}.json) | reason x87 scheduling, float copies
// FUNCTION: CARMA2_HW 0x0044d2a0
void C2_HOOK_FASTCALL MoveThisDronePlane(tDrone_spec* pDrone) {
    float time_remaining;
    float time_used;
    float target_speed;
    float end_dist;
    float dist_after;
    float decel_dist;
    float decel;
    float time_to_target;
    float angle;
    float ratio;
    int reached_end;
    br_vector3 dir;
    br_vector3 tmp;
    br_vector3 pos;

    DoNotDprintf("MoveThisDronePlane()");
    time_remaining = gDrone_delta_time;
    if (time_remaining <= gDrone_render_zero) {
        return;
    }
    while (time_remaining > gDrone_render_zero) {
        switch (pDrone->field_0xdc) {
        case eDDS_straight_start:
            DoNotDprintf("eDDS_straight_start");
            if (!AdvanceDroneSection(pDrone)) {
                NewDroneState(pDrone, 4);
                return;
            }
            CalculateDrivingInfo(pDrone);
            PointActorAlongThisBloodyVector(pDrone->actor, &pDrone->field_0x10->field_0x04);
            pDrone->field_0xdc = eDDS_straight_driving;
            break;
        case eDDS_straight_driving:
            dist_after = time_remaining * pDrone->field_0x48 + pDrone->field_0x4c;
            switch (pDrone->field_0x10->type) {
            case 6:
                target_speed = pDrone->form->min_speed;
                DoNotDprintf("eDDS_straight_driving: TAXI/LANDING %f %f", target_speed, pDrone->field_0x48);
                break;
            case 4:
            case 5:
                target_speed = pDrone->form->max_speed * 0.66f;
                DoNotDprintf("eDDS_straight_driving: APPROACH %f %f", target_speed, pDrone->field_0x48);
                break;
            default:
                target_speed = pDrone->form->max_speed;
                DoNotDprintf("eDDS_straight_driving: TAKEOFF/INFLIGHT %f %f", target_speed, pDrone->field_0x48);
                break;
            }
            end_dist = pDrone->field_0x10->field_0x1c - pDrone->corner_offset;
            if (pDrone->field_0x4c >= end_dist) {
                pDrone->field_0xdc = eDDS_corner;
                time_used = gDrone_render_zero;
            } else if (dist_after > end_dist) {
                if (pDrone->field_0x48 > target_speed) {
                    DoNotDprintf("eDDS_straight_driving: CLAUSE 2a %f %f", target_speed, pDrone->field_0x48);
                    time_used = (pDrone->field_0x48 - target_speed) / pDrone->form->max_acceleration;
                    pDrone->field_0x48 = target_speed;
                } else {
                    DoNotDprintf("eDDS_straight_driving: CLAUSE 2b %f %f", target_speed, pDrone->field_0x48);
                    time_used = time_remaining;
                }
            } else {
                decel_dist = end_dist - (pDrone->field_0x48 * pDrone->field_0x48 - target_speed * target_speed) * 0.5f;
                DoNotDprintf("eDDS_straight_driving: decel_envelope %f %f %f", decel_dist, target_speed, pDrone->field_0x48);
                if (pDrone->field_0x10->type != 2 && pDrone->field_0x10->type != 3
                        && pDrone->field_0x48 > target_speed && pDrone->field_0x4c >= decel_dist) {
                    DoNotDprintf("eDDS_straight_driving: CLAUSE 4 %f %f", target_speed, pDrone->field_0x48);
                    decel = -((pDrone->field_0x48 * pDrone->field_0x48 - target_speed * target_speed) / ((pDrone->field_0x10->field_0x1c - pDrone->corner_offset - pDrone->field_0x4c) * 2.f));
                    time_to_target = (pDrone->field_0x48 - target_speed) / -decel;
                    DoNotDprintf("eDDS_straight_driving: a %f, time_to_hit_max_corner_speed %f %f %f", decel, time_to_target, target_speed, pDrone->field_0x48);
                    if (time_to_target <= time_remaining) {
                        DoNotDprintf("eDDS_straight_driving: CLAUSE 4a %f %f", target_speed, pDrone->field_0x48);
                        pDrone->field_0x48 = target_speed;
                        time_used = time_to_target;
                    } else {
                        DoNotDprintf("eDDS_straight_driving: CLAUSE 4b %f %f", target_speed, pDrone->field_0x48);
                        pDrone->field_0x48 = decel * time_remaining + pDrone->field_0x48;
                        time_used = time_remaining;
                    }
                } else if (pDrone->field_0x10->type != 2 && pDrone->field_0x10->type != 3
                        && pDrone->field_0x48 > target_speed && dist_after > decel_dist) {
                    DoNotDprintf("eDDS_straight_driving: CLAUSE 5 %f %f", target_speed, pDrone->field_0x48);
                    time_used = time_remaining;
                } else if (pDrone->field_0x10->type != 2 && pDrone->field_0x10->type != 3
                        && pDrone->field_0x48 > target_speed
                        && pDrone->field_0x48 * time_remaining + pDrone->form->max_acceleration * time_remaining * time_remaining * 0.5f + pDrone->field_0x4c > decel_dist) {
                    DoNotDprintf("eDDS_straight_driving: CLAUSE 6 %f %f", target_speed, pDrone->field_0x48);
                    time_used = time_remaining;
                } else {
                    DoNotDprintf("eDDS_straight_driving: CLAUSE 7 %f %f", target_speed, pDrone->field_0x48);
                    if (pDrone->field_0x48 > target_speed) {
                        pDrone->field_0x48 = pDrone->field_0x48 - pDrone->form->max_acceleration * time_remaining;
                        if (pDrone->field_0x48 < pDrone->form->min_speed) {
                            pDrone->field_0x48 = pDrone->form->min_speed;
                        }
                    } else {
                        pDrone->field_0x48 = pDrone->form->max_acceleration * time_remaining + pDrone->field_0x48;
                        if (pDrone->field_0x48 > pDrone->form->max_speed) {
                            pDrone->field_0x48 = pDrone->form->max_speed;
                        }
                    }
                    time_used = gDrone_delta_time;
                }
            }
            if (pDrone->field_0xdc == eDDS_corner) {
                pDrone->field_0x4c = pDrone->field_0x10->field_0x1c - pDrone->corner_offset;
                BrVector3Scale(&pDrone->actor->t.t.translate.t, &pDrone->field_0x10->field_0x10, pDrone->field_0x4c);
            } else {
                pDrone->field_0x4c = time_used * pDrone->field_0x48 + pDrone->field_0x4c;
                pDrone->actor->t.t.translate.t.v[0] = pDrone->field_0x10->field_0x10.v[0] * pDrone->field_0x4c;
                pDrone->actor->t.t.translate.t.v[1] = pDrone->field_0x10->field_0x10.v[1] * pDrone->field_0x4c;
                pDrone->actor->t.t.translate.t.v[2] = pDrone->field_0x10->field_0x10.v[2] * pDrone->field_0x4c;
            }
            BrVector3Add(&pDrone->actor->t.t.translate.t, &gDrone_path_nodes[pDrone->field_0xa_pathnode_id].position, &pDrone->actor->t.t.translate.t);
            time_remaining = time_remaining - time_used;
            pDrone->field_0xe4 = pDrone->field_0x48;
            break;
        case eDDS_corner:
            if (pDrone->field_0x68 > gDrone_render_zero) {
                reached_end = 0;
                angle = time_remaining * pDrone->field_0x48 / pDrone->field_0x68;
                if (pDrone->left_turn != 0) {
                    angle = angle + pDrone->field_0x60;
                    if (angle >= pDrone->field_0x64) {
                        reached_end = 1;
                        time_used = (pDrone->field_0x64 - pDrone->field_0x60) * pDrone->field_0x68 / pDrone->field_0x48;
                        pDrone->field_0x60 = pDrone->field_0x64;
                    } else {
                        time_used = gDrone_delta_time;
                        pDrone->field_0x60 = angle;
                    }
                } else {
                    angle = pDrone->field_0x60 - angle;
                    if (angle <= pDrone->field_0x64) {
                        reached_end = 1;
                        time_used = (pDrone->field_0x60 - pDrone->field_0x64) * pDrone->field_0x68 / pDrone->field_0x48;
                        pDrone->field_0x60 = pDrone->field_0x64;
                    } else {
                        time_used = gDrone_delta_time;
                        pDrone->field_0x60 = angle;
                    }
                }
                pos.v[0] = cos(pDrone->field_0x60) * pDrone->field_0x68 + pDrone->field_0x54;
                pos.v[1] = 0.f;
                pos.v[2] = sin(pDrone->field_0x60) * pDrone->field_0x68 + pDrone->field_0x58;
                BrMatrix34ApplyV(&pDrone->actor->t.t.translate.t, &pos, &pDrone->corner_matrix);
                BrVector3Add(&pDrone->actor->t.t.translate.t, &gDrone_path_nodes[pDrone->field_0xc].position, &pDrone->actor->t.t.translate.t);
                ratio = (pDrone->field_0x60 - pDrone->field_0x5c) / (pDrone->field_0x64 - pDrone->field_0x5c);
                pDrone->field_0xe0 = ratio;
                pDrone->field_0x74 = ratio;
                BrVector3Scale(&tmp, &pDrone->field_0x10->field_0x10, 1.f - ratio);
                BrVector3Scale(&dir, &pDrone->field_0x14->field_0x10, ratio);
                BrVector3Accumulate(&dir, &tmp);
                PointActorAlongThisBloodyVector(pDrone->actor, &dir);
                time_remaining = time_remaining - time_used;
                if (reached_end) {
                    pDrone->field_0x4c = pDrone->corner_offset;
                    pDrone->field_0xdc = eDDS_straight_start;
                    pDrone->field_0xe4 = pDrone->field_0x48;
                    break;
                }
            } else {
                pDrone->field_0x4c = 0;
                pDrone->field_0xdc = eDDS_straight_start;
            }
            pDrone->field_0xe4 = pDrone->field_0x48;
            break;
        default:
            return;
        }
    }
}
#pragma auto_inline(on)

#pragma auto_inline(off)
// C2PORT-NONMATCHING: best 82.01% | difftest PASS 3000 trials x3 (specs difftest/specs/0044e540_MoveThisDroneCar{,_chain,_right}.json) | reason x87 scheduling, stack slots
// FUNCTION: CARMA2_HW 0x0044e540
void C2_HOOK_FASTCALL MoveThisDroneCar(tDrone_spec* pDrone) {
    float time_remaining;
    float time_used;
    float end_dist;
    float dist_after;
    float decel_dist;
    float speed_sq_diff;
    float decel;
    float time_to_target;
    float angle;
    float ratio;
    int reached_end;
    br_vector3 dir;
    br_vector3 tmp;
    br_vector3 pos;

    DoNotDprintf("MoveThisDroneCar()");
    time_remaining = gDrone_delta_time;
    if (time_remaining <= gDrone_render_zero) {
        return;
    }
    while (time_remaining > gDrone_render_zero) {
        switch (pDrone->field_0xdc) {
        case eDDS_straight_start:
            DoNotDprintf("eDDS_straight_start");
            if (!AdvanceDroneSection(pDrone)) {
                NewDroneState(pDrone, 4);
                return;
            }
            CalculateDrivingInfo(pDrone);
            BrVector3Copy(&dir, &pDrone->field_0x10->field_0x04);
            if ((pDrone->form->flags & 0x10) != 0) {
                dir.v[1] = 0.f;
            }
            PointActorAlongThisBloodyVector(pDrone->actor, &dir);
            pDrone->field_0xdc = eDDS_straight_driving;
            break;
        case eDDS_straight_driving:
            if (pDrone->form->speed >= gDrone_render_zero) {
                pDrone->field_0x50 = pDrone->field_0x48 = pDrone->form->speed;
            }
            end_dist = pDrone->field_0x10->field_0x1c - pDrone->corner_offset;
            dist_after = time_remaining * pDrone->field_0x48 + pDrone->field_0x4c;
            if (pDrone->field_0x4c >= end_dist) {
                pDrone->field_0xdc = eDDS_corner;
                time_used = gDrone_render_zero;
                if (pDrone->field_0x48 > pDrone->field_0x50) {
                    pDrone->field_0x48 = pDrone->field_0x50;
                }
            } else if (dist_after > end_dist) {
                if (pDrone->field_0x48 > pDrone->field_0x50) {
                    time_used = pDrone->field_0x48 - pDrone->field_0x50;
                    pDrone->field_0x48 = pDrone->field_0x50;
                } else {
                    time_used = time_remaining;
                }
            } else if (pDrone->form->speed < gDrone_render_zero) {
                speed_sq_diff = BR_SQR(pDrone->field_0x48) - BR_SQR(pDrone->field_0x50);
                decel_dist = end_dist - speed_sq_diff * 0.5f;
                if (pDrone->field_0x48 > pDrone->field_0x50 && pDrone->field_0x4c >= decel_dist) {
                    decel = -(speed_sq_diff / ((end_dist - pDrone->field_0x4c) * 2.f));
                    time_to_target = (pDrone->field_0x48 - pDrone->field_0x50) / -decel;
                    if (time_to_target <= time_remaining) {
                        pDrone->field_0x48 = pDrone->field_0x50;
                        time_used = time_to_target;
                    } else {
                        pDrone->field_0x48 = decel * time_remaining + pDrone->field_0x48;
                        time_used = time_remaining;
                    }
                } else if (pDrone->field_0x48 > pDrone->field_0x50 && dist_after > decel_dist) {
                    time_used = time_remaining;
                } else if (pDrone->field_0x48 > pDrone->field_0x50
                        && pDrone->field_0x48 * time_remaining + pDrone->form->max_acceleration * time_remaining * time_remaining * 0.5f + pDrone->field_0x4c > decel_dist) {
                    time_used = time_remaining;
                } else {
                    pDrone->field_0x48 = pDrone->form->max_acceleration * time_remaining + pDrone->field_0x48;
                    if (pDrone->field_0x48 > pDrone->form->max_speed) {
                        pDrone->field_0x48 = pDrone->form->max_speed;
                    }
                    time_used = gDrone_delta_time;
                }
            } else {
                time_used = time_remaining;
            }
            pDrone->field_0x4c = (pDrone->field_0xdc == eDDS_corner) ? pDrone->field_0x10->field_0x1c - pDrone->corner_offset : time_used * pDrone->field_0x48 + pDrone->field_0x4c;
            BrVector3Scale(&pDrone->actor->t.t.translate.t, &pDrone->field_0x10->field_0x10, pDrone->field_0x4c);
            BrVector3Add(&pDrone->actor->t.t.translate.t, &gDrone_path_nodes[pDrone->field_0xa_pathnode_id].position, &pDrone->actor->t.t.translate.t);
            time_remaining = time_remaining - time_used;
            pDrone->field_0xe4 = pDrone->field_0x48;
            break;
        case eDDS_corner:
            if (pDrone->field_0x68 > gDrone_render_zero) {
                reached_end = 0;
                angle = time_remaining * pDrone->field_0x48 / pDrone->field_0x68;
                if (pDrone->left_turn != 0) {
                    angle = angle + pDrone->field_0x60;
                    if (angle >= pDrone->field_0x64) {
                        reached_end = 1;
                        time_used = (pDrone->field_0x64 - pDrone->field_0x60) * pDrone->field_0x68 / pDrone->field_0x48;
                        pDrone->field_0x60 = pDrone->field_0x64;
                    } else {
                        time_used = gDrone_delta_time;
                        pDrone->field_0x60 = angle;
                    }
                } else {
                    angle = pDrone->field_0x60 - angle;
                    if (angle <= pDrone->field_0x64) {
                        reached_end = 1;
                        time_used = (pDrone->field_0x60 - pDrone->field_0x64) * pDrone->field_0x68 / pDrone->field_0x48;
                        pDrone->field_0x60 = pDrone->field_0x64;
                    } else {
                        time_used = gDrone_delta_time;
                        pDrone->field_0x60 = angle;
                    }
                }
                pos.v[0] = cos(pDrone->field_0x60) * pDrone->field_0x68 + pDrone->field_0x54;
                pos.v[1] = 0.f;
                pos.v[2] = sin(pDrone->field_0x60) * pDrone->field_0x68 + pDrone->field_0x58;
                BrMatrix34ApplyV(&pDrone->actor->t.t.translate.t, &pos, &pDrone->corner_matrix);
                BrVector3Add(&pDrone->actor->t.t.translate.t, &gDrone_path_nodes[pDrone->field_0xc].position, &pDrone->actor->t.t.translate.t);
                ratio = (pDrone->field_0x60 - pDrone->field_0x5c) / (pDrone->field_0x64 - pDrone->field_0x5c);
                pDrone->field_0xe0 = ratio;
                pDrone->field_0x74 = ratio;
                BrVector3Scale(&tmp, &pDrone->field_0x10->field_0x10, 1.f - ratio);
                BrVector3Scale(&dir, &pDrone->field_0x14->field_0x10, ratio);
                BrVector3Accumulate(&dir, &tmp);
                if ((pDrone->form->flags & 0x10) != 0) {
                    dir.v[1] = 0.f;
                }
                PointActorAlongThisBloodyVector(pDrone->actor, &dir);
                time_remaining = time_remaining - time_used;
                if (reached_end) {
                    pDrone->field_0x4c = pDrone->corner_offset;
                    pDrone->field_0xdc = eDDS_straight_start;
                    pDrone->field_0xe4 = pDrone->field_0x48;
                    break;
                }
            } else {
                pDrone->field_0x4c = 0;
                pDrone->field_0xdc = eDDS_straight_start;
            }
            pDrone->field_0xe4 = pDrone->field_0x48;
            break;
        default:
            return;
        }
    }
}
#pragma auto_inline(on)

void C2_HOOK_FASTCALL InitDroneDrivingInfo(tDrone_spec* pDrone) {

    pDrone->field_0xdc = 0;
    pDrone->field_0xe4 = 0.f;
    pDrone->field_0x48 = 0.f;
    pDrone->field_0x4c = 0.f;
}

void C2_HOOK_FASTCALL PossiblyPipeDroneMovement(tDrone_spec* pDrone) {

    switch (pDrone->field_0xdc) {
    case 1:
        PipeSingleDroneStraightPos(pDrone,
            (undefined4)(uintptr_t)pDrone->field_0x10,
            DRScalarToU16(pDrone->field_0x48, -500.f, 500.f),
            DRScalarToU16(pDrone->field_0x4c, 0.f, 255.f));
        break;
    case 2:
        PipeDroneMatrix(pDrone);
        break;
    default:
        PDEnterDebugger("Keith");
        break;
    }
}

// FUNCTION: CARMA2_HW 0x0044d1d0
void C2_HOOK_FASTCALL DroneStateFuncControlledMovement(tDrone_spec* pDrone, tDroneStateFuncState state) {

    switch (state) {
    case eDrone_state_START:
        DoNotDprintf("DroneStateFuncControlledMovement() START");
        InitDroneDrivingInfo(pDrone);
        break;
    case eDrone_state_RUN:
        DoNotDprintf("DroneStateFuncControlledMovement() RUN");
        if (pDrone->field_0x44) {
            switch (pDrone->form->type) {
            case kDroneType_plane:
                MoveThisDronePlane(pDrone);
                break;
            default:
                MoveThisDroneCar(pDrone);
                break;
            }
            if (pDrone->field_0xdc == 1) {
                PipeSingleDroneStraightPos(pDrone,
                    (undefined4)(uintptr_t)pDrone->field_0x10,
                    DRScalarToU16(pDrone->field_0x48, -500.f, 500.f),
                    DRScalarToU16(pDrone->field_0x4c, 0.f, 255.f));
            } else if (pDrone->field_0xdc == 2) {
                PipeDroneMatrix(pDrone);
            } else {
                PDEnterDebugger("Keith");
            }
            return;
        }
        break;
    default:
        DoNotDprintf("DroneStateFuncControlledMovement() DEFAULT");
        break;
    }
}

// FUNCTION: CARMA2_HW 0x0044eb70
void C2_HOOK_FASTCALL DroneStateFuncPhysicsActive(tDrone_spec* pDrone, tDroneStateFuncState state) {

    if (state == eDrone_state_RUN) {
        DoNotDprintf("DroneStateFuncPhysicsActive() RUN");
        if ((pDrone->field_0x44 == 0 || ((pDrone->form->flags & 4) != 0 && pDrone->field_0x45 == 0))
            && (pDrone->form->flags & 2) != 0) {
            PHILRemoveObject(&pDrone->collision_info);
            pDrone->collision_info.field_0x1a0 = 0x100000;
            PHILSetObjectProperty(&pDrone->collision_info, 3, 1);
            pDrone->field_0x5d4 = 0;
            DoNotDprintf("NewDroneState() Drone %d, Current state %d, New state %d", pDrone->id, pDrone->current_state, eDrone_state_RUN);
            if (pDrone->current_state != eDrone_state_RUN) {
                if (gDrone_state_functions[pDrone->current_state] != NULL) {
                    gDrone_state_functions[pDrone->current_state](pDrone, eDrone_state_STOP);
                }
                pDrone->time_last_munge = gTime_stamp_for_this_munging;
                pDrone->prev_states[1] = pDrone->prev_states[0];
                pDrone->prev_states[0] = pDrone->current_state;
                pDrone->current_state = eDrone_state_RUN;
                if (gDrone_state_functions[eDrone_state_RUN] != NULL) {
                    gDrone_state_functions[eDrone_state_RUN](pDrone, eDrone_state_START);
                }
            }
        }
    }
}

// FUNCTION: CARMA2_HW 0x0044ec50
void C2_HOOK_FASTCALL DroneStateFuncStationaryPassive(tDrone_spec* pDrone, tDroneStateFuncState state) {

    if (state != eDrone_state_RUN) {
        return;
    }
    DoNotDprintf(" DRONE PATHS");
    if (pDrone->field_0x44) {
        if (!(pDrone->form->flags & 0x4)) {
            return;
        }
        if (pDrone->field_0x45) {
            return;
        }
    }
    if (!(pDrone->form->flags & 0x2)) {
        return;
    }
    DoNotDprintf("naryPassive() RUN", pDrone->id, pDrone->current_state, 1);
    if (pDrone->current_state != 1) {
        if (gDrone_state_functions[pDrone->current_state] != NULL) {
            gDrone_state_functions[pDrone->current_state](pDrone, eDrone_state_STOP);
        }
        pDrone->time_last_munge = gTime_stamp_for_this_munging;
        pDrone->prev_states[1] = pDrone->prev_states[0];
        pDrone->prev_states[0] = pDrone->current_state;
        pDrone->current_state = 1;
        if (gDrone_state_functions[1] != NULL) {
            gDrone_state_functions[1](pDrone, eDrone_state_START);
        }
    }
}

// FUNCTION: CARMA2_HW 0x0044ca90
int C2_HOOK_FASTCALL DroneCarWithinRenderingDistance(const br_vector3* pPos) {

    return fabsf(gRender_bounds_centre.v[0] - pPos->v[0]) < 15.f
        && fabsf(gRender_bounds_centre.v[1] - pPos->v[1]) < 12.f
        && fabsf(gRender_bounds_centre.v[2] - pPos->v[2]) < 15.f;
}

// FUNCTION: CARMA2_HW 0x0044cae0
int C2_HOOK_FASTCALL DronePlaneWithinRenderingDistance(const br_vector3* pPos) {

    return fabsf(gRender_bounds_centre.v[0] - pPos->v[0]) < 40.f
           && fabsf(gRender_bounds_centre.v[1] - pPos->v[1]) < 30.f
           && fabsf(gRender_bounds_centre.v[2] - pPos->v[2]) < 40.f;
}

// FUNCTION: CARMA2_HW 0x0044cb30
int C2_HOOK_FASTCALL DroneTrainWithinRenderingDistance(const br_vector3* pPos) {

    return fabsf(gRender_bounds_centre.v[0] - pPos->v[0]) < 50.f
           && fabsf(gRender_bounds_centre.v[1] - pPos->v[1]) < 20.f
           && fabsf(gRender_bounds_centre.v[2] - pPos->v[2]) < 50.f;

}

// FUNCTION: CARMA2_HW 0x0044cb80
int C2_HOOK_FASTCALL DroneCarWithinProcessingDistance(const br_vector3* pPos) {

    return fabsf(gRender_bounds_centre.v[0] - pPos->v[0]) < 18.f
           && fabsf(gRender_bounds_centre.v[1] - pPos->v[1]) < 13.f
           && fabsf(gRender_bounds_centre.v[2] - pPos->v[2]) < 18.f;
}

// FUNCTION: CARMA2_HW 0x0044cbd0
int C2_HOOK_FASTCALL DronePlaneWithinProcessingDistance(const br_vector3* pPos) {

    return fabsf(gRender_bounds_centre.v[0] - pPos->v[0]) < 43.f
           && fabsf(gRender_bounds_centre.v[1] - pPos->v[1]) < 31.f
           && fabsf(gRender_bounds_centre.v[2] - pPos->v[2]) < 43.f;
}

// FUNCTION: CARMA2_HW 0x0044cc20
int C2_HOOK_FASTCALL DroneTrainWithinProcessingDistance(const br_vector3* pPos) {

    return fabsf(gRender_bounds_centre.v[0] - pPos->v[0]) < 43.f
           && fabsf(gRender_bounds_centre.v[1] - pPos->v[1]) < 31.f
           && fabsf(gRender_bounds_centre.v[2] - pPos->v[2]) < 43.f;

}

// FUNCTION: CARMA2_HW 0x00451bd0
void C2_HOOK_FASTCALL CalcRenderBoundsCentre(void) {
    br_vector3 tv;

    BrVector3Negate(&tv, (br_vector3 *) gCamera_to_world.m[2]);
    BrVector3Normalise(&tv, &tv);
    BrVector3Scale(&tv, &tv, 5.f);
    BrVector3Add(&gRender_bounds_centre, (br_vector3 *) gCamera_to_world.m[3], &tv);
}

// FUNCTION: CARMA2_HW 0x0044cfd0
void C2_HOOK_FASTCALL PipeDroneMatrix(tDrone_spec* pDrone) {
    tCompressed_matrix34 compressed_mat;
    br_scalar radius;
    br_scalar speed;

    BrVector3Set(&compressed_mat.m[0],
        DRScalarToU16(pDrone->actor->t.t.mat.m[0][0], -1.f, 1.f),
        DRScalarToU16(pDrone->actor->t.t.mat.m[0][1], -1.f, 1.f),
        DRScalarToU16(pDrone->actor->t.t.mat.m[0][2], -1.f, 1.f));
    BrVector3Set(&compressed_mat.m[1],
        DRScalarToU16(pDrone->actor->t.t.mat.m[1][0], -1.f, 1.f),
        DRScalarToU16(pDrone->actor->t.t.mat.m[1][1], -1.f, 1.f),
        DRScalarToU16(pDrone->actor->t.t.mat.m[1][2], -1.f, 1.f));
    BrVector3Set(&compressed_mat.m[2],
        DRScalarToU16(pDrone->actor->t.t.mat.m[2][0], -1.f, 1.f),
        DRScalarToU16(pDrone->actor->t.t.mat.m[2][1], -1.f, 1.f),
        DRScalarToU16(pDrone->actor->t.t.mat.m[2][2], -1.f, 1.f));
    BrVector3Set(&compressed_mat.m[3],
        DRScalarToU16(pDrone->actor->t.t.mat.m[3][0], -1000.f, 1000.f),
        DRScalarToU16(pDrone->actor->t.t.mat.m[3][1], -1000.f, 1000.f),
        DRScalarToU16(pDrone->actor->t.t.mat.m[3][2], -1000.f, 1000.f));

    radius = MIN(pDrone->h_radius, 100.f);
    speed = pDrone->left_turn ? pDrone->field_0x48 : -pDrone->field_0x48;
    PipeSingleDroneCornerPos(pDrone, DRScalarToU16(speed, -500.f, 500.f), DRScalarToU16(pDrone->field_0x74, 0.f, 1.f), DRScalarToU16(radius, 0.f, 100.f), &compressed_mat);
}

// FUNCTION: CARMA2_HW 0x004525c0
void C2_HOOK_FASTCALL DroneNoOp(void) {
}

// FUNCTION: CARMA2_HW 0x004525d0
void C2_HOOK_FASTCALL SelectNextDrone(void) {
    char text[64];

    gCurrent_selected_drone++;
    if (gCurrent_selected_drone >= gCount_drones) {
        gCurrent_selected_drone = 0;
    }
    sprintf(text, "Drone %d", gCurrent_selected_drone);
    NewTextHeadupSlot(4, 0, 3000, -1, text);
}

// FUNCTION: CARMA2_HW 0x00452620
void C2_HOOK_FASTCALL SelectPreviousDrone(void) {
    char text[64];

    if (gCount_drones != 0) {
        gCurrent_selected_drone--;
        if (gCurrent_selected_drone < 0) {
            gCurrent_selected_drone = gCount_drones - 1;
        }
    }
    sprintf(text, "Drone %d", gCurrent_selected_drone);
    NewTextHeadupSlot(4, 0, 3000, -1, text);
}


// FUNCTION: CARMA2_HW 0x004532e0
void C2_HOOK_FASTCALL SelectNearestDrone(void) {
    tU8* car;
    br_actor** drone_actor;
    float closest_distance;
    int nearest_index;
    int i;

    i = 0;
    closest_distance = 3.4028235e+38f;
    if (gCount_drones > 0) {
        car = (tU8*)gProgram_state.current_car.car_master_actor;
        drone_actor = (br_actor**)((tU8*)gDrone_specs + 0xec);
        nearest_index = *(int*)&closest_distance;
        do {
            tU8* actor = (tU8*)*drone_actor;
            float delta[3];
            float distance;

            delta[0] = *(float*)(car + 0x50) - *(float*)(actor + 0x50);
            delta[1] = *(float*)(car + 0x54) - *(float*)(actor + 0x54);
            delta[2] = *(float*)(car + 0x58) - *(float*)(actor + 0x58);
            distance = delta[1] * delta[1] + delta[0] * delta[0] + delta[2] * delta[2];
            if (distance < closest_distance) {
                nearest_index = i;
                closest_distance = distance;
            }
            i++;
            drone_actor = (br_actor**)((tU8*)drone_actor + 0x5d8);
        } while (i < gCount_drones);
    } else {
        nearest_index = *(int*)&closest_distance;
    }
    if (closest_distance < gDrone_select_max_distance_squared) {
        if (gSelected_drone_path_index >= 0) {
            gDrone_specs[gSelected_drone_path_index].actor->render_style = BR_RSTYLE_FACES;
        }
        gSelected_drone_path_index = nearest_index;
        sprintf(gDrone_selection_buffer, "Selected drone #%d", nearest_index, (double)closest_distance);
        NewTextHeadupSlot(4, 0, 3000, -1, gDrone_selection_buffer);
        for (i = 0; i < gCount_drone_forms; i++) {
            if (gDrone_specs[gSelected_drone_path_index].form == &gDrone_forms[i]) {
                gSelected_drone_form_index = i;
                return;
            }
        }
    } else {
        NewTextHeadupSlot(4, 0, 3000, -1, "No drones close enough");
    }
}

// FUNCTION: CARMA2_HW 0x00453460
void C2_HOOK_FASTCALL ShowDronePaths(void) {
    tDrone_spec* drone;

    if (gSelected_drone_path_index >= 0) {
        gDrone_specs[gSelected_drone_path_index].actor->render_style = 4;
        gSelected_drone_path_index = -1;
    }
    if (!gShow_drone_paths) {
        if (!InitialiseEditModelsEtc()) {
            NewTextHeadupSlot(4, 0, 5000, -1, "Drone Path Error - Can't allocate actors/models");
            return;
        }
        gShow_drone_paths = 1;
        PutOpponentsInNeutral();
        for (drone = gDrone_specs; drone < gDrone_specs + gCount_drones; drone++) {
            if (drone->field_0x44) {
                drone->field_0x44 = 0;
                gCount_active_drones--;
                if (drone->actor->render_style == 4) {
                    DoNotDprintf("STOP RENDERING: %d", drone->id);
                    gCount_rendered_drones--;
                    drone->actor->render_style = 1;
                    PipeSingleDroneRender(drone, 0);
                }
                PHILRemoveObject(&drone->collision_info);
                if (gDrone_state_functions[drone->current_state] != NULL) {
                    gDrone_state_functions[drone->current_state](drone, 2);
                }
                DoNotDprintf("PROCESSING OFF: Frame %d, Drone %d, state %d", gFrame, drone->id, drone->current_state);
                CrappyLittleVector3DPrintf("     Pos", (br_vector3*)&drone->actor->t.t.mat.m[3]);
            }
            DoNotDprintf("NewDroneState() Drone %d, Current state %d, New state %d", drone->id, drone->current_state, 1);
            if (drone->current_state != 1) {
                if (gDrone_state_functions[drone->current_state] != NULL) {
                    gDrone_state_functions[drone->current_state](drone, eDrone_state_STOP);
                }
                drone->time_last_munge = gTime_stamp_for_this_munging;
                drone->prev_states[1] = drone->prev_states[0];
                drone->prev_states[0] = drone->current_state;
                drone->current_state = 1;
                if (gDrone_state_functions[eDrone_state_RUN] != NULL) {
                    gDrone_state_functions[eDrone_state_RUN](drone, eDrone_state_START);
                }
            }
        }
        NewTextHeadupSlot(4, 0, 3000, -1, "Showing Drone Paths");
        SelectNearestDrone();
    } else {
        NewTextHeadupSlot(4, 0, 3000, -1, "Already Showing Drone Paths");
    }
}

// FUNCTION: CARMA2_HW 0x00452680
int C2_HOOK_FASTCALL OKToViewDrones(void) {
    return 0;
}

// FUNCTION: CARMA2_HW 0x00452690
br_matrix34* C2_HOOK_FASTCALL GetCurrentViewDroneMat(void) {

    return &gDrone_specs[gCurrent_selected_drone].actor->t.t.mat;
}

// FUNCTION: CARMA2_HW 0x00451810
void C2_HOOK_FASTCALL StartRenderingThisDrone(tDrone_spec* pDrone) {

    if (pDrone->actor->render_style == BR_RSTYLE_FACES) {
        return;
    }
    if (gShow_drone_paths && pDrone->actor->render_style == BR_RSTYLE_BOUNDING_FACES) {
        return;
    }
    if (gShow_drone_paths || (pDrone->field_0x44 && gCount_rendered_drones < 10)) {

        DoNotDprintf("START RENDERING: %d", pDrone->id);
        gCount_rendered_drones += 1;
        pDrone->actor->render_style = BR_RSTYLE_FACES;
        PipeSingleDroneRender(pDrone, 1);
    } else {
        NewDroneState(pDrone,1);
    }
}

// FUNCTION: CARMA2_HW 0x004526c0
br_vector3* C2_HOOK_FASTCALL GetCurrentViewDroneDirection(void) {

    StartRenderingThisDrone(&gDrone_specs[gCurrent_selected_drone]);
    if (BrVector3LengthSquared(&gDrone_specs[gCurrent_selected_drone].field_0x18) > gDrone_render_zero) {
        return &gDrone_specs[gCurrent_selected_drone].field_0x18;
    } else {
        return &gDefault_drone_direction;
    }
}

// FUNCTION: CARMA2_HW 0x00452410
void C2_HOOK_FASTCALL MoveMyDroneBaby(tPhysics_object* pObject, undefined4 pArg2) {
    tDrone_spec* pDrone;

    pDrone = (tDrone_spec*)pObject->owner;
    DoNotDprintf("MoveMyDroneBaby(): Drone %d, State %d", pDrone->id, pDrone->current_state);
}

// FUNCTION: CARMA2_HW 0x00452430
void C2_HOOK_FASTCALL DronePhysicsWarning(tPhysics_object* pObject) {
    volatile br_actor* actor;
    tDrone_spec* pDrone;
    volatile br_vector3 matrix_to_actor;
    volatile br_vector3 alleged_current_v;

    pDrone = (tDrone_spec*)pObject->owner;
    matrix_to_actor.v[0] = pObject->actor->t.t.mat.m[3][0] - pObject->transform_matrix.m[3][0];
    matrix_to_actor.v[1] = pObject->actor->t.t.mat.m[3][1] - pObject->transform_matrix.m[3][1];
    matrix_to_actor.v[2] = pObject->actor->t.t.mat.m[3][2] - pObject->transform_matrix.m[3][2];

    DoNotDprintf("************");
    DoNotDprintf("%d: DRONE PHYSICS WARNING - Drone index %d", gFrame, pDrone->id);
    DoNotDprintf("guilty length %f", sqrt(matrix_to_actor.v[0] * matrix_to_actor.v[0]
        + matrix_to_actor.v[1] * matrix_to_actor.v[1]
        + matrix_to_actor.v[2] * matrix_to_actor.v[2]));
    DoNotDprintf("State %d, last state %d, last last state %d", pDrone->current_state, pDrone->prev_states[0], pDrone->prev_states[1]);
    if (pObject->actor == pDrone->actor) {
        DoNotDprintf("Object and drone actors are the same thing. OK.");
    } else {
        DoNotDprintf("FUCKING HELL! Object and drone actors differ!");
    }
    actor = pObject->actor;
    alleged_current_v.v[0] = actor->t.t.mat.m[3][0] - ((volatile tDrone_spec*)pDrone)->pos.v[0];
    alleged_current_v.v[1] = actor->t.t.mat.m[3][1] - ((volatile tDrone_spec*)pDrone)->pos.v[1];
    alleged_current_v.v[2] = actor->t.t.mat.m[3][2] - ((volatile tDrone_spec*)pDrone)->pos.v[2];
    DoNotDprintf("%d: %s: %3.3f, %3.3f, %3.3f", gFrame, "Object matrix-to-actor v",
        matrix_to_actor.v[0], matrix_to_actor.v[1], matrix_to_actor.v[2]);
    DoNotDprintf("%d: %s: %3.3f, %3.3f, %3.3f", gFrame, "Alleged current_v",
        alleged_current_v.v[0], alleged_current_v.v[1], alleged_current_v.v[2]);
    DoNotDprintf("%d: %s: %3.3f, %3.3f, %3.3f", gFrame, "Drone spec current_v",
        pDrone->field_0x18.v[0], pDrone->field_0x18.v[1], pDrone->field_0x18.v[2]);
}

// DoNotDprintf

// CrappyLittleVector3DPrintf

// CrappyLittleDrivingStateInfoDprintf

// DroneStraightestArcForCorner2D

// OpenDroneFile

// LoadDroneTypeInfo

// ReallyRemoveDroneFromPHIL

// RemoveDroneFromPHIL

// InitDroneCollisionObject

// ReallyAddDroneToPHIL

// AddDroneToPHIL

// PreprocessDronePaths

// LinkyCallback

// LinkDroneActorsToModelsAndSetRenderStyle

// LoadDroneActorsModels

// ReadPastBoundsShapesHeader

// ReadPastThisLine

// MatchFGType

// GetAxisFromString

// GetSpeedControlFromString

// MrFindy

// FindDroneChildActor

// GetReversenessFromString

// LoadFunksAndGrooves

// LoadDrone

// CalculateDrivingInfo

// PauseDroneState

// UnPauseDroneState

// NewDroneState

// ResetDroneCrushyModel

// ResetDroneModel

// DroneCarWithinRenderingDistance

// DronePlaneWithinRenderingDistance

// DroneTrainWithinRenderingDistance

// SemiInitDroneSpec

// InitDroneSpec

// ChooseNextNode

// DroneOrientationChanged

// DroneyObjectInSensiblePlace

// StopRenderingThisDrone

// StopProcessingThisDrone

// StartRenderingThisDrone

// CheckDroneInSensiblePlaceBeforeStartingToProcessTheCuntingThing

// StartProcessingThisDrone

// DroneCarWithinProcessingDistance

// DronePlaneWithinProcessingDistance

// DroneTrainWithinProcessingDistance

// CalcRenderBoundsCentre

// DoDroneDistanceChecks

// DoDroneFunkyGroovyThings

// ProcessThisDrone

// DroneStateFuncReset

// InitDroneDrivingInfo

// MoveThisDronePlane

// MoveThisDroneCar

// PipeDroneMatrix

// PossiblyPipeDroneMovement

// DroneStateFuncControlledMovement

// DoDroneHaltingStuff

// DroneStateFuncPhysicsActive

// DroneStateFuncStationaryPassive

// GetNewCrushyModelForDrone

// FUNCTION: CARMA2_HW 0x0044ed00
int C2_HOOK_FASTCALL GetDronesOn(void) {

    return !gTraffic_disabled;
}

// FUNCTION: CARMA2_HW 0x0044ecf0
void C2_HOOK_FASTCALL SetTrafficOn(int pTraffic_on) {

    gTraffic_disabled = !pTraffic_on;
}

// OtherPerambulatoryInstasificationIsEnablificated

// LoadPanGameDroneInfo

// InitDrones

// DisposeDronesRaceStuff

// LoadPerRaceDroneStuff

// AllocateAndInitDrones

// LoadInDronePaths

// FUNCTION: CARMA2_HW 0x004512d0
void C2_HOOK_FASTCALL DronePreCollisionStuff(void) {

    gFrame += 1;
    gINT_00681fb0 = 0;
}

// DoDronePerGameFrameStuff

// FUNCTION: CARMA2_HW 0x00452230
int C2_HOOK_FASTCALL MyDroneHathCollideth(tPhysics_object* pObject, tPhysics_object* pOther) {
    tDrone_spec* pDrone;

    DoNotDprintf("MyDroneHathCollideth(): PHIL called a bloody callback. Rejoice!");
    pDrone = (tDrone_spec*)pObject->owner;
    pObject->disable_move_rotate = 0;
    pObject->field_0xed = 1;
    pObject->field_0x1a0 = 0x200000;
    pObject->v.v[0] = pDrone->field_0x18.v[0];
    pObject->v.v[1] = pDrone->field_0x18.v[1];
    pObject->v.v[2] = pDrone->field_0x18.v[2];
    PHILMakeObjectActive(pObject, NULL, NULL, 1);
    PHILSetObjectProperty(pObject, 3, 0);
    if ((pOther != NULL && pOther->owner != NULL && pOther->flags_0x238 == 1)
            || (pOther->flags_0x238 == 0x20
                && (gMutant_tail_state == 2 || GetTotalTime() - gINT_00705b70 < 0x1d4c))) {
        ((tDrone_spec*)pObject->owner)->field_0x5d4 = (undefined4)pOther->owner;
    } else if (pOther != NULL && pOther->flags_0x238 == 0x40) {
        ((tDrone_spec*)pObject->owner)->field_0x5d4 = ((tDrone_spec*)pOther->owner)->time_last_munge;
    }
    NewDroneState((tDrone_spec*)pObject->owner, 3);
    return 0;
}

// FUNCTION: CARMA2_HW 0x00452360
int C2_HOOK_FASTCALL MyDroneHathHalteth(tPhysics_object* pObject) {
    tDrone_spec* pDrone;

    pDrone = (tDrone_spec*)pObject->owner;
    DoNotDprintf("MyDroneHathHalteth(): PHIL called a bloody callback. Rejoice!");
    pDrone->collision_info.field_0x1a0 = 0x100000;
    PHILSetObjectProperty(&pDrone->collision_info, 3, 1);
    pDrone->field_0x5d4 = 0;
    NewDroneState((tDrone_spec*)pObject->owner, 4);
    return 1;
}

// MoveMyDroneBaby

// DroneLookWhereYoureGoingYouBlindCunt

// OKToViewDrones

// GetCurrentViewDroneMat

// GetCurrentViewDroneDirection

// ApplyDroneRender2

// ApplyDroneStraightPos2

// ApplyDroneCornerPos2

// ReallocModelFacesAndVertices

// CalcNFacesAndVerticesInEditModel

#pragma auto_inline(off)
// FUNCTION: CARMA2_HW 0x00453050
void C2_HOOK_FASTCALL WriteOutDronePaths(void) {
    volatile int node_index;
    int section_index;
    int path_index;
    char filename[16];
    char path[256];
    FILE* file;

    if (!gDrone_path_output_ready) {
        path_index = 0;
        sprintf(filename, "DPATH%0.3d.TXT", path_index);
        PathCat(path, gApplication_path, filename);
        file = DRfopen(path, "r+");
        while (file != NULL) {
            PFfclose(file);
            path_index++;
            sprintf(filename, "DPATH%0.3d.TXT", path_index);
            PathCat(path, gApplication_path, filename);
            file = DRfopen(path, "r+");
        }
        gDrone_path_output_ready = 1;
        strcpy(gDrone_path_output_name, path);
    }

    file = DRfopen(gDrone_path_output_name, "wt");
    if (file != NULL) {
        fprintf(file, "%s\n", "START OF DRONE PATHS");
        fprintf(file, "\n%-3d   // version\n", 2);
        fprintf(file, "%-3d   // n_nodes\n", gCount_drone_path_nodes);
        for (node_index = 0; node_index < gCount_drone_path_nodes; node_index++) {
            tDrone_path_node* node;

            node = &gDrone_path_nodes[node_index];
            fprintf(file, "\t\n// %d:\n", node_index);
            fprintf(file, "\t%.3f, %.3f, %.3f\n",
                (double)node->position.v[0],
                (double)node->position.v[1],
                (double)node->position.v[2]);
            fprintf(file, "\t%s\n", node->type >= 0 ? gDrone_forms[node->type].name : "NONE");
            fprintf(file, "\t%d\n", node->field_0x12e);
            fprintf(file, "\t%d\n", node->count_sections);
            for (section_index = 0; section_index < node->count_sections; section_index++) {
                tDrone_path_node_section* section;

                section = &node->sections[section_index];
                fprintf(file, "\t\t%d, %d, %d, %d\n",
                    section->node1,
                    (tU16)section->node2,
                    section->type,
                    section->field_0x21);
            }
        }
        fprintf(file, "\n%s\n", "END OF DRONE PATHS");
        PFfclose(file);
    } else {
        PDFatalError("Unable to open drone path output file");
    }
}
#pragma auto_inline(on)

// UpdateEditModels

// WriteOutDronePaths

