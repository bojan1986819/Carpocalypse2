#ifndef C2_TRACKBATCH_H
#define C2_TRACKBATCH_H

#include "c2_hooks.h"
#include "carpocalypse2_types.h"

/* br_model flag (unused by BRender): this model is drawn through a merged track block */
#define C2_MODF_BATCHED 0x4000

/* Port: merges the fixed track geometry into a few models per block of columns (see trackbatch.c). */
void C2TrackBatchBuild(tTrack_spec* pTrack_spec);
void C2TrackBatchDispose(void);

/* BrDbModelRender: the model to draw for this actor (a merged actor draws only its blended
 * faces, or nothing: NULL). */
br_model* C2TrackBatchRenderModel(const br_actor* pActor, br_model* pModel);

/* BrModelUpdate of a C2_MODF_BATCHED model: its blocks go back to the original models. */
void C2TrackBatchModelChanged(br_model* pModel);

/* RenderTrack: adds the enabled blocks overlapping the visible column rectangle. */
void C2TrackBatchRender(int pMin_x, int pMax_x, int pMin_z, int pMax_z);

/* RenderTrack, before the columns are drawn: takes changed objects out of the blocks about to be
 * drawn and re-checks a few column draw lists. */
void C2TrackBatchCheck(int pMin_x, int pMax_x, int pMin_z, int pMax_z);
void C2TrackBatchCheckAhead(void); /* Vita: starts the check of the next frame on the third core */

/* RenderTrack: draws column (pX, pZ) from its draw list (the actors of the column that still draw
 * something themselves). 0: no list, draw the column actor as usual. */
int C2TrackBatchRenderColumn(int pX, int pZ, br_actor* pColumn);

/* Whether RenderTrack draws the blocks before the columns (default) or after them. */
int C2TrackBatchBlocksFirst(void);

/* BrActorAdd/Remove/Relink/Free: the column holding pActor has changed. */
void C2TrackBatchActorChanged(br_actor* pActor);

#endif
