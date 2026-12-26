#ifndef GUARD_PHIL_H
#define GUARD_PHIL_H

#include "c2_hooks.h"
#include "carpocalypse2_types.h"

// ScalarToFraction

// FractionToScalar

// GetOrientationFromMatrix

// GetMatrixFromOrientation

// OmegaCompScalarTo16

// OmegaComp16ToScalar

// GetOmega16FromOmega

// GetOmegaFromOmega16

// GetObjectNetworkStuff

// GetVelocityAndPosition

// SizeOfObjectNetworkStuff

// WriteObjectNetworkStuff

// GetHierarchyNetworkStuff

// FindObject

// WriteHierarchyNetworkStuff

// GetHierarchyNetworkSize

// GetNetworkDataSize
extern int C2_HOOK_FASTCALL GetNetworkDataSize(tU8* pNet_data);

/* Port: true when an object hierarchy received from the network has a wrong record type, or is longer than the
 * space kept for it in tPhysics_object (0x294 up to 0x2fc, where a car's crush data starts). The original trusts the other computer. */
#ifdef CARPOCALYPSE2_MATCHING
#define C2_BAD_NETWORK_DATA(data) (0)
#else
extern const tU8* gC2_net_message_start;
extern const tU8* gC2_net_message_end;
extern int C2NetworkDataLength(const tU8* data, int room);
#define C2_BAD_NETWORK_DATA(data) (C2NetworkDataLength((const tU8*)(data), 0x2fc - 0x294) < 0)
#endif

// GetSingleMatrixFromNetworkData
extern int C2_HOOK_FASTCALL GetSingleMatrixFromNetworkData(tU8* pNet_data, br_matrix34* pMatrix);

// PHILInit

extern void C2_HOOK_FASTCALL PHILDisable(void);

// PHILAddObject

extern int C2_HOOK_FASTCALL PHILRemoveObject(tPhysics_object* pObject);

// PHILGetFirstObject

// PHILGetNextObject

extern tU32 C2_HOOK_FASTCALL PHILReturnObjectStatus(tPhysics_object* pObject);

// PHILMakeObjectPassive

extern int C2_HOOK_FASTCALL PHILMakeObjectPassive(tPhysics_object* pObject);

// PHILMakeObjectActive

// PHILSetPassiveObjectsMatrix

// PHILAddActiveObject

// PHILAddObjectImmediately

// PHILAddActiveObjectImmediately

// PHILSetObjectProperty

// PHILGetObjectProperty

// FlushQueuedAddsAndRemoves

// ChangedObjectsCallbacks

// ProcessDrag2

// ProcessDrag

// MarkObjectAndChildrenAsPassive

// SetStandardGravity

// ProcessGravity

// LevelOutOnSurface

// PHILMungeObjects

// PHILActivatePassive

// PHILInterpolateObjects

// PHILDoPhysics

// PHILApplyPHILObject

#endif // GUARD_PHIL_H
