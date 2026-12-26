#ifndef C2_VITA_HUDJOB_H
#define C2_VITA_HUDJOB_H
/* C2_TEST_HUDJOB=1 (with C2_TEST_MODELJOBS=4): the drawing core also draws the HUD and presents the frame.
 *
 * Right after the world pass the main thread goes through the HUD as always, but every part that needs GL is
 * written into a list instead (recording). The list and the present then follow the world's jobs on the drawing
 * core, while the main thread runs the next frame's game logic. The next RenderAFrame waits for them.
 *
 * Whatever is not in the list calls one of the barriers of vita_modeljobs.h: the main thread then waits for the
 * world, runs what was recorded so far itself, and draws the rest of that HUD directly, as without this mode. */
#include <brender/brender.h>
extern int C2VitaHUDRecording;            /* main thread: the HUD is being recorded */
extern volatile int C2VitaHUDTailRunning; /* drawing core: it runs a recorded HUD */
int C2VitaHUDJobOn(void);
int C2VitaHUDRecordBegin(void);    /* 0: not possible in this frame */
void C2VitaHUDRecordAbort(void);   /* from the barrier, GL is with the main thread */
void C2VitaHUDSubmitDraw(void);
int C2VitaHUDSubmitPresent(br_pixelmap* screen, br_pixelmap* back); /* 0: present it the usual way */
int C2VitaHUDTailPending(void);
void C2VitaHUDTailJoined(void);    /* after the frame-start barrier */
/* The parts of the list; 0: not recording (any more), do it directly. */
int C2VitaHUDRecordDial(br_pixelmap* map);                         /* C2VitaHUDUpdateMap */
int C2VitaHUDRecordUpload(br_pixelmap* map);                       /* C2VitaHUDMapUpload */
int C2VitaHUDRecordBind(br_material* material, br_pixelmap* map);  /* C2VitaHUDUpdateMaterial */
int C2VitaHUDRecordMaterial(br_material* material);                /* BrMaterialUpdate, tokens owned by the caller */
int C2VitaHUDRecordModel(br_model* model);                         /* BrModelUpdate, vertices */
int C2VitaHUDRecordScene(br_actor* root, br_actor* camera, br_pixelmap* colour, br_pixelmap* depth, br_actor* strings);
typedef struct {
    br_actor *root, *camera;
    br_pixelmap *colour, *depth;
    int x, y, bx, by, w, h;
} c2_text_scene;
int C2VitaHUDRecordTextBegin(const c2_text_scene* scene);
int C2VitaHUDRecordTextPage(br_actor* page);
#endif
