#include "foxhollow_config.h"
#include "dolphin/os/OSReport.h"
#include "main/dll/objpathtransform_struct.h"
#include "main/shader.h"
#include "main/shader_map.h"
#include "main/debug.h"
#include "dolphin/math.h"
#include "main/model.h"
#include "main/objanim.h"
#include "main/model_engine.h"
#include "main/model_engine_ui.h"
#include "main/asset_load.h"
#include "dolphin/mtx.h"
#include "main/audio/sfx.h"
#include "main/audio/stream.h"
#include "main/camera_interface.h"
#include "main/dll/boneparticleeffect_interface.h"
#include "main/dll/dll_00E2_staff.h"
#include "main/dll/dll_0057_cameramodetitle.h"
#include "main/dll/modgfx_interface.h"
#include "main/dll_000A_expgfx.h"
#include "main/dll/waterfx_interface.h"
#include "game/objects/object.h"
#include "game/objects/object_setup.h"
#include "main/mapEvent.h"
#include "main/object_transform.h"
#include "main/objHitReact.h"
#include "main/obj_contact.h"
#include "main/objtype.h"
#include "main/obj_list.h"
#include "main/objhits.h"
#include "main/dll/player_state.h"
#include "main/objseq.h"
#include "main/loaded_file_flags.h"
#include "main/resource.h"
#include "main/vecmath.h"
#include "main/mm.h"
#include "main/texture.h"
#include "main/camera.h"
#include "sys/objects/lifecycle.h"
#include "main/object_update_list.h"
#include "sys/objects.h"
#include "main/newshadows_shadow.h"
#include "main/pi_dolphin.h"
#include "main/pi_data_file.h"
#include "main/track_dolphin.h"
#include "track/intersect.h"
#include "main/audio/sfx_trigger_ids.h"
#include "main/frame_timing.h"
#include "main/dll/player.h"
#include "string.h"
#include "main/dll/dll_0004_dummy04.h"
#include "main/dll/dll_0017_savegame.h"
#include "main/mapEventTypes.h"
#include "dolphin/mtx/vec.h"

s16 gObjPartitionPivot;
void* lbl_803DCBC0;
int* gObjFileOffsetTable;
int gObjFileCount;
u8* gObjTablesBinData;
int* gObjTablesBinIndex;
int gObjTablesBinCount;
u8** gObjFileBufferTable;
u8* gObjFileRefCount;
s16* gObjSeqToObjIdTable;
int gObjSeqToObjIdMax;
GameObject** gObjDeferredFreeList;
int gObjDeferredFreeCount;
GameObject** gObjPendingDefFreeList;
int gObjPendingDefFreeCount;
GameObject** gObjList;
int gObjCount;
ObjLinkedList gObjUpdateList;
u32 gObjUpdateFlags;
s8 gEffectBoxObjectCount;
int lbl_803DCB70;

int gObjDefCaptureMode = 2;
s16 gObjPlayerSpawnIdTable[2] = {0x1F, 0};

typedef struct ObjListObjectDef {
    u8 pad00[0x14];
    u32 objectId;
} ObjListObjectDef;

typedef struct CharSpawn {
    s16 id;
    u8 unk2;
    u8 unk3;
    u8 unk4;
    u8 unk5;
    u8 unk6;
    u8 unk7;
    f32 x;
    f32 y;
    f32 z;
    int mapId;
} CharSpawn;

#define OBJECT_CAMMODE_DEFAULT 0x42 /* default gameplay cameramode DLL */

/* special-cased seqIds (retail OBJECTS.bin names) */
#define OBJECT_SEQID_SABRE       0x0   /* "Sabre" - the player object */
#define OBJECT_SEQID_KRYSTAL     0x1f  /* "Krystal" - the player object */
#define OBJECT_SEQID_STAFF       0x69  /* "staff" (DLL 0xE2) */
#define OBJECT_SEQID_DIE_DUSTER  0x4f3 /* "DieDuster" (DLL 0x10E) */
#define OBJECT_SEQID_DIE_FOX     0x882 /* "DieFox" (DLL 0x10E) */
#define OBJECT_SEQID_DIE_KRYSTAL 0x887 /* "DieKrystal" (DLL 0x10E) */

/* GameObject::objectFlags lifecycle bits */
#define OBJECT_FLAG_IN_UPDATE_LIST 0x10 /* registered in gObjList / gObjUpdateList */
#define OBJECT_FLAG_FREED          0x40 /* Obj_FreeObject ran (double-free guard) */

/* ObjGroup ids (registered/unregistered in objSetupObject / Obj_FreeObject) */
#define OBJECT_OBJGROUP_HITBOX 6 /* joined when modelInstance flags & 0x40 (SKIP_RESET_UPDATE) */
#define OBJECT_OBJGROUP_GROUP8 8 /* joined when modelInstance->group8RegistrationCount > 0 */

enum {
    OBJ_LIST_CAPACITY = 600,
    OBJ_DEFERRED_FREE_CAPACITY = 400,
    OBJ_PENDING_DEF_FREE_CAPACITY = 24
};

/* loadCharacter model-load config word, passed to ObjModel_Load etc. */
#define OBJLOAD_FLAG_HAS_SHADOW    0x0002 /* modelDef->shadowType != 0 */
#define OBJLOAD_FLAG_ANIM_EVENTS   0x0040 /* allocate anim move-event table */
#define OBJLOAD_FLAG_WEAPON_DA     0x0100 /* allocate weapon-DA table */
#define OBJLOAD_FLAG_SINGLE_MODEL  0x0200 /* skip multi-model loop (modelDef->flags & 1) */
#define OBJLOAD_FLAG_INDEXED_MODEL 0x0400 /* load one model at index encoded in bits 11-14 */
#define OBJLOAD_FLAG_SHADOW_TYPE3  0x8000 /* modelDef->shadowType == 3 */

GameObject* gEffectBoxObjects[20];

void Obj_RegisterObject(GameObject* obj, int b);
void* loadModLines(int n, s16* out);

u8 gObjCameraSetupBlock[32] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x3C, 0x00, 0x5A, 0x00, 0x55, 0x1E, 0x14,
};

char sObjSetupObjectLoadingLockedWarning[] = "<objSetupObject>  loading is locked can't setup objno %d\n";

char sObjDebugStrings[] = {
    0x4C, 0x4F, 0x41, 0x44, 0x45, 0x44, 0x20, 0x4F, 0x42, 0x4A, 0x45, 0x43, 0x54, 0x20, 0x25, 0x73, 0x0A, 0x00,
    0x00, 0x00, 0x3D, 0x3D, 0x3D, 0x3D, 0x3D, 0x3D, 0x3D, 0x20, 0x20, 0x4F, 0x42, 0x4A, 0x46, 0x52, 0x45, 0x45,
    0x41, 0x4C, 0x4C, 0x20, 0x0A, 0x00, 0x00, 0x00, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x20, 0x20, 0x20,
    0x20, 0x4C, 0x4F, 0x41, 0x44, 0x49, 0x4E, 0x47, 0x20, 0x43, 0x48, 0x41, 0x52, 0x41, 0x43, 0x54, 0x45, 0x52,
    0x20, 0x20, 0x20, 0x20, 0x20, 0x6D, 0x61, 0x70, 0x74, 0x79, 0x70, 0x65, 0x20, 0x25, 0x64, 0x20, 0x20, 0x70,
    0x6C, 0x61, 0x79, 0x65, 0x72, 0x6E, 0x6F, 0x20, 0x25, 0x64, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x00,
};

char sObjFreeObjdefError[] = "objFreeObjdef: Error!! (%d)\n";

char sObjFreeNonExistentObjectWarning[] = "Tried to free non-existent object\n";

char sObjUnknownTypeUsingDummyObjectWarning[] =
    "Warning: Unknown object type '%d/%d romdefno %d', using DummyObject (128)\n";

void Obj_RunInitCallback(GameObject* obj, void* cb, int flags);
void ObjAnim_LoadMoveEvents(u8* obj, int dummy, ObjAnimEventTable* eventTable, u32 moveId, u8 load);

void doNothing_afterRenderObject(void) {
}

void doNothing_beforeRenderObject(int a) {
}

void Obj_UpdateRollingRotation(GameObject* obj) {
    f32 m2[12];
    f32 rot[12];
    f32 vecA[3];
    f32 vecB[3];
    f32 cross[3];
    f32 len;
    f32 dz;
    f32 dx;
    f32 denom;
    f32 sum;

    len = 6.284f * obj->anim.hitboxScale;
    denom = len * obj->anim.rootMotionScale;
    dx = ((obj->anim.previousLocalPosZ - gMapSavedPlayerOffsetZ) - (obj->anim.localPosZ - playerMapOffsetZ)) / denom;
    dz = ((obj->anim.localPosX - gMapSavedPlayerOffsetX) - (obj->anim.previousLocalPosX - playerMapOffsetX)) / denom;
    sum = dz * dz + dx * dx;
    if (sum > 0.0f) {
        len = sqrtf(sum);
        vecA[0] = dz / len;
        vecA[1] = 0.0f;
        vecA[2] = -dx / len;
        vecB[0] = 0.0f;
        vecB[1] = 1.0f;
        vecB[2] = 0.0f;
        PSVECCrossProduct((Vec*)vecA, (Vec*)vecB, (Vec*)cross);
        PSMTXRotAxisRad((MtxPtr)rot, (Vec*)cross, 3.142f * (2.0f * -len));
        setMatrixFromObjectTransposed(obj, m2);
        m2[3] = 0.0f;
        m2[7] = 0.0f;
        m2[11] = 0.0f;
        PSMTXConcat((MtxPtr)rot, (MtxPtr)m2, (MtxPtr)rot);
        vecA[0] = rot[8];
        vecA[1] = rot[9];
        vecA[2] = rot[10];
        vecB[0] = rot[4];
        vecB[1] = rot[5];
        vecB[2] = rot[6];
        basisVectorsToEulerAngles(vecA, vecB, &obj->anim.rotZ, &obj->anim.rotY, (s16*)obj);
    }
}
void Obj_SetModelRenderOpAlpha(GameObject* obj, u8 alpha) {
    ObjAnimComponent* objAnim;
    ModelFileHeader* modelFile;
    int renderOpIndex;
    ObjModel* model;

    objAnim = &obj->anim;
    model = objAnim->modelBanks[objAnim->bankIndex];
    if (model != NULL) {
        modelFile = model->file;
        if (modelFile != NULL) {
            for (renderOpIndex = 0; renderOpIndex < modelFile->renderOpCount; renderOpIndex++) {
                ObjModel_GetRenderOp(modelFile, renderOpIndex)->alphaOverride = alpha;
            }
        }
    }
}

void Obj_SetModelSlotIndex(GameObject* obj, int slotIndex) {
    obj->anim.mapEventSlot = slotIndex;
}

void Obj_ClearModelSlotIndex(GameObject* obj) {
    obj->anim.mapEventSlot = -1;
}

void Obj_ClearModelColorFadeRecursive(GameObject* obj) {
    int i;

    obj->colorFadeFrames = 0;
    obj->colorFadeFlags &= ~(OBJ_COLOR_FADE_FLAG_ACTIVE | OBJ_COLOR_FADE_FLAG_INCREASING);
    i = 0;
    while (i < obj->childCount) {
        Obj_ClearModelColorFadeRecursive((GameObject*)obj->childObjs[i]);
        i++;
    }
}

void Obj_TickModelColorFadeRecursive(GameObject* obj) {
    f32 alpha;
    GameObject* childScan;
    int i;

    if ((obj->colorFadeFlags & OBJ_COLOR_FADE_FLAG_INCREASING) != 0) {
        alpha = obj->colorFadeAlpha + FH_ISTEPF(12.0f);
    } else {
        alpha = obj->colorFadeAlpha - FH_ISTEPF(12.0f);
    }

    if (alpha < 0.0f) {
        alpha = -alpha;
        obj->colorFadeFlags ^= OBJ_COLOR_FADE_FLAG_INCREASING;
    } else if (alpha > 127.0f) {
        alpha = 127.0f - (alpha - 127.0f);
        obj->colorFadeFlags ^= OBJ_COLOR_FADE_FLAG_INCREASING;
    }

    obj->colorFadeAlpha = alpha;
    if ((obj->colorFadeFlags & OBJ_COLOR_FADE_FLAG_INFINITE) == 0) {
        obj->colorFadeFrames -= framesThisStep;
        if (obj->colorFadeFrames <= 0 && obj->ownerObj == NULL) {
            Obj_ClearModelColorFadeRecursive(obj);
        }
    }

    i = 0;
    childScan = (GameObject*)((u8*)obj);
    while (i < obj->childCount) {
        Obj_TickModelColorFadeRecursive(childScan->childObjs[i]);
        i++;
    }
}

int objGetFlagsE5_2(u8* obj) {
    return ((GameObject*)obj)->colorFadeFlags & OBJ_COLOR_FADE_FLAG_ACTIVE;
}

void Obj_SetModelColorFadeRecursive(GameObject* obj, int frames, u8 red, u8 green, u8 blue, u8 startAtHalf) {
    GameObject* childScan;
    int i;
    int f;

    obj->colorFadeFrames = frames;
    f = obj->colorFadeFlags;
    f &= ~OBJ_COLOR_FADE_FLAG_INCREASING;
    obj->colorFadeFlags = (u8)f;
    f = obj->colorFadeFlags;
    f |= OBJ_COLOR_FADE_FLAG_ACTIVE;
    obj->colorFadeFlags = (u8)f;
    obj->colorFadeRed = red;
    obj->colorFadeGreen = green;
    obj->colorFadeBlue = blue;
    if (frames == 10000) {
        f = obj->colorFadeFlags;
        f |= OBJ_COLOR_FADE_FLAG_INFINITE;
        obj->colorFadeFlags = (u8)f;
    } else {
        f = obj->colorFadeFlags;
        f &= ~OBJ_COLOR_FADE_FLAG_INFINITE;
        obj->colorFadeFlags = (u8)f;
    }
    if (startAtHalf != 0) {
        f = 0x7f;
        obj->colorFadeAlpha = (u8)f;
    } else {
        f = 0;
        obj->colorFadeAlpha = (u8)f;
    }

    i = 0;
    childScan = (GameObject*)((u8*)obj);
    while (i < obj->childCount) {
        Obj_SetModelColorFadeRecursive(childScan->childObjs[i], frames, red, green, blue, startAtHalf);
        i++;
    }
}
void Obj_SetModelColorOverrideRecursive(GameObject* obj, u8 red, u8 green, u8 blue, u8 alpha, u8 enabled) {
    GameObject* childScan;
    int i;

    if (enabled != 0) {
        obj->colorFadeFlags |= OBJ_COLOR_FADE_FLAG_OVERRIDE;
        obj->colorFadeRed = red;
        obj->colorFadeGreen = green;
        obj->colorFadeBlue = blue;
        obj->colorFadeAlpha = alpha;
    } else {
        obj->colorFadeFlags &= ~OBJ_COLOR_FADE_FLAG_OVERRIDE;
    }

    i = 0;
    childScan = (GameObject*)((u8*)obj);
    while (i < obj->childCount) {
        Obj_SetModelColorOverrideRecursive(childScan->childObjs[i], red, green, blue, alpha, enabled);
        i++;
    }
}

void Obj_Shatter(GameObject* obj) {
    obj->colorFadeFrames = 0;
    obj->colorFadeFlags &= ~OBJ_COLOR_FADE_FLAG_FROZEN;
    obj->fadeCounter = 0;
    ObjModel_ClearRenderAttachment(obj->anim.modelBanks[obj->anim.bankIndex]);
    (*gBoneParticleEffectInterface)->spawnEffect(obj, 0x7fb, NULL, 0x50, NULL);
    (*gBoneParticleEffectInterface)->spawnEffect(obj, 0x7fc, NULL, 0x32, NULL);
}

int objIsFrozen(GameObject* obj) {
    return obj->colorFadeFlags & OBJ_COLOR_FADE_FLAG_FROZEN;
}

void Obj_StartModelFadeIn(GameObject* obj, int frames) {
    ObjAnimComponent* objAnim;
    f32 mtx[16];
    int fadeLimit;
    s16 objType;

    objAnim = &obj->anim;
    fadeLimit = 10;
    objType = obj->anim.classId;
    if (objType == 0x1c || objType == 0x6d || objType == 0x2a) {
        fadeLimit = 40;
    }
    if ((obj->anim.modelInstance->effectFlags & 1) != 0) {
        if (obj->fadeCounter < fadeLimit) {
            obj->fadeCounter += gFhTickStep;
            Obj_SetModelColorFadeRecursive(obj, 0x1e, 0xa0, 0xff, 0xff, 0);
        }
        if (obj->fadeCounter == fadeLimit) {
            if ((obj->colorFadeFlags & OBJ_COLOR_FADE_FLAG_ACTIVE) != 0) {
                Obj_ClearModelColorFadeRecursive(obj);
            }
            obj->colorFadeFrames = frames;
            obj->colorFadeFlags = (u8)(obj->colorFadeFlags | OBJ_COLOR_FADE_FLAG_FROZEN);
            Obj_BuildWorldTransformMatrix(obj, mtx, 0);
            ObjModel_EnableDefaultRenderCallback(obj, objAnim->modelBanks[objAnim->bankIndex], mtx, 1,
                                                 obj->anim.hitboxScale * obj->anim.rootMotionScale);
            (*gBoneParticleEffectInterface)->spawnEffect(obj, 0x7fc, NULL, 0x64, NULL);
        }
    }
}

void Obj_TransformLocalVectorByWorldMatrix(GameObject* obj, f32* src, f32* dst) {
    f32 mtx[16];
    Obj_BuildWorldTransformMatrix(obj, mtx, 0);
    PSMTXMultVecSR((MtxPtr)mtx, (Vec*)src, (Vec*)dst);
}

void Obj_TransformLocalPointByWorldMatrix(GameObject* obj, f32* src, f32* dst, u8 flag) {
    f32 savedZ;
    f32 mtx[16];
    if (flag) {
        savedZ = obj->anim.rootMotionScale;
        obj->anim.rootMotionScale = 1.0f;
    }
    Obj_BuildWorldTransformMatrix(obj, mtx, 0);
    PSMTXMultVec((MtxPtr)mtx, (Vec*)src, (Vec*)dst);
    if (flag) {
        obj->anim.rootMotionScale = savedZ;
    }
    dst[0] += playerMapOffsetX;
    dst[2] += playerMapOffsetZ;
}

void objWorldToLocalPos(f32* out, MatrixTransform* transform, f32* in) {
    f32 rotated[3];
    MatrixTransform inverse;
    _Alignas(8) f32 rotMtx[16];
    f32 transposed[16];

    inverse.x = -transform->x;
    inverse.y = -transform->y;
    inverse.z = -transform->z;
    inverse.rotX = -transform->rotX;
    inverse.rotY = -transform->rotY;
    inverse.rotZ = -transform->rotZ;
    inverse.scale = 1.0f;
    mtxRotateByVec3s(rotMtx, &inverse);
    mtx44Transpose(rotMtx, transposed);
    PSMTXMultVec((MtxPtr)transposed, (Vec*)in, (Vec*)rotated);
    {
        struct WLPVec3 {
            int x, y, z;
        };
        *(struct WLPVec3*)out = *(struct WLPVec3*)rotated;
    }
}

void Obj_BuildInverseWorldTransformMatrix(GameObject* obj, f32* out) {
    ObjPathTransform transform;
    f32 rotMtx[16];

    if (obj->anim.parent == NULL) {
        obj->anim.localPosX -= playerMapOffsetX;
        obj->anim.localPosZ -= playerMapOffsetZ;
    }
    transform.x = -obj->anim.localPosX;
    transform.y = -obj->anim.localPosY;
    transform.z = -obj->anim.localPosZ;
    transform.rotX = -obj->anim.rotX;
    transform.rotY = -obj->anim.rotY;
    transform.rotZ = -obj->anim.rotZ;
    transform.scale = 1.0f;
    mtxRotateByVec3s(rotMtx, &transform);
    mtx44Transpose(rotMtx, out);
    if (obj->anim.parent == NULL) {
        obj->anim.localPosX += playerMapOffsetX;
        obj->anim.localPosZ += playerMapOffsetZ;
    }
}

void Obj_BuildWorldTransformMatrix(GameObject* obj, f32* mtx, int flags) {
    f32 savedZ;
    f32 pos;
    f32 newPos;
    f32 scale;
    f32 parentMtx[16];
    GameObject* parent;
    int objFlags;

    parent = obj->anim.parent;
    if (parent == NULL) {
        pos = obj->anim.localPosX;
        newPos = pos - playerMapOffsetX;
        obj->anim.localPosX = newPos;
        pos = obj->anim.localPosZ;
        newPos = pos - playerMapOffsetZ;
        obj->anim.localPosZ = newPos;
    }
    if ((u8)flags != 0) {
        savedZ = obj->anim.rootMotionScale;
        objFlags = obj->objectFlags;
        objFlags &= 0x8;
        if (objFlags == 0) {
            scale = 1.0f;
            obj->anim.rootMotionScale = scale;
        }
    }
    setMatrixFromObjectTransposed(obj, mtx);
    if ((u8)flags != 0) {
        scale = savedZ;
        obj->anim.rootMotionScale = scale;
    }
    parent = obj->anim.parent;
    if (parent == NULL) {
        pos = obj->anim.localPosX;
        newPos = pos + playerMapOffsetX;
        obj->anim.localPosX = newPos;
        pos = obj->anim.localPosZ;
        newPos = pos + playerMapOffsetZ;
        obj->anim.localPosZ = newPos;
    } else {
        Obj_BuildWorldTransformMatrix(parent, parentMtx, 1);
        PSMTXConcat((MtxPtr)parentMtx, (MtxPtr)mtx, (MtxPtr)mtx);
    }
}

/* Must match FH_KRYSTAL_MODEL_ID in model.c; a private id so the original cutscene Krystal
 * (real model 1256) keeps her own model and animations. */
#define FH_KRYSTAL_SWAP_MODEL_ID 0x7E00
static int sFhPlayerLoadFlags = 0x1cb;
static ObjModel* sFhKrystalModel = NULL;
static GameObject* sFhKrystalOwner = NULL;
static ObjModel* sFhKrystalSavedModel = NULL;
static int sFhKrystalBank = -1;
static f32 sFhKrystalHolster[3];
static int sFhKrystalHolsterValid = 0;

static void fhKrystalCopyAnimState(ObjModel* from, ObjModel* to) {
    if (from == NULL || to == NULL || from == to) {
        return;
    }
    if (from->animStateA != NULL && to->animStateA != NULL) {
        memcpy(to->animStateA, from->animStateA, sizeof(ObjAnimState));
    }
    if (from->animStateB != NULL && to->animStateB != NULL) {
        memcpy(to->animStateB, from->animStateB, sizeof(ObjAnimState));
    }
}

int fhKrystalIsActive(void* objPtr) {
    GameObject* obj = (GameObject*)objPtr;
    if (obj == NULL || obj != sFhKrystalOwner || sFhKrystalModel == NULL || sFhKrystalBank < 0 ||
        obj->anim.modelBanks == NULL || obj->anim.bankIndex != sFhKrystalBank) {
        return 0;
    }
    return obj->anim.modelBanks[sFhKrystalBank] == sFhKrystalModel;
}

static void fhKrystalFreeModel(void) {
    if (sFhKrystalModel != NULL) {
        ObjModel_Release((u8*)sFhKrystalModel);
        mm_free(sFhKrystalModel);
        sFhKrystalModel = NULL;
    }
    sFhKrystalOwner = NULL;
    sFhKrystalHolsterValid = 0;
}

static ObjModel* fhKrystalEnsureModel(GameObject* obj) {
    int kSize = 0;
    u8* raw;
    ObjModel* inst;
    if (sFhKrystalModel != NULL && sFhKrystalOwner == obj) {
        return sFhKrystalModel;
    }
    fhKrystalFreeModel();
    raw = (u8*)ObjModel_Load(-FH_KRYSTAL_SWAP_MODEL_ID, sFhPlayerLoadFlags, &kSize);
    if (raw == NULL || kSize <= 0) {
        return NULL;
    }
    inst = (ObjModel*)mmAlloc(kSize + 0x20, 0xe, 0);
    if (inst == NULL) {
        return NULL;
    }
    memset(inst, 0, kSize + 0x20);
    ObjModel_LoadAnimData(raw, sFhPlayerLoadFlags, (u8*)inst);
    ObjModel_LoadRenderOpTextures(inst, obj);
    modelInitBones(obj->anim.rootMotionScale, inst);
    sFhKrystalModel = inst;
    sFhKrystalOwner = obj;
    return inst;
}

static void fhKrystalTransferRenderState(ObjModel* from, ObjModel* to) {
    to->renderCallback = from->renderCallback;
    to->postRenderCallback = from->postRenderCallback;
    if (to->renderAttachment != NULL && to->renderAttachment != from->renderAttachment) {
        mm_free(to->renderAttachment);
    }
    to->renderAttachment = from->renderAttachment;
    from->renderAttachment = NULL;
}

static const u8* fhKrystalFindTorsoVolume(ModelFileHeader* hdr, int joint) {
    int i;
    const u8* best = NULL;
    if (hdr == NULL || hdr->hitVolumes == NULL) {
        return NULL;
    }
    for (i = 0; i < hdr->hitVolumeCount; i++) {
        const u8* v = hdr->hitVolumes + i * 0x18;
        if (*(const s16*)v == joint && (best == NULL || *(const f32*)(v + 4) > *(const f32*)(best + 4))) {
            best = v;
        }
    }
    return best;
}

static void fhKrystalComputeHolster(GameObject* obj, ObjModel* fox, ObjModel* krystal) {
    ObjAttachPoint* ap;
    const u8* fv;
    const u8* kv;
    f32 fr;
    f32 kr;
    f32 scale;
    int joint;
    int i;
    if (sFhKrystalHolsterValid) {
        return;
    }
    if (obj->anim.modelInstance == NULL || obj->anim.modelInstance->attachPoints == NULL ||
        obj->anim.modelInstance->attachPointCount <= 2) {
        return;
    }
    ap = &obj->anim.modelInstance->attachPoints[2];
    joint = ap->joints[obj->anim.bankIndex];
    if (joint < 0) {
        return;
    }
    fv = fhKrystalFindTorsoVolume(fox->file, joint);
    kv = fhKrystalFindTorsoVolume(krystal->file, joint);
    if (fv == NULL || kv == NULL) {
        return;
    }
    fr = *(const f32*)(fv + 4);
    kr = *(const f32*)(kv + 4);
    if (fr <= 0.0f || kr <= 0.0f) {
        return;
    }
    scale = kr / fr;
    for (i = 0; i < 3; i++) {
        f32 fc = *(const f32*)(fv + 8 + i * 4);
        f32 kc = *(const f32*)(kv + 8 + i * 4);
        sFhKrystalHolster[i] = kc + (ap->pos[i] - fc) * scale;
    }
    sFhKrystalHolster[2] += 2.0f;
    sFhKrystalHolsterValid = 1;
}

int fhKrystalHolsterPos(void* parentPtr, int slot, f32* out) {
    GameObject* parent = (GameObject*)parentPtr;
    if (slot != 2 || !sFhKrystalHolsterValid || parent == NULL || parent != sFhKrystalOwner || sFhKrystalBank < 0 ||
        sFhKrystalModel == NULL || parent->anim.modelBanks == NULL ||
        parent->anim.bankIndex != sFhKrystalBank || parent->anim.modelBanks[sFhKrystalBank] != sFhKrystalModel) {
        return 0;
    }
    out[0] = sFhKrystalHolster[0];
    out[1] = sFhKrystalHolster[1];
    out[2] = sFhKrystalHolster[2];
    return 1;
}

static int fhKrystalChainDelta(int joint, const f32* rootMtx, f32* outDelta) {
    ModelFileHeader* kf;
    ModelFileHeader* ff;
    const ModelBone* kb;
    const ModelBone* fb;
    f32 d[3];
    int j;
    int guard;
    if (sFhKrystalModel == NULL || sFhKrystalSavedModel == NULL) {
        return 0;
    }
    kf = sFhKrystalModel->file;
    ff = sFhKrystalSavedModel->file;
    if (joint < 0 || kf == NULL || ff == NULL || kf->jointData == NULL || ff->jointData == NULL ||
        kf->jointCount != ff->jointCount || joint >= (int)kf->jointCount) {
        return 0;
    }
    outDelta[0] = 0.0f;
    outDelta[1] = 0.0f;
    outDelta[2] = 0.0f;
    j = joint;
    for (guard = 0; j >= 0 && guard < (int)kf->jointCount; guard++) {
        const f32* pm;
        int p;
        kb = (const ModelBone*)(kf->jointData + j * sizeof(ModelBone));
        fb = (const ModelBone*)(ff->jointData + j * sizeof(ModelBone));
        if (kb->parent != fb->parent || (kb->idx[0] & 0x7f) != j) {
            return 0;
        }
        p = (j == 0) ? -1 : kb->parent;
        pm = (p < 0) ? rootMtx : (const f32*)ObjModel_GetJointMatrix((u8*)sFhKrystalModel, p);
        d[0] = fb->head[0] - kb->head[0];
        d[1] = fb->head[1] - kb->head[1];
        d[2] = fb->head[2] - kb->head[2];
        outDelta[0] += pm[0] * d[0] + pm[1] * d[1] + pm[2] * d[2];
        outDelta[1] += pm[4] * d[0] + pm[5] * d[1] + pm[6] * d[2];
        outDelta[2] += pm[8] * d[0] + pm[9] * d[1] + pm[10] * d[2];
        j = p;
    }
    return j < 0;
}

int fhKrystalFoxJointDelta(void* parentPtr, int joint, f32* outDelta) {
    GameObject* parent = (GameObject*)parentPtr;
    f32 rootMtx[16];
    if (!fhKrystalIsActive(parent)) {
        return 0;
    }
    Obj_BuildWorldTransformMatrix(parent, rootMtx, 0);
    return fhKrystalChainDelta(joint, rootMtx, outDelta);
}

/* Pose Fox's own skeleton with Krystal's current animation state (she plays Fox's animations), so props
   in her hand can copy exactly where they sit in his. Fox's model is kept, unrendered, during the swap; its
   own animation state is saved and restored around the evaluation. */
void ObjModel_UpdateAnimMatrices(ObjModel* model, ModelFileHeader* blend, GameObject* obj, f32* dst);
static int sFhFoxPoseValid;
int fhKrystalPoseFox(void* objPtr) {
    GameObject* obj = (GameObject*)objPtr;
    ObjModel* fox = sFhKrystalSavedModel;
    ObjModel* kr = sFhKrystalModel;
    ObjAnimState sa, sb;
    f32 wm[16];
    sFhFoxPoseValid = 0;
    if (!fhKrystalIsActive(obj) || fox == NULL || kr == NULL || fox->file == NULL || fox->animStateA == NULL ||
        kr->animStateA == NULL || fox->file->jointCount != kr->file->jointCount || fox->file->animationCount == 0) {
        return 0;
    }
    sa = *fox->animStateA;
    if (fox->animStateB != NULL) {
        sb = *fox->animStateB;
    }
    fhKrystalCopyAnimState(kr, fox);
    Obj_BuildWorldTransformMatrix(obj, wm, 0);
    ObjModel_UpdateAnimMatrices(fox, fox->file, obj, wm);
    *fox->animStateA = sa;
    if (fox->animStateB != NULL) {
        *fox->animStateB = sb;
    }
    sFhFoxPoseValid = 1;
    return 1;
}
/* 1 if joint is `ancestor` or hangs below it in Krystal's skeleton (e.g. a finger under the hand). */
int fhKrystalJointUnder(int joint, int ancestor) {
    ModelFileHeader* f;
    int guard;
    if (sFhKrystalModel == NULL || (f = sFhKrystalModel->file) == NULL || f->jointData == NULL) {
        return 0;
    }
    for (guard = 0; joint >= 0 && joint < (int)f->jointCount && guard < 64; guard++) {
        if (joint == ancestor) {
            return 1;
        }
        joint = ((const ModelBone*)(f->jointData + joint * sizeof(ModelBone)))->parent;
    }
    return 0;
}
const f32* fhKrystalFoxPosedJoint(int joint) {
    if (!sFhFoxPoseValid || sFhKrystalSavedModel == NULL || joint < 0 ||
        joint >= (int)sFhKrystalSavedModel->file->jointCount) {
        return NULL;
    }
    return (const f32*)ObjModel_GetJointMatrix((u8*)sFhKrystalSavedModel, joint);
}

int fhKrystalFingerGripDelta(int joint, int upTo, f32* outDelta) {
    ModelFileHeader* kf;
    ModelFileHeader* ff;
    int j;
    int guard;
    if (sFhKrystalModel == NULL || sFhKrystalSavedModel == NULL) {
        return 0;
    }
    kf = sFhKrystalModel->file;
    ff = sFhKrystalSavedModel->file;
    if (joint < 0 || kf == NULL || ff == NULL || kf->jointData == NULL || ff->jointData == NULL ||
        kf->jointCount != ff->jointCount || joint >= (int)kf->jointCount) {
        return 0;
    }
    outDelta[0] = 0.0f;
    outDelta[1] = 0.0f;
    outDelta[2] = 0.0f;
    j = joint;
    for (guard = 0; j > 0 && j != upTo && guard < (int)kf->jointCount; guard++) {
        const ModelBone* kb = (const ModelBone*)(kf->jointData + j * sizeof(ModelBone));
        const ModelBone* fb = (const ModelBone*)(ff->jointData + j * sizeof(ModelBone));
        const f32* pm;
        f32 d[3];
        if (kb->parent != fb->parent || kb->parent < 0) {
            return 0;
        }
        pm = (const f32*)ObjModel_GetJointMatrix((u8*)sFhKrystalModel, kb->parent);
        d[0] = fb->head[0] - kb->head[0];
        d[1] = fb->head[1] - kb->head[1];
        d[2] = fb->head[2] - kb->head[2];
        outDelta[0] += pm[0] * d[0] + pm[1] * d[1] + pm[2] * d[2];
        outDelta[1] += pm[4] * d[0] + pm[5] * d[1] + pm[6] * d[2];
        outDelta[2] += pm[8] * d[0] + pm[9] * d[1] + pm[10] * d[2];
        j = kb->parent;
    }
    return j == upTo;
}

static int fhKrystalSeqHandDelta(GameObject* obj, ObjModel* model, const f32* rootMtx, f32* outDelta) {
    PlayerState* inner;
    if (model != sFhKrystalModel || getCurSeqNo() == 0 || !fhKrystalIsActive(obj) || sFhKrystalSavedModel == NULL ||
        obj->extra == NULL || obj->anim.modelInstance == NULL || obj->anim.modelInstance->attachPoints == NULL ||
        obj->anim.modelInstance->attachPointCount <= 0) {
        return 0;
    }
    inner = (PlayerState*)obj->extra;
    if (inner->staffGrown == 0) {
        return 0;
    }
    return fhKrystalChainDelta(obj->anim.modelInstance->attachPoints[0].joints[obj->anim.bankIndex], rootMtx,
                               outDelta);
}

static int fhKrystalJointForKey(GameObject* obj, int key) {
    ObjDef* def = obj->anim.modelInstance;
    int stride;
    int i;
    if (def == NULL || def->jointData == NULL || obj->anim.bankIndex < 0) {
        return -1;
    }
    stride = def->modelCount + 1;
    for (i = 0; i < (int)def->jointCount; i++) {
        const u8* e = (const u8*)def->jointData + i * stride;
        if (e[0] == key) {
            int jj = e[1 + obj->anim.bankIndex];
            return jj == 0xff ? -1 : jj;
        }
    }
    return -1;
}

/* Cutscene cameras are placed for Fox's head. As Krystal, move the camera by (her head - Fox's head) so her
   head sits in frame exactly where his would (fixes her head clipping/out of frame in the item pickup). */
int fhKrystalSeqCameraShift(f32* out) {
    GameObject* obj = sFhKrystalOwner;
    f32 rootMtx[16];
    f32 d[3];
    int head;
    if (obj == NULL || getCurSeqNo() == 0 || !fhKrystalIsActive(obj)) {
        return 0;
    }
    head = fhKrystalJointForKey(obj, 9);
    if (head < 0) {
        return 0;
    }
    Obj_BuildWorldTransformMatrix(obj, rootMtx, 0);
    if (!fhKrystalChainDelta(head, rootMtx, d)) {
        return 0;
    }
    out[0] = -d[0];
    out[1] = -d[1];
    out[2] = -d[2];
    if (out[0] * out[0] + out[1] * out[1] + out[2] * out[2] > 40.0f * 40.0f) {
        return 0; /* implausible: leave the camera alone */
    }
    return 1;
}

extern GameObject* gPlayerPathObject;
extern GameObject* gPlayerEggObject;
extern GameObject* gPlayerStaffObject;

int fhKrystalPropRetarget(void* parentPtr, void* childPtr, int joint, f32* outDelta) {
    GameObject* parent = (GameObject*)parentPtr;
    GameObject* child = (GameObject*)childPtr;
    f32 rootMtx[16];
    f32 dJ[3];
    f32 dH[3];
    f32 jf[3];
    f32 hf[3];
    f32 v[3];
    const f32* mj;
    const f32* mh;
    const f32* m0;
    f32 dist;
    f32 len;
    f32 w;
    int head;
    if (child == NULL || joint < 0 || getCurSeqNo() == 0 || !fhKrystalIsActive(parent) ||
        child == gPlayerPathObject || child == gPlayerEggObject || child == gPlayerStaffObject) {
        return 0;
    }
    head = fhKrystalJointForKey(parent, 9);
    if (head < 0 || head == joint) {
        return 0;
    }
    Obj_BuildWorldTransformMatrix(parent, rootMtx, 0);
    if (!fhKrystalChainDelta(joint, rootMtx, dJ) || !fhKrystalChainDelta(head, rootMtx, dH)) {
        return 0;
    }
    mj = (const f32*)ObjModel_GetJointMatrix((u8*)sFhKrystalModel, joint);
    mh = (const f32*)ObjModel_GetJointMatrix((u8*)sFhKrystalModel, head);
    m0 = (const f32*)ObjModel_GetJointMatrix((u8*)sFhKrystalModel, 0);
    jf[0] = mj[3] + dJ[0];
    jf[1] = mj[7] + dJ[1];
    jf[2] = mj[11] + dJ[2];
    hf[0] = mh[3] + dH[0];
    hf[1] = mh[7] + dH[1];
    hf[2] = mh[11] + dH[2];
    v[0] = jf[0] - hf[0];
    v[1] = jf[1] - hf[1];
    v[2] = jf[2] - hf[2];
    dist = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    v[0] = mh[3] - m0[3];
    v[1] = mh[7] - m0[7];
    v[2] = mh[11] - m0[11];
    len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (len <= 0.0f) {
        return 0;
    }
    w = (0.5f * len - dist) / (0.25f * len);
    if (w <= 0.0f) {
        return 0;
    }
    if (w > 1.0f) {
        w = 1.0f;
    }
    outDelta[0] = w * (dJ[0] - dH[0]);
    outDelta[1] = w * (dJ[1] - dH[1]);
    outDelta[2] = w * (dJ[2] - dH[2]);
    return 1;
}

float fhKrystalStaffTuneDrop(void);

static void fhKrystalSwitchBodyDrop(GameObject* obj, ObjModel* model) {
    static f32 sBlend;
    f32 target;
    f32 drop;
    int mv;
    int i;
    if (obj == NULL || model != sFhKrystalModel || !fhKrystalIsActive(obj)) {
        return;
    }
    mv = obj->anim.currentMove;
    target = (mv >= 0xdd && mv <= 0xe5) ? 1.0f : 0.0f;
    {
        f32 step = 0.2f * timeDelta;
        if (step > 1.0f) {
            step = 1.0f;
        }
        sBlend += (target - sBlend) * step;
        if (sBlend < 0.001f) {
            sBlend = 0.0f;
        }
    }
    drop = fhKrystalStaffTuneDrop() * sBlend;
    if (drop == 0.0f) {
        return;
    }
    for (i = 0; i < (int)model->file->jointCount; i++) {
        f32* m = (f32*)ObjModel_GetJointMatrix((u8*)model, i);
        m[7] -= drop;
    }
}

void fhKrystalApplySeqBodyShift(GameObject* obj, ObjModel* model, const f32* rootMtx) {
    f32 delta[3];
    int i;
    fhKrystalSwitchBodyDrop(obj, model);
    if (obj == NULL || rootMtx == NULL || !fhKrystalSeqHandDelta(obj, model, rootMtx, delta)) {
        return;
    }
    delta[1] = 0.0f;
    for (i = 0; i < (int)model->file->jointCount; i++) {
        f32* m = (f32*)ObjModel_GetJointMatrix((u8*)model, i);
        m[3] += delta[0];
        m[7] += delta[1];
        m[11] += delta[2];
    }
}

#define FH_KRYSTAL_STAFF_MAX_JOINTS 32

static int fhKrystalAffineInverse(const f32* m, f32* out) {
    f32 a = m[0], b = m[1], c = m[2];
    f32 d = m[4], e = m[5], f = m[6];
    f32 g = m[8], h = m[9], k = m[10];
    f32 A = e * k - f * h;
    f32 B = f * g - d * k;
    f32 C = d * h - e * g;
    f32 det = a * A + b * B + c * C;
    f32 inv;
    if (det > -1.0e-12f && det < 1.0e-12f) {
        return 0;
    }
    inv = 1.0f / det;
    out[0] = A * inv;
    out[1] = (c * h - b * k) * inv;
    out[2] = (b * f - c * e) * inv;
    out[4] = B * inv;
    out[5] = (a * k - c * g) * inv;
    out[6] = (c * d - a * f) * inv;
    out[8] = C * inv;
    out[9] = (b * g - a * h) * inv;
    out[10] = (a * e - b * d) * inv;
    out[3] = -(out[0] * m[3] + out[1] * m[7] + out[2] * m[11]);
    out[7] = -(out[4] * m[3] + out[5] * m[7] + out[6] * m[11]);
    out[11] = -(out[8] * m[3] + out[9] * m[7] + out[10] * m[11]);
    return 1;
}

static void fhKrystalAffineMul(const f32* l, const f32* r, f32* out) {
    f32 t[12];
    int row;
    for (row = 0; row < 3; row++) {
        const f32* lr = l + row * 4;
        t[row * 4 + 0] = lr[0] * r[0] + lr[1] * r[4] + lr[2] * r[8];
        t[row * 4 + 1] = lr[0] * r[1] + lr[1] * r[5] + lr[2] * r[9];
        t[row * 4 + 2] = lr[0] * r[2] + lr[1] * r[6] + lr[2] * r[10];
        t[row * 4 + 3] = lr[0] * r[3] + lr[1] * r[7] + lr[2] * r[11] + lr[3];
    }
    memcpy(out, t, sizeof(t));
}

static int fhKrystalJointInSubtree(ModelFileHeader* hf, int j, int top) {
    int guard;
    for (guard = 0; j >= 0 && guard < (int)hf->jointCount; guard++) {
        if (j == top) {
            return 1;
        }
        j = ((const ModelBone*)(hf->jointData + j * sizeof(ModelBone)))->parent;
    }
    return 0;
}

void fhKrystalStraightenStowedStaff(void* modelPtr, int stowed) {
    ObjModel* model = (ObjModel*)modelPtr;
    ModelFileHeader* hf;
    const f32* j0;
    f32 j0inv[12];
    f32 local[12];
    f32 tx[2];
    f32 ty[2];
    int tops[2];
    int count = 0;
    int n;
    int top;
    int k;
    int i;
    if (model == NULL || !stowed) {
        return;
    }
    hf = model->file;
    if (hf == NULL || hf->jointData == NULL) {
        return;
    }
    n = hf->jointCount;
    if (n <= 1 || n > FH_KRYSTAL_STAFF_MAX_JOINTS) {
        return;
    }
    j0 = (const f32*)ObjModel_GetJointMatrix((u8*)model, 0);
    if (!fhKrystalAffineInverse(j0, j0inv)) {
        return;
    }
    for (top = 1; top < n && count < 2; top++) {
        if (((const ModelBone*)(hf->jointData + top * sizeof(ModelBone)))->parent != 0) {
            continue;
        }
        fhKrystalAffineMul(j0inv, (const f32*)ObjModel_GetJointMatrix((u8*)model, top), local);
        tops[count] = top;
        tx[count] = local[3];
        ty[count] = local[7];
        count++;
    }
    if (count != 2) {
        return;
    }
    for (k = 0; k < 2; k++) {
        f32 wantX;
        f32 wantY;
        f32 dx;
        f32 dy;
        f32 w0;
        f32 w1;
        f32 w2;
        wantX = 0.5f * (tx[0] + tx[1]);
        wantY = 0.5f * (ty[0] + ty[1]);
        dx = wantX - tx[k];
        dy = wantY - ty[k];
        w0 = j0[0] * dx + j0[1] * dy;
        w1 = j0[4] * dx + j0[5] * dy;
        w2 = j0[8] * dx + j0[9] * dy;
        for (i = tops[k]; i < n; i++) {
            if (fhKrystalJointInSubtree(hf, i, tops[k])) {
                f32* m = (f32*)ObjModel_GetJointMatrix((u8*)model, i);
                m[3] += w0;
                m[7] += w1;
                m[11] += w2;
            }
        }
    }
}

#define FH_KRYSTAL_FLAP_JOINT 34
#define FH_KRYSTAL_FLAP_COUNT 2
static u8 sFhKrystalFlapForeign[FH_KRYSTAL_FLAP_COUNT];
static f32 sFhKrystalFlapPin[FH_KRYSTAL_FLAP_COUNT];

void fhKrystalNoteAnimRow(const ModelFileHeader* file, const u8* row, int channelCount) {
    int i;
    if (file == NULL || row == NULL) {
        return;
    }
    for (i = 0; i < FH_KRYSTAL_FLAP_COUNT; i++) {
        int j = FH_KRYSTAL_FLAP_JOINT + i;
        if (j < (int)file->jointCount && (row[j] != j || row[j] >= channelCount)) {
            sFhKrystalFlapForeign[i] = 1;
        }
    }
}

#ifdef __ANDROID__
#include <android/log.h>
/* Krystal joint-fix diagnostics: off in normal builds (was logging up to 40 lines/s). */
#define FH_KFIX_LOG(...) ((void)0)
#else
#include <stdio.h>
#define FH_KFIX_LOG(...) fprintf(stderr, __VA_ARGS__)
#endif
#define FH_KRYSTAL_MAX_JOINTS 64
static Mtx sFhKrystalLastLocal[FH_KRYSTAL_MAX_JOINTS];
static u8 sFhKrystalLastLocalValid[FH_KRYSTAL_MAX_JOINTS];

static f32 fhKrystalMtxMaxColScale2(const f32* m) {
    f32 best = 0.0f;
    int c;
    for (c = 0; c < 3; c++) {
        f32 s = m[c] * m[c] + m[4 + c] * m[4 + c] + m[8 + c] * m[8 + c];
        if (s > best) {
            best = s;
        }
    }
    return best;
}

static int fhJointMtxBadSlack(const f32* m, const f32* root, const f32* parent, const ModelBone* bone, f32 slack) {
    int q;
    for (q = 0; q < 12; q++) {
        if (!(m[q] == m[q]) || m[q] > 1.0e6f || m[q] < -1.0e6f) {
            return 1;
        }
    }
    if (root != NULL) {
        f32 s2 = fhKrystalMtxMaxColScale2(root);
        if (fhKrystalMtxMaxColScale2(m) > 9.0f * s2) {
            return 2;
        }
        if (parent != NULL && bone != NULL) {
            f32 h2 = bone->head[0] * bone->head[0] + bone->head[1] * bone->head[1] + bone->head[2] * bone->head[2];
            f32 dx = m[3] - parent[3];
            f32 dy = m[7] - parent[7];
            f32 dz = m[11] - parent[11];
            f32 lim = slack * (2.0f * sqrtf(h2) + 2.0f);
            if (dx * dx + dy * dy + dz * dz > lim * lim * s2) {
                return 3;
            }
        }
    }
    return 0;
}

static int fhKrystalJointMtxBad(const f32* m, const f32* root, const f32* parent, const ModelBone* bone) {
    return fhJointMtxBadSlack(m, root, parent, bone, 1.0f);
}

static void fhKrystalSanitizeJoints(ObjModel* model) {
    ModelFileHeader* file = model->file;
    int n = (int)file->jointCount;
    const f32* root;
    int j;
    if (n > FH_KRYSTAL_MAX_JOINTS) {
        n = FH_KRYSTAL_MAX_JOINTS;
    }
    root = (const f32*)ObjModel_GetJointMatrix((u8*)model, 0);
    if (fhKrystalJointMtxBad(root, NULL, NULL, NULL)) {
        return;
    }
    for (j = 1; j < n; j++) {
        const ModelBone* bone = (const ModelBone*)(file->jointData + j * sizeof(ModelBone));
        int p = bone->parent;
        f32* m;
        f32* pm;
        Mtx inv;
        int why;
        if (p < 0 || p >= j) {
            continue;
        }
        m = (f32*)ObjModel_GetJointMatrix((u8*)model, j);
        pm = (f32*)ObjModel_GetJointMatrix((u8*)model, p);
        why = fhKrystalJointMtxBad(m, root, pm, bone);
        if (why != 0) {
            FH_KFIX_LOG("FIX j=%d why=%d m=(%.2f,%.2f,%.2f,%.2f | %.2f,%.2f,%.2f,%.2f | %.2f,%.2f,%.2f,%.2f)", j, why,
                        m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9], m[10], m[11]);
        }
        if (why == 0) {
            if (PSMTXInverse((MtxPtr)pm, inv) != 0) {
                PSMTXConcat(inv, (MtxPtr)m, sFhKrystalLastLocal[j]);
                sFhKrystalLastLocalValid[j] = 1;
            }
            continue;
        }
        if (!sFhKrystalLastLocalValid[j]) {
            PSMTXTrans(sFhKrystalLastLocal[j], bone->head[0], bone->head[1], bone->head[2]);
            sFhKrystalLastLocalValid[j] = 1;
        }
        PSMTXConcat((MtxPtr)pm, sFhKrystalLastLocal[j], (MtxPtr)m);
    }
}

/* Fox: same repair as Krystal's, with its own state and a looser distance test so normal
 * animation is never touched; it only replaces clearly broken joints (NaN, scale blow-up, or a
 * joint thrown far from its parent), which show up as stretched "lines" off the model. */
#ifdef __ANDROID__
#define FH_FOXFIX_LOG(...) __android_log_print(ANDROID_LOG_INFO, "fhfoxfix", __VA_ARGS__)
#else
#define FH_FOXFIX_LOG(...) ((void)0)
#endif
static Mtx sFhFoxLastLocal[FH_KRYSTAL_MAX_JOINTS];
static u8 sFhFoxLastLocalValid[FH_KRYSTAL_MAX_JOINTS];
static ModelFileHeader* sFhFoxLastFile;
void fhFoxSanitizeJoints(ObjModel* model) {
    static u32 sLogBudgetFrame;
    static u32 sFrame;
    ModelFileHeader* file;
    const f32* root;
    int n, j;
    if (model == NULL || model == sFhKrystalModel || model->file == NULL || model->file->jointData == NULL) {
        return;
    }
    file = model->file;
    if (file != sFhFoxLastFile) {
        memset(sFhFoxLastLocalValid, 0, sizeof(sFhFoxLastLocalValid));
        sFhFoxLastFile = file;
    }
    sFrame++;
    n = (int)file->jointCount;
    if (n > FH_KRYSTAL_MAX_JOINTS) {
        n = FH_KRYSTAL_MAX_JOINTS;
    }
    root = (const f32*)ObjModel_GetJointMatrix((u8*)model, 0);
    if (fhJointMtxBadSlack(root, NULL, NULL, NULL, 1.0f)) {
        return;
    }
    for (j = 1; j < n; j++) {
        const ModelBone* bone = (const ModelBone*)(file->jointData + j * sizeof(ModelBone));
        int p = bone->parent;
        f32* m;
        f32* pm;
        Mtx inv;
        int why;
        if (p < 0 || p >= j) {
            continue;
        }
        m = (f32*)ObjModel_GetJointMatrix((u8*)model, j);
        pm = (f32*)ObjModel_GetJointMatrix((u8*)model, p);
        why = fhJointMtxBadSlack(m, root, pm, bone, 4.0f);
        if (why == 0) {
            if (PSMTXInverse((MtxPtr)pm, inv) != 0) {
                PSMTXConcat(inv, (MtxPtr)m, sFhFoxLastLocal[j]);
                sFhFoxLastLocalValid[j] = 1;
            }
            continue;
        }
        if (sFrame - sLogBudgetFrame >= 60) {
            sLogBudgetFrame = sFrame;
            FH_FOXFIX_LOG("FIX j=%d why=%d t=(%.1f,%.1f,%.1f) parent=(%.1f,%.1f,%.1f)", j, why, m[3], m[7], m[11],
                          pm[3], pm[7], pm[11]);
        }
        if (!sFhFoxLastLocalValid[j]) {
            PSMTXTrans(sFhFoxLastLocal[j], bone->head[0], bone->head[1], bone->head[2]);
            sFhFoxLastLocalValid[j] = 1;
        }
        PSMTXConcat((MtxPtr)pm, sFhFoxLastLocal[j], (MtxPtr)m);
    }
}

void fhKrystalPinFlapJoints(ObjModel* model) {
    const f32* m0;
    f32 step;
    int i;
    if (model == NULL || model != sFhKrystalModel || model->file == NULL || model->file->jointData == NULL ||
        (int)model->file->jointCount < FH_KRYSTAL_FLAP_JOINT + FH_KRYSTAL_FLAP_COUNT) {
        sFhKrystalFlapForeign[0] = 0;
        sFhKrystalFlapForeign[1] = 0;
        return;
    }
    step = 0.15f * (timeDelta > 0.0f ? timeDelta : 1.0f);
    m0 = (const f32*)ObjModel_GetJointMatrix((u8*)model, 0);
    for (i = 0; i < FH_KRYSTAL_FLAP_COUNT; i++) {
        int j = FH_KRYSTAL_FLAP_JOINT + i;
        const ModelBone* bone = (const ModelBone*)(model->file->jointData + j * sizeof(ModelBone));
        f32* m;
        f32 rest[12];
        f32 w;
        int bad = 0;
        int q;
        if (sFhKrystalFlapForeign[i]) {
            sFhKrystalFlapPin[i] = 1.0f;
        } else if (sFhKrystalFlapPin[i] > 0.0f) {
            sFhKrystalFlapPin[i] -= step;
            if (sFhKrystalFlapPin[i] < 0.0f) {
                sFhKrystalFlapPin[i] = 0.0f;
            }
        }
        sFhKrystalFlapForeign[i] = 0;
        m = (f32*)ObjModel_GetJointMatrix((u8*)model, j);
        for (q = 0; q < 12; q++) {
            if (!(m[q] == m[q]) || m[q] > 1.0e6f || m[q] < -1.0e6f) {
                bad = 1;
            }
        }
        w = bad ? 1.0f : sFhKrystalFlapPin[i];
        if (w <= 0.0f) {
            continue;
        }
        for (q = 0; q < 3; q++) {
            const f32* r = m0 + q * 4;
            rest[q * 4 + 0] = r[0];
            rest[q * 4 + 1] = r[1];
            rest[q * 4 + 2] = r[2];
            rest[q * 4 + 3] = r[3] + r[0] * bone->head[0] + r[1] * bone->head[1] + r[2] * bone->head[2];
        }
        for (q = 0; q < 12; q++) {
            m[q] = w >= 1.0f ? rest[q] : m[q] + (rest[q] - m[q]) * w;
        }
    }
    fhKrystalSanitizeJoints(model);
}

static void fhKrystalMatchHitVolumes(ObjModel* fox, ObjModel* krystal) {
    ModelFileHeader* src = fox->file;
    ModelFileHeader* dst = krystal->file;
    if (src == NULL || dst == NULL || src == dst || src->hitVolumes == NULL || dst->hitVolumes == NULL) {
        return;
    }
    if (src->hitVolumeCount != dst->hitVolumeCount || src->jointCount != dst->jointCount) {
        return;
    }
    memcpy(dst->hitVolumes, src->hitVolumes, (size_t)src->hitVolumeCount * 0x18);
}

static void fhKrystalRestore(GameObject* obj, int resync) {
    if (sFhKrystalBank >= 0 && sFhKrystalSavedModel != NULL && obj->anim.modelBanks != NULL &&
        obj->anim.modelBanks[sFhKrystalBank] == sFhKrystalModel) {
        fhKrystalTransferRenderState(sFhKrystalModel, sFhKrystalSavedModel);
        if (resync) {
            fhKrystalCopyAnimState(sFhKrystalModel, sFhKrystalSavedModel);
        }
        obj->anim.modelBanks[sFhKrystalBank] = sFhKrystalSavedModel;
    }
    sFhKrystalBank = -1;
    sFhKrystalSavedModel = NULL;
}

int gFhSeqHasVoice = 0;

void fhKrystalSwapUpdate(void* objPtr) {
    GameObject* obj = (GameObject*)objPtr;
    int want;
    int bank;
    ObjModel* krystal;
    if (obj == NULL || obj->anim.modelBanks == NULL) {
        return;
    }
    if (sFhKrystalOwner != NULL && sFhKrystalOwner != obj) {
        sFhKrystalBank = -1;
        sFhKrystalSavedModel = NULL;
        fhKrystalFreeModel();
    }
    want = fhConfigKrystalSwap() != 0;
    if (getCurSeqNo() == 0) {
        gFhSeqHasVoice = 0;
    } else if (want && gFhSeqHasVoice && fhConfigAmValue(FH_OPT_KRYSTAL_CUTSCENE_FOX) == 0) {
        want = 0;
    }
    bank = obj->anim.bankIndex;
    if (sFhKrystalBank >= 0 && (!want || sFhKrystalBank != bank)) {
        fhKrystalRestore(obj, 1);
    }
    if (!want || bank < 0) {
        return;
    }
    if (sFhKrystalBank < 0) {
        if (obj->anim.modelBanks[bank] == NULL || obj->anim.modelBanks[bank]->file == NULL ||
            obj->anim.modelBanks[bank]->file->modelId != 1) {
            return;
        }
        krystal = fhKrystalEnsureModel(obj);
        if (krystal == NULL) {
            return;
        }
        sFhKrystalSavedModel = obj->anim.modelBanks[bank];
        sFhKrystalBank = bank;
        fhKrystalComputeHolster(obj, sFhKrystalSavedModel, krystal);
        fhKrystalMatchHitVolumes(sFhKrystalSavedModel, krystal);
        fhKrystalTransferRenderState(sFhKrystalSavedModel, krystal);
        fhKrystalCopyAnimState(sFhKrystalSavedModel, krystal);
        obj->anim.modelBanks[bank] = krystal;
    }
}

static void fhKrystalOnObjectFree(GameObject* obj) {
    if (obj == NULL) {
        return;
    }
    if (gFhPlayerObj == (void*)obj) {
        gFhPlayerObj = NULL;
    }
    if (obj != sFhKrystalOwner) {
        return;
    }
    fhKrystalRestore(obj, 0);
    fhKrystalFreeModel();
}

static int fhKrystalActorModelId(ObjModelInstance* def, int id) {
    if (id == 1 && def != NULL && def->dllId == 198 && fhConfigKrystalSwap() != 0) {
        return FH_KRYSTAL_SWAP_MODEL_ID;
    }
    return id;
}

ObjModel* Obj_GetActiveModel(GameObject* obj) {
    return obj->anim.modelBanks[obj->anim.bankIndex];
}

GameObject* loadObjectAtObject(GameObject* src, ObjPlacement* setup) {
    GameObject* obj;
    int type;
    void* objF30;
    objF30 = src->anim.parent;
    type = src->anim.mapEventSlot;
    if (getLoadedFileFlags(0) & 0x100000) {
        OSReport(sObjSetupObjectLoadingLockedWarning, -1);
        obj = NULL;
    } else {
        obj = loadCharacter((s16*)setup, 5, type, -1, objF30, 0);
        if (obj != NULL) {
            Obj_RegisterObject(obj, 5);
            OSReport(sObjDebugStrings, obj->anim.modelInstance->name);
        }
    }
    return obj;
}
void objSetHintTextIdx(GameObject* obj, u16 idx) {
    if (idx > 4) {
        idx = 0;
    }
    (obj)->hintTextIdx = idx;
}

void Obj_ResetActiveHitVolumeBounds(GameObject* obj) {
    ObjHitVolumeRuntimeBounds* dst;
    ObjDefHitVolume* src;
    int idx;

    if (obj == NULL) {
        return;
    }
    dst = obj->anim.hitVolumeBounds;
    if (dst == NULL) {
        return;
    }
    src = obj->anim.modelInstance->hitVolumes;
    idx = obj->hitVolumeIndex;
    src += idx;
    dst += idx;
    dst->bounds[0] = src->bounds[0];
    dst->bounds[1] = src->bounds[1];
    dst->bounds[2] = src->bounds[2];
    dst->bounds[3] = src->bounds[3];
    dst->flags = src->flags;
}

void Obj_SetActiveHitVolumeBounds(GameObject* obj, int xBound, int zBound, int yBound, u8 radiusOrHeight, u8 flags) {
    ObjHitVolumeRuntimeBounds* bounds;
    if (obj == NULL) {
        return;
    }
    bounds = obj->anim.hitVolumeBounds;
    if (bounds == NULL) {
        return;
    }
    bounds += obj->hitVolumeIndex;
    if (xBound != 0) {
        bounds->bounds[0] = xBound >> 2;
    }
    if (yBound != 0) {
        bounds->bounds[1] = yBound >> 2;
    }
    if (zBound != 0) {
        bounds->bounds[2] = zBound >> 2;
    }
    if (radiusOrHeight != 0) {
        bounds->bounds[3] = radiusOrHeight;
    }
    if (flags != 0) {
        bounds->flags = flags;
    }
}

void Obj_UnregisterEffectBox(GameObject* obj) {
    int i;

    for (i = 0; i < gEffectBoxObjectCount && gEffectBoxObjects[i] != obj; i++) {
    }
    if (i == gEffectBoxObjectCount) {
        return;
    }
    for (; i < gEffectBoxObjectCount - 1; i++) {
        gEffectBoxObjects[i] = gEffectBoxObjects[i + 1];
    }
    gEffectBoxObjectCount--;
}
void Obj_RegisterEffectBox(GameObject* obj) {
    gEffectBoxObjects[gEffectBoxObjectCount++] = obj;
}

void Obj_SetActiveModelIndex(GameObject* obj, int idx) {
    ObjAnimComponent* objAnim;

    objAnim = &obj->anim;
    if (idx == objAnim->bankIndex) {
        return;
    }
    if (idx < 0) {
        idx = 0;
    } else {
        int max = objAnim->modelInstance->modelCount;
        if (idx >= max) {
            idx = max - 1;
        }
    }
    objAnim->bankIndex = idx;
}

void objSetSlot(GameObject* obj, s8 slot) {
    if (slot == 0x5a) {
        if ((obj->anim.modelInstance->flags & OBJDEF_FLAG_HITBOX_GROUP) == 0) {
            return;
        }
    }
    obj->anim.activeHitboxMode = slot;
}

int objApplyVelocity(GameObject* obj) {
    obj->anim.localPosX += timeDelta * (0.5f * (obj->externalVelX + obj->anim.velocityX));
    obj->anim.localPosY += timeDelta * (0.5f * (obj->externalVelY + obj->anim.velocityY));
    obj->anim.localPosZ += timeDelta * (0.5f * (obj->externalVelZ + obj->anim.velocityZ));
    return 1;
}

int objMove(GameObject* obj, f32 dx, f32 dy, f32 dz) {
    int n;
    obj->anim.localPosX += dx;
    obj->anim.localPosY += dy;
    obj->anim.localPosZ += dz;
    objGetAllOfType(0, &n);
    return 0;
}

GameObject* getTrickyObject(void) {
    int count;
    GameObject** objs = objGetAllOfType(1, &count);
    if (count != 0) {
        return objs[0];
    }
    return NULL;
}

GameObject* Obj_GetPlayerObject(void) {
    int count;
    GameObject** objs = objGetAllOfType(0, &count);
    if (count != 0) {
        return objs[0];
    }
    return NULL;
}

void mapSetupPlayer(void) {
    u8* base;
    int playerNo;
    int mapType;
    GameObject* obj;
    SaveGameCharacterPosition* pos;
    f32 x, y, z;
    int uiDll;
    CameraObject* view;
    Camera* vp;
    CharSpawn spawn;

    base = (u8*)&gObjCameraSetupBlock;
    mapType = getCurMapType();
    if (mapType == MAPTYPE_UNLOAD_UNUSED || mapType == MAPTYPE_SUBMAP_UNUSED) {
        OSReport(sObjDebugStrings + 0x14);
        Obj_ResetObjectSystem();
    } else {
        playerNo = (*gMapEventInterface)->getCurChar();
        pos = (SaveGameCharacterPosition*)(*gMapEventInterface)->getCurCharPos();
        x = pos->x;
        y = pos->y;
        z = pos->z;
        obj = 0;
        if (playerNo > -1 && mapType != MAPTYPE_NO_HUD) {
            OSReport(sObjDebugStrings + 0x2c, mapType, playerNo);
            memset(&spawn, 0, 0x18);
            spawn.mapId = -1;
            spawn.unk3 = 0;
            spawn.unk4 = 1;
            spawn.unk5 = 4;
            spawn.unk6 = 0xff;
            spawn.unk7 = 0xff;
            spawn.id = gObjPlayerSpawnIdTable[playerNo];
            spawn.unk2 = 0x18;
            spawn.x = x;
            spawn.y = y;
            spawn.z = z;
            if (getLoadedFileFlags(0) & 0x100000) {
                OSReport(sObjSetupObjectLoadingLockedWarning, -1);
                obj = 0;
            } else {
                obj = loadCharacter((s16*)&spawn, 1, -1, -1, 0, 0);
                if (obj != 0) {
                    Obj_RegisterObject((GameObject*)obj, 1);
                    OSReport(sObjDebugStrings, obj->anim.modelInstance->name);
                }
            }
        }
        *(f32*)(base + 8) = 60.0f * mathSinf((3.1415927f * (f32)(pos->angle << 8)) / 32768.0f) + x;
        *(f32*)(base + 0xc) = 40.0f + y;
        *(f32*)(base + 0x10) = 60.0f * mathCosf((3.1415927f * (f32)(pos->angle << 8)) / 32768.0f) + z;
        uiDll = getCurUiDll();
        if ((u32)(uiDll - 2) <= 4 || uiDll == 7) {
            (*gCameraInterface)->init(obj, *(f32*)(base + 8), *(f32*)(base + 0xc), *(f32*)(base + 0x10));
            (*gCameraInterface)->setMode(CAMERA_MODE_TITLE_RESOURCE_ID, 0, 3, 0, NULL, 0, 0);
            (*gCameraInterface)->setFocus(obj, 0);
            (*gCameraInterface)->update(1);
        } else {
            (*gCameraInterface)->init(obj, *(f32*)(base + 8), *(f32*)(base + 0xc), *(f32*)(base + 0x10));
            (*gCameraInterface)->setMode(OBJECT_CAMMODE_DEFAULT, 0, 0, 0x20, (u8*)&gObjCameraSetupBlock, 0, 0xff);
            (*gCameraInterface)->update(1);
        }
        vp = Camera_GetCurrent();
        view = (*gCameraInterface)->getCamera();
        vp->x = view->anim.worldPosX;
        vp->y = view->anim.worldPosY;
        vp->z = view->anim.worldPosZ;
        gTitleMenuControlInterface->vtable->func07(obj);
        lbl_803DCB70 = 0;
        mapUpdateCameraPosByTransformSpace();
    }
}

ObjPlacement* Obj_AllocObjectSetup(int size, int type) {
    ObjPlacement* p = mmAlloc(size, 0xe, 0);
    memset(p, 0, size);
    p->ident = -1;
    p->color[2] = 0x64;
    p->color[3] = 0x96;
    p->color[0] = 8;
    p->color[1] = 4;
    p->objectId = type;
    p->size = size;
    return p;
}
static void fhHitAccForget(GameObject* obj);
void fhContactForget(GameObject* obj);
void fhContactRestore(GameObject* obj);
void fhContactAdvance(void);
static void objFreeObjdef(u8* obj, int flag) {
    GameObject* defs[40];
    void (*cb)(u8*);
    BoneParticleEffectSpawnFn cb2;
    int i;
    int j;
    int n;
    int count;
    GameObject* otherObj;
    ObjSeqState* sequenceState;
    void* curTex;
    void* tex;
    ObjectShadowMesh* shadowMesh;
    int modelCount;
    int group;

    fhHitAccForget((GameObject*)obj);
    fhContactForget((GameObject*)obj);
    if (*(u8*)&((GameObject*)obj)->contactRefCount != 0) {
        ObjContact_RemoveObjectCallbacks((GameObject*)obj);
    }
    switch (((GameObject*)obj)->anim.romDefNo) {
    case 0:
    case 0x1f:
        playerFree((GameObject*)obj, flag);
        break;
    default:
        if (((GameObject*)obj)->anim.dll != NULL) {
            ObjectInterface* interface = *((GameObject*)obj)->anim.dll;
            if (interface->free != NULL) {
                interface->free((GameObject*)obj, flag);
            }
            Resource_Release(((GameObject*)obj)->anim.dll);
            ((GameObject*)obj)->anim.dll = NULL;
        }
        break;
    }
    gTitleMenuControlInterface->vtable->func15(obj);
    (*gExpgfxInterface)->freeOwner3((u32)(uintptr_t)obj);
    if (((ObjAnimComponent*)obj)->modelInstance->flags & OBJDEF_FLAG_HITBOX_GROUP) {
        objFreeObjectType(obj, OBJECT_OBJGROUP_HITBOX);
        if (flag == 0) {
            count = 0;
            for (i = 0; i < gObjCount; i++) {
                otherObj = gObjList[i];
                if (otherObj->anim.parent == (void*)obj) {
                    otherObj->anim.parent = NULL;
                    if (*(void**)&otherObj->anim.placementData != NULL) {
                        defs[count++] = otherObj;
                    }
                }
            }
            for (n = 0; n < count; n++) {
                Obj_FreeObject(defs[n]);
            }
            mapUnloadRomListPage(((GameObject*)obj)->anim.hostedMapSlot);
        }
    }
    if (flag == 0 && ((GameObject*)obj)->anim.classId == 0x10) {
        for (i = 0; i < gObjCount; i++) {
            otherObj = gObjList[i];
            if (otherObj->pendingParentObj == (void*)obj) {
                otherObj->pendingParentObj = NULL;
            }
        }
    }
    for (j = 0; j < gObjCount; j++) {
        if (gObjList[j]->anim.classId == 0x10) {
            sequenceState = gObjList[j]->extra;
            if (sequenceState->targetObj == obj) {
                sequenceState->targetObj = NULL;
                sequenceState->unk8F = 1;
            }
        }
    }
    if (((ObjAnimComponent*)obj)->modelInstance->group8RegistrationCount > 0) {
        objFreeObjectType(obj, OBJECT_OBJGROUP_GROUP8);
    }
    if (((ObjAnimComponent*)obj)->modelState != NULL) {
        if (((ObjAnimComponent*)obj)->modelInstance->shadowType == OBJ_SHADOW_TYPE_BIG_BOX) {
            shadowVolumesSetDirty(1);
        }
        if (((ObjAnimComponent*)obj)->modelState->shadowTexture != NULL) {
            curTex = getNewShadowSmallDiskTexture();
            tex = ((ObjAnimComponent*)obj)->modelState->shadowTexture;
            if (tex != curTex) {
                if (((ObjAnimComponent*)obj)->modelInstance->renderFlags & OBJDEF_RENDERFLAG_PROJECTED_SHADOW) {
                    mm_free(tex);
                } else {
                    textureFree((Texture*)(tex));
                }
            }
        }
        if (((ObjAnimComponent*)obj)->modelState->shadowWorkBuffer != NULL) {
            mm_free(((ObjAnimComponent*)obj)->modelState->shadowWorkBuffer);
        }
        shadowMesh = ((ObjAnimComponent*)obj)->modelState->shadowRenderResource;
        if (shadowMesh != NULL && shadowMesh != OBJECT_SHADOW_MESH_UNCACHED) {
            mm_free(shadowMesh);
        }
    }
    if (*(void**)&((GameObject*)obj)->msgQueue != NULL) {
        mm_free(((GameObject*)obj)->msgQueue);
        ((GameObject*)obj)->msgQueue = NULL;
    }
    fhKrystalOnObjectFree((GameObject*)obj);
    modelCount = ((ObjAnimComponent*)obj)->modelInstance->modelCount;
    for (j = 0; j < modelCount; j++) {
        if (((ObjAnimComponent*)obj)->modelBanks[j] != NULL) {
            ObjModel_Release((u8*)((ObjAnimComponent*)obj)->modelBanks[j]);
        }
    }
    if (((GameObject*)obj)->colorFadeFlags & OBJ_COLOR_FADE_FLAG_FROZEN) {
        ((GameObject*)obj)->colorFadeFrames = 0;
        ((GameObject*)obj)->colorFadeFlags = ((GameObject*)obj)->colorFadeFlags & ~OBJ_COLOR_FADE_FLAG_FROZEN;
        ((GameObject*)obj)->fadeCounter = 0;
        ObjModel_ClearRenderAttachment((ObjModel*)((ObjAnimComponent*)obj)->modelBanks[((ObjAnimComponent*)obj)->bankIndex]);
        cb2 = (*gBoneParticleEffectInterface)->spawnEffect;
        cb2(obj, 0x7fb, NULL, 0x50, NULL);
        cb2 = (*gBoneParticleEffectInterface)->spawnEffect;
        cb2(obj, 0x7fc, NULL, 0x32, NULL);
    }
    if (((GameObject*)obj)->colorFadeFlags & OBJ_COLOR_FADE_FLAG_ACTIVE) {
        Obj_ClearModelColorFadeRecursive((GameObject*)obj);
    }
    group = objGetObjectType(obj);
    if (group != 0) {
        objFreeObjectType(obj, group - 1);
    }
    {
        s16 type;
        u8* refCounts;
        ObjDef* def;

        type = ((GameObject*)obj)->anim.defId;
        refCounts = gObjFileRefCount;
        if (refCounts[((GameObject*)obj)->anim.defId] == 0) {
            debugPrintf(sObjFreeObjdefError);
        } else {
            refCounts[type]--;
            if (gObjFileRefCount[type] == 0) {
                def = (ObjDef*)gObjFileBufferTable[type];
                if (def->modLines != NULL) {
                    mm_free(def->modLines);
                }
                if (def->intersectionLines != NULL) {
                    mm_free(def->intersectionLines);
                }
                mm_free(def);
            }
        }
    }
    if (((GameObject*)obj)->seqIndex > -1) {
        if (flag == 0) {
            (*gObjectTriggerInterface)->endSequence(((GameObject*)obj)->seqIndex);
        }
        ((GameObject*)obj)->seqIndex = 0xffff;
    }
    if ((*(s16*)&((GameObject*)obj)->anim.flags & OBJANIM_FLAG_OWNS_PLACEMENT_DATA) &&
        *(void**)&((GameObject*)obj)->anim.placementData != NULL) {
        mm_free(((GameObject*)obj)->anim.placementData);
    }
    mm_free(obj);
}

void Obj_RegisterObject(GameObject* obj, int b);

void* loadModLines(int idx, s16* outCount) {
    void* result;
    int* hdr;
    int size;
    int start;

    result = 0;
    if (idx > (getDataFileSize(MLDF_FILEID_MODLINES_TAB) - 4) >> 2) {
        return 0;
    }
    hdr = mmAlloc(0x10, 0x1a, 0);
    fileLoadToBufferOffset(MLDF_FILEID_MODLINES_TAB, hdr, idx << 2, 8);
    start = hdr[0];
    size = hdr[1] - hdr[0];
    if (size > 0) {
        result = mmAlloc(size, 5, 0);
        fileLoadToBufferOffset(MLDF_FILEID_MODLINES_BIN, result, start, size);
        {
            u8* rec = (u8*)result;
            int nrec = size / 20;
            int ri;
            for (ri = 0; ri < nrec; ri++, rec += 20) {
                int fi;
                for (fi = 0; fi < 12; fi += 2) {
                    *(u16*)(rec + fi) = fhSwap16(*(u16*)(rec + fi));
                }
                *(u16*)(rec + 16) = fhSwap16(*(u16*)(rec + 16));
            }
        }
    }
    mm_free(hdr);
    *outCount = (u32)size / 20;
    return result;
}

static inline void Obj_FreeDeferredObjects(void) {
    int i;
    for (i = 0; i < gObjDeferredFreeCount; i++) {
        void* p = gObjDeferredFreeList[i];
        if (p != NULL) {
            objFreeObjdef(p, 0);
            gObjDeferredFreeList[i] = NULL;
        }
    }
}

u8* loadObjectFile(int id) {
    extern void* loadModLines(int idx, s16* outCount);
    int size;
    int base;
    ObjDef* buf;
    int n;
    s16 modLine;

    if (id >= gObjFileCount) {
        return 0;
    }
    if (gObjFileRefCount[id] != 0) {
        gObjFileRefCount[id]++;
        return gObjFileBufferTable[id];
    }
    {
        int* offsets = (int*)gObjFileOffsetTable;
        base = offsets[id];
        size = (&offsets[id])[1] - base;
    }
    buf = (ObjDef*)mmAlloc(sizeof(ObjDef) + size, 0xe, 0);
    if (buf != 0) {
        u8* blob = (u8*)(buf + 1);
        u32 rawOff;
        int mi;
        fileLoadToBufferOffset(MLDF_FILEID_OBJECTS_BIN, blob, base, size);
        memset(buf, 0, sizeof(ObjDef));
        buf->shadowScaleBase = *(f32*)&(u32){fhSwap32(*(u32*)(blob + 0x00))};
        buf->rootMotionScaleBase = *(f32*)&(u32){fhSwap32(*(u32*)(blob + 0x04))};
        buf->modelFileIds = (s32*)(blob + fhSwap32(*(u32*)(blob + 0x08)));
        buf->textureSlotDefs = (ObjTextureSlotDef*)(blob + fhSwap32(*(u32*)(blob + 0x0c)));
        buf->jointData = (s8*)(blob + fhSwap32(*(u32*)(blob + 0x10)));
        rawOff = fhSwap32(*(u32*)(blob + 0x18));
        buf->extraSetupData = rawOff ? blob + rawOff : NULL;
        rawOff = fhSwap32(*(u32*)(blob + 0x1c));
        buf->sequenceMap = rawOff ? (s16*)(blob + rawOff) : NULL;
        rawOff = fhSwap32(*(u32*)(blob + 0x20));
        buf->eventMoveTable = rawOff ? (s16*)(blob + rawOff) : NULL;
        rawOff = fhSwap32(*(u32*)(blob + 0x24));
        buf->hitReactMoveTable = rawOff ? (ObjHitReactMoveEntry*)(blob + rawOff) : NULL;
        rawOff = fhSwap32(*(u32*)(blob + 0x28));
        buf->weaponDaTable = rawOff ? (s16*)(blob + rawOff) : NULL;
        rawOff = fhSwap32(*(u32*)(blob + 0x2c));
        buf->attachPoints = rawOff ? (ObjAttachPoint*)(blob + rawOff) : NULL;
        rawOff = fhSwap32(*(u32*)(blob + 0x40));
        buf->hitVolumes = rawOff ? (ObjDefHitVolume*)(blob + rawOff) : NULL;
        buf->flags = fhSwap32(*(u32*)(blob + 0x44));
        buf->shadowType = fhReadBES16(blob + 0x48);
        buf->shadowTextureId = fhReadBES16(blob + 0x4a);
        buf->hitboxFlags = fhReadBES16(blob + 0x4e);
        buf->dllId = fhReadBES16(blob + 0x50);
        buf->category = fhReadBES16(blob + 0x52);
        memcpy(&buf->pad54, blob + 0x54, 0x14);
        buf->primaryCapsuleOffsetA = fhReadBES16(blob + 0x68);
        buf->primaryCapsuleOffsetB = fhReadBES16(blob + 0x6a);
        buf->secondaryCapsuleOffsetA = fhReadBES16(blob + 0x6c);
        buf->secondaryCapsuleOffsetB = fhReadBES16(blob + 0x6e);
        memcpy(&buf->sourceHitMask, blob + 0x70, 8);
        buf->mapLoadObjectId = fhReadBES16(blob + 0x78);
        buf->npcDialogueTextId = fhReadBES16(blob + 0x7a);
        for (mi = 0; mi < 4; mi++) {
            buf->helpTextIds[mi] = fhReadBES16(blob + 0x7c + mi * 2);
        }
        buf->avoidRadiusX = fhReadBE16(blob + 0x84);
        buf->avoidRadiusZ = fhReadBE16(blob + 0x86);
        buf->shadowModelScaleBase = *(f32*)&(u32){fhSwap32(*(u32*)(blob + 0x88))};
        memcpy(&buf->maxLights, blob + 0x8c, 5);
        for (mi = 0; mi < buf->modelCount; mi++) {
            buf->modelFileIds[mi] = (s32)fhSwap32((u32)buf->modelFileIds[mi]);
        }
        for (mi = 0; buf->attachPoints != NULL && mi < buf->attachPointCount; mi++) {
            ObjAttachPoint* ap = &buf->attachPoints[mi];
            int c;
            for (c = 0; c < 3; c++) {
                *(u32*)&ap->pos[c] = fhSwap32(*(u32*)&ap->pos[c]);
                ap->rot[c] = (s16)fhSwap16((u16)ap->rot[c]);
            }
        }
        for (mi = 0; buf->hitVolumes != NULL && mi < buf->hitVolumeCount; mi++) {
            ObjDefHitVolume* hitVolume = &buf->hitVolumes[mi];
            hitVolume->jointOffsetX = (s16)fhSwap16((u16)hitVolume->jointOffsetX);
            hitVolume->jointOffsetY = (s16)fhSwap16((u16)hitVolume->jointOffsetY);
            hitVolume->jointOffsetZ = (s16)fhSwap16((u16)hitVolume->jointOffsetZ);
            hitVolume->posX = (s16)fhSwap16((u16)hitVolume->posX);
            hitVolume->posY = (s16)fhSwap16((u16)hitVolume->posY);
            hitVolume->posZ = (s16)fhSwap16((u16)hitVolume->posZ);
        }
        if (buf->weaponDaTable != NULL) {
            s16* wt = buf->weaponDaTable;
            for (;;) {
                wt[0] = (s16)fhSwap16((u16)wt[0]);
                if (wt[0] == -1) {
                    break;
                }
                wt[1] = (s16)fhSwap16((u16)wt[1]);
                wt[2] = (s16)fhSwap16((u16)wt[2]);
                wt += 3;
            }
        }
        if (buf->eventMoveTable != NULL) {
            s16* et = buf->eventMoveTable;
            for (;;) {
                et[0] = (s16)fhSwap16((u16)et[0]);
                if (et[0] == -1) {
                    break;
                }
                et[1] = (s16)fhSwap16((u16)et[1]);
                et[2] = (s16)fhSwap16((u16)et[2]);
                et += 3;
            }
        }
        if (buf->hitReactMoveTable != NULL) {
            ObjHitReactMoveEntry* hitReact = buf->hitReactMoveTable;
            for (;;) {
                hitReact->moveId = fhReadBES16(&hitReact->moveId);
                if (hitReact->moveId == OBJHITREACT_MOVE_ID_END) {
                    break;
                }
                hitReact->firstEntryByteOffset = fhReadBES16(&hitReact->firstEntryByteOffset);
                hitReact->entryByteCount = fhReadBES16(&hitReact->entryByteCount);
                hitReact++;
            }
        }
        if (buf->sequenceMap != NULL) {
            s16* sm = buf->sequenceMap;
            for (mi = 0; mi < buf->sequenceCount; mi++) {
                sm[mi] = (s16)fhSwap16((u16)sm[mi]);
            }
        }
        buf->modLines = NULL;
        buf->intersectionLines = NULL;
        n = buf->modLineIndex;
        if (n > -1) {
            buf->modLines = (struct MapHitLine*)loadModLines(n, &modLine);
            buf->modLineCount = modLine;
            intersectModLineBuild(buf);
        }
        gObjFileBufferTable[id] = (u8*)buf;
        gObjFileRefCount[id] = 1;
    } else {
        return 0;
    }
    return (u8*)buf;
}

void objGetWeaponDa(u8* obj, int objType, ObjWeaponDaTable* weaponDaTable, int key, u8 load) {
    int i;
    s16* tbl;
    s16 da2;

    tbl = ((GameObject*)obj)->anim.modelInstance->weaponDaTable;
    weaponDaTable->byteCount = 0;
    if (tbl == NULL) {
        return;
    }
    i = 0;
    while (tbl[i] != -1) {
        if (tbl[i] == key) {
            da2 = tbl[i + 1];
            weaponDaTable->byteCount = tbl[i + 2];
            if (weaponDaTable->byteCount > 0x800) {
                weaponDaTable->byteCount = 0x800;
            }
            if (load) {
                getTabEntry(weaponDaTable->entries, MLDF_FILEID_WEAPONDA_BIN, da2, weaponDaTable->byteCount);
            } else {
                fileLoadToBufferOffset(MLDF_FILEID_WEAPONDA_BIN, weaponDaTable->entries, da2, weaponDaTable->byteCount);
            }
            fhSwapU16Array(weaponDaTable->entries, (u32)weaponDaTable->byteCount / sizeof(s16));
            return;
        }
        i += 3;
    }
}

void ObjAnim_LoadMoveEvents(u8* obj, int dummy, ObjAnimEventTable* eventTable, u32 moveId, u8 load) {
    int i;
    s16* tbl;
    s16 da2;

    tbl = ((GameObject*)obj)->anim.modelInstance->eventMoveTable;
    eventTable->byteCount = 0;
    if (tbl == NULL) {
        return;
    }
    i = 0;
    while (tbl[i] != -1) {
        if (tbl[i] == (int)moveId) {
            da2 = tbl[i + 1];
            eventTable->byteCount = tbl[i + 2];
            if (eventTable->byteCount > 0x50) {
                eventTable->byteCount = 0x50;
            }
            if (load == 0) {
                getTabEntry(eventTable->entries, MLDF_FILEID_OBJEVENT_BIN, da2, eventTable->byteCount);
            } else {
                fileLoadToBufferOffset(MLDF_FILEID_OBJEVENT_BIN, eventTable->entries, da2, eventTable->byteCount);
            }
            fhSwapU16Array(eventTable->entries, (u32)eventTable->byteCount / sizeof(s16));
            return;
        }
        i += 3;
    }
}

/*
 * Hit reports above 60 fps.
 * At 60 the hits recorded by ObjHits_Update are seen by that tick's hitDetect callback and by the next tick's
 * update, which then clears them: one report per tick of contact. Above 60 the same code would report a contact on
 * every drawn frame (2x/4x the damage, toggles and counts). Here the reports of the in-between frames are collected
 * per object and handed over on the tick frame, so update and hitDetect callbacks get each tick's hits once, on a
 * tick frame, and none is lost. Both callbacks of a tick frame get the same set (the hits recorded since the tick
 * frame before), update first: an object that frees itself on a hit does so after the other side has read it.
 * Reports that name an object whose memory is released before the hand-over are dropped (fhHitAccForget).
 * Nothing here runs at 60. gFhHitTickDelivery = 0 switches it off.
 */
#define FH_HIT_ACC_CAPACITY 64

typedef struct FhHitSet {
    int count;
    uintptr_t lastHitObject;
    s8 sphereIndices[OBJHITS_PRIORITY_HIT_COUNT];
    s8 priorities[OBJHITS_PRIORITY_HIT_COUNT];
    u8 hitVolumes[OBJHITS_PRIORITY_HIT_COUNT];
    uintptr_t hitObjects[OBJHITS_PRIORITY_HIT_COUNT];
    f32 hitPosX[OBJHITS_PRIORITY_HIT_COUNT];
    f32 hitPosY[OBJHITS_PRIORITY_HIT_COUNT];
    f32 hitPosZ[OBJHITS_PRIORITY_HIT_COUNT];
} FhHitSet;

typedef struct FhHitAcc {
    ObjHitsPriorityState* state;
    u32 tick;        /* gFhTickNo when a report was last collected */
    u32 deliverTick; /* gFhTickNo for which hdDeliver was filled */
    FhHitSet update;    /* collected for the next tick frame's update */
    FhHitSet hitDetect; /* collected for the next tick frame's hitDetect */
    FhHitSet hdDeliver; /* what this tick frame's hitDetect callbacks see */
} FhHitAcc;

typedef struct FhHitHide {
    ObjHitsPriorityState* state[2];
    FhHitSet saved[2];
    int mode[2];
    int delivered;     /* the callback was handed hits on this tick frame */
    int wasEnabled;    /* own hits were on before the callback */
    int wasSuppressed; /* own outgoing hits were suppressed before the callback */
} FhHitHide;

int gFhHitTickDelivery = 1;
static FhHitAcc sFhHitAcc[FH_HIT_ACC_CAPACITY];
static int sFhHitAccCount;

static FhHitAcc* fhHitAccFind(ObjHitsPriorityState* st, int create) {
    FhHitAcc* acc;
    int i;
    for (i = 0; i < sFhHitAccCount; i++) {
        if (sFhHitAcc[i].state == st) {
            return &sFhHitAcc[i];
        }
    }
    if (!create || sFhHitAccCount >= FH_HIT_ACC_CAPACITY) {
        return NULL;
    }
    acc = &sFhHitAcc[sFhHitAccCount++];
    acc->state = st;
    acc->tick = gFhTickNo;
    acc->deliverTick = 0;
    acc->update.count = 0;
    acc->update.lastHitObject = 0;
    acc->hitDetect.count = 0;
    acc->hitDetect.lastHitObject = 0;
    acc->hdDeliver.count = 0;
    acc->hdDeliver.lastHitObject = 0;
    return acc;
}

static void fhHitSetForget(FhHitSet* set, uintptr_t obj) {
    int i;
    int j;
    if (set->lastHitObject == obj) {
        set->lastHitObject = 0;
    }
    if (set->count > OBJHITS_PRIORITY_HIT_COUNT) {
        set->count = OBJHITS_PRIORITY_HIT_COUNT;
    }
    for (i = 0; i < set->count;) {
        if (set->hitObjects[i] != obj) {
            i++;
            continue;
        }
        for (j = i; j + 1 < set->count; j++) {
            set->sphereIndices[j] = set->sphereIndices[j + 1];
            set->priorities[j] = set->priorities[j + 1];
            set->hitVolumes[j] = set->hitVolumes[j + 1];
            set->hitObjects[j] = set->hitObjects[j + 1];
            set->hitPosX[j] = set->hitPosX[j + 1];
            set->hitPosY[j] = set->hitPosY[j + 1];
            set->hitPosZ[j] = set->hitPosZ[j + 1];
        }
        set->count--;
    }
}

/* The object's memory is about to be released: drop what was collected for it and every report that names it. */
static void fhHitAccForget(GameObject* obj) {
    int i;
    for (i = 0; i < sFhHitAccCount;) {
        FhHitAcc* acc = &sFhHitAcc[i];
        if (acc->state == (ObjHitsPriorityState*)obj->anim.hitReactState) {
            *acc = sFhHitAcc[--sFhHitAccCount];
            continue;
        }
        fhHitSetForget(&acc->update, (uintptr_t)obj);
        fhHitSetForget(&acc->hitDetect, (uintptr_t)obj);
        fhHitSetForget(&acc->hdDeliver, (uintptr_t)obj);
        i++;
    }
}

/* End of a tick frame: its passes have used what was collected, so entries with nothing new are dropped. */
static void fhHitAccCompact(void) {
    int i;
    for (i = 0; i < sFhHitAccCount;) {
        FhHitAcc* acc = &sFhHitAcc[i];
        if ((acc->update.count == 0 && acc->update.lastHitObject == 0 && acc->hitDetect.count == 0 &&
             acc->hitDetect.lastHitObject == 0) ||
            acc->tick + 1 < gFhTickNo) {
            *acc = sFhHitAcc[--sFhHitAccCount];
            continue;
        }
        i++;
    }
}

static void fhHitSetSnapshot(FhHitSet* set, const ObjHitsPriorityState* st) {
    int i;
    set->count = st->priorityHitCount;
    set->lastHitObject = st->lastHitObject;
    for (i = 0; i < OBJHITS_PRIORITY_HIT_COUNT; i++) {
        set->sphereIndices[i] = st->sphereIndices[i];
        set->priorities[i] = st->priorities[i];
        set->hitVolumes[i] = st->hitVolumes[i];
        set->hitObjects[i] = st->hitObjects[i];
        set->hitPosX[i] = st->hitPosX[i];
        set->hitPosY[i] = st->hitPosY[i];
        set->hitPosZ[i] = st->hitPosZ[i];
    }
}

static void fhHitSetStore(const FhHitSet* set, ObjHitsPriorityState* st) {
    int i;
    st->priorityHitCount = set->count;
    st->lastHitObject = set->lastHitObject;
    for (i = 0; i < OBJHITS_PRIORITY_HIT_COUNT; i++) {
        st->sphereIndices[i] = set->sphereIndices[i];
        st->priorities[i] = set->priorities[i];
        st->hitVolumes[i] = set->hitVolumes[i];
        st->hitObjects[i] = set->hitObjects[i];
        st->hitPosX[i] = set->hitPosX[i];
        st->hitPosY[i] = set->hitPosY[i];
        st->hitPosZ[i] = set->hitPosZ[i];
    }
}

/* Same rule as ObjHits_RecordObjectHit: one entry per hit object, the lower priority value wins, full means dropped. */
static void fhHitSetAdd(FhHitSet* set, const FhHitSet* src) {
    int n = src->count;
    int i;
    int j;
    if (n > OBJHITS_PRIORITY_HIT_COUNT) {
        n = OBJHITS_PRIORITY_HIT_COUNT;
    }
    if (set->count > OBJHITS_PRIORITY_HIT_COUNT) {
        set->count = OBJHITS_PRIORITY_HIT_COUNT;
    }
    if (set->count < 0) {
        set->count = 0;
    }
    for (i = 0; i < n; i++) {
        for (j = 0; j < set->count; j++) {
            if (set->hitObjects[j] == src->hitObjects[i]) {
                break;
            }
        }
        if (j < set->count) {
            if (!(set->priorities[j] > src->priorities[i])) {
                continue;
            }
        } else {
            if (set->count >= OBJHITS_PRIORITY_HIT_COUNT) {
                continue;
            }
            set->count++;
        }
        set->sphereIndices[j] = src->sphereIndices[i];
        set->priorities[j] = src->priorities[i];
        set->hitVolumes[j] = src->hitVolumes[i];
        set->hitObjects[j] = src->hitObjects[i];
        set->hitPosX[j] = src->hitPosX[i];
        set->hitPosY[j] = src->hitPosY[i];
        set->hitPosZ[j] = src->hitPosZ[i];
    }
    if (src->lastHitObject != 0) {
        set->lastHitObject = src->lastHitObject;
    }
}

/* Before an object's update: in-between frames keep the reports for the tick frame, which gets them all. */
static void fhHitUpdateBegin(ObjHitsPriorityState* st) {
    FhHitAcc* acc;
    FhHitSet live;
    FhHitSet merged;
    if (st == NULL) {
        return;
    }
    if (!FH_TICK()) {
        if (st->priorityHitCount == 0 && st->lastHitObject == 0) {
            return;
        }
        acc = fhHitAccFind(st, 1);
        if (acc == NULL) {
            return;
        }
        fhHitSetSnapshot(&live, st);
        fhHitSetAdd(&acc->update, &live);
        acc->tick = gFhTickNo;
        st->priorityHitCount = 0;
        st->lastHitObject = 0;
        return;
    }
    acc = fhHitAccFind(st, 0);
    if (acc == NULL || (acc->update.count == 0 && acc->update.lastHitObject == 0)) {
        return;
    }
    fhHitSetSnapshot(&live, st);
    merged = acc->update;
    fhHitSetAdd(&merged, &live);
    fhHitSetStore(&merged, st);
    acc->update.count = 0;
    acc->update.lastHitObject = 0;
}

static void fhHitDetectBeginState(ObjHitsPriorityState* st, FhHitHide* hide, int slot) {
    FhHitAcc* acc;
    int hasLive;
    hide->state[slot] = st;
    hide->mode[slot] = 0;
    if (st == NULL) {
        return;
    }
    hasLive = st->priorityHitCount != 0 || st->lastHitObject != 0;
    acc = fhHitAccFind(st, hasLive);
    if (acc == NULL) {
        return;
    }
    fhHitSetSnapshot(&hide->saved[slot], st);
    if (FH_TICK() && acc->deliverTick != gFhTickNo) {
        acc->hdDeliver = acc->hitDetect;
        acc->hitDetect.count = 0;
        acc->hitDetect.lastHitObject = 0;
        acc->deliverTick = gFhTickNo;
    }
    if (hasLive) {
        fhHitSetAdd(&acc->hitDetect, &hide->saved[slot]);
        acc->tick = gFhTickNo;
    }
    if (FH_TICK()) {
        fhHitSetStore(&acc->hdDeliver, st);
        hide->mode[slot] = 2;
    } else {
        st->priorityHitCount = 0;
        st->lastHitObject = 0;
        hide->mode[slot] = 1;
    }
}

extern void enemy_hitDetect(GameObject* obj);
/* Around an object's hitDetect callback. The object's own reports and those of its first child (its weapon) are
 * the ones Obj_UpdateObject clears, so they are the ones handled here. */
static void fhHitDetectBegin(GameObject* obj, FhHitHide* hide) {
    ObjHitsPriorityState* own = (ObjHitsPriorityState*)obj->anim.hitReactState;
    ObjHitsPriorityState* child = NULL;
    if (obj->childObjs[0] != NULL) {
        child = (ObjHitsPriorityState*)((GameObject*)obj->childObjs[0])->anim.hitReactState;
        if (child == own) {
            child = NULL;
        }
    }
    hide->mode[0] = 0;
    hide->mode[1] = 0;
    hide->delivered = 0;
    if (obj->anim.romDefNo == 0 || obj->anim.romDefNo == 0x1f) {
        /* The player's callback only closes the swing that landed (suppressOutgoingHits, which hit window it was).
         * That has to happen on the drawn frame of the hit: a tick later the swing has already hit a second time, and
         * the enemy reads the previous swing's strength. The enemy still gets the hit once, on its tick frame. */
        return;
    }
    if (obj->anim.dll != NULL && (void*)(*obj->anim.dll)->hitDetect == (void*)enemy_hitDetect &&
        ((own != NULL && own->lastHitObject != 0) || (child != NULL && child->lastHitObject != 0)) && own != NULL) {
        own->suppressOutgoingHits = 1; /* same for an enemy's own attack */
    }
    fhHitDetectBeginState(own, hide, 0);
    fhHitDetectBeginState(child, hide, 1);
    if (own != NULL && hide->mode[0] == 2) {
        hide->delivered = own->priorityHitCount != 0 || own->lastHitObject != 0;
        hide->wasEnabled = (own->flags & OBJHITS_PRIORITY_STATE_ENABLED) != 0;
        hide->wasSuppressed = own->suppressOutgoingHits != 0;
    }
}

/* A shot that switches itself off (or frees itself) in its hitDetect callback hits once at 60. Here the callback
 * hears of the hit on the next tick frame, after that frame's ObjHits_Update has already recorded the same shot a
 * second time, so every shot counted twice. The other side got the real report in this frame's update pass, so what
 * was recorded this frame is dropped everywhere. */
static void fhHitDropRepeat(GameObject* obj, FhHitHide* hide) {
    ObjHitsPriorityState* own = hide->state[0];
    GameObject** objects;
    FhHitAcc* acc;
    int first;
    int end;
    int i;
    if (hide->mode[0] != 2 || !hide->delivered) {
        return;
    }
    if (!(obj->objectFlags & OBJECT_FLAG_FREED) &&
        !(hide->wasEnabled && (own->flags & OBJHITS_PRIORITY_STATE_ENABLED) == 0) &&
        !(!hide->wasSuppressed && own->suppressOutgoingHits != 0)) {
        return;
    }
    objects = ObjList_GetObjects(&first, &end);
    for (i = 0; i < end; i++) {
        ObjHitsPriorityState* st;
        FhHitSet live;
        if (objects[i] == NULL || objects[i] == obj) {
            continue;
        }
        st = (ObjHitsPriorityState*)objects[i]->anim.hitReactState;
        if (st == NULL || st == own || (st->priorityHitCount == 0 && st->lastHitObject == 0)) {
            continue;
        }
        fhHitSetSnapshot(&live, st);
        fhHitSetForget(&live, (uintptr_t)obj);
        fhHitSetStore(&live, st);
    }
    for (i = 0; i < sFhHitAccCount; i++) {
        /* not delivered yet this tick frame: it still holds the real report */
        if (sFhHitAcc[i].deliverTick == gFhTickNo) {
            fhHitSetForget(&sFhHitAcc[i].hitDetect, (uintptr_t)obj);
        }
    }
    acc = fhHitAccFind(own, 0);
    if (acc != NULL) {
        acc->hitDetect.count = 0;
        acc->hitDetect.lastHitObject = 0;
    }
}

/* After the callback the reports of this drawn frame go back, for the next update to collect. */
static void fhHitDetectEnd(FhHitHide* hide) {
    int slot;
    for (slot = 0; slot < 2; slot++) {
        ObjHitsPriorityState* st = hide->state[slot];
        if (hide->mode[slot] == 1 && (st->priorityHitCount != 0 || st->lastHitObject != 0)) {
            FhHitSet added;
            FhHitSet merged;
            fhHitSetSnapshot(&added, st);
            merged = hide->saved[slot];
            fhHitSetAdd(&merged, &added);
            fhHitSetStore(&merged, st);
        } else if (hide->mode[slot] != 0) {
            fhHitSetStore(&hide->saved[slot], st);
        }
    }
}

/* True while obj hit something whose report its hitDetect callback has not been handed yet (above 60 fps only).
 * At 60 the callback has always run before the next update, so a shot's update must not end the shot first. */
int fhHitPending(GameObject* obj) {
    FhHitAcc* acc;
    if (!gFhHighRate || !gFhHitTickDelivery || obj->anim.hitReactState == NULL) {
        return 0;
    }
    acc = fhHitAccFind((ObjHitsPriorityState*)obj->anim.hitReactState, 0);
    return acc != NULL && (acc->hitDetect.count != 0 || acc->hitDetect.lastHitObject != 0);
}

/* Above 60 fps: true when this shot already counted against this target. A spent shot lives 50 more ticks at most,
 * so the same pointer inside that window is the same shot. */
#define FH_SHOT_NOTE_COUNT 16
#define FH_SHOT_WINDOW_TICKS 50
int fhShotRepeat(GameObject* target, GameObject* shot) {
    static struct {
        GameObject* target;
        GameObject* shot;
        u32 tick;
    } notes[FH_SHOT_NOTE_COUNT];
    static int next;
    int i;
    if (!gFhHighRate || shot == NULL) {
        return 0;
    }
    for (i = 0; i < FH_SHOT_NOTE_COUNT; i++) {
        if (notes[i].target == target && notes[i].shot == shot && gFhTickNo - notes[i].tick < FH_SHOT_WINDOW_TICKS) {
            return 1;
        }
    }
    notes[next].target = target;
    notes[next].shot = shot;
    notes[next].tick = gFhTickNo;
    next = (next + 1) % FH_SHOT_NOTE_COUNT;
    return 0;
}

void Obj_UpdateObject(GameObject* obj) {
    ObjAnimComponent* object;
    u8* t;
    BoneParticleEffectSpawnFn cb;

    object = &obj->anim;
    if (obj->objectFlags & OBJECT_FLAG_FREED) {
        return;
    }
    FH_LIST_STEP("object update", object->romDefNo);
    if (gObjUpdateFlags & 1) {
        switch (object->romDefNo) {
        case OBJECT_SEQID_SABRE:
        case OBJECT_SEQID_KRYSTAL:
            playerUpdateWhileTimeStopped(obj);
            break;
        case OBJECT_SEQID_STAFF:
            staffUpdateWhileTimeStopped(obj);
            break;
        case OBJECT_SEQID_DIE_DUSTER:
        case OBJECT_SEQID_DIE_FOX:
        case OBJECT_SEQID_DIE_KRYSTAL:
            (*object->dll)->update(obj);
            break;
        }
        return;
    }
    if (obj->colorFadeFlags != 0 && obj->ownerObj == NULL && (obj->colorFadeFlags & OBJ_COLOR_FADE_FLAG_ACTIVE)) {
        Obj_TickModelColorFadeRecursive(obj);
    }
    if (obj->pendingParentObj != NULL) {
        if (obj->childObjs[0] != NULL) {
            t = (u8*)((GameObject*)obj->childObjs[0])->anim.hitReactState;
            if (t != 0) {
                ((ObjHitsPriorityState*)((GameObject*)obj->childObjs[0])->anim.hitReactState)->lastHitObject = 0;
                ((ObjHitsPriorityState*)((GameObject*)obj->childObjs[0])->anim.hitReactState)->priorityHitCount = 0;
            }
        }
        if (object->hitReactState == NULL) {
            return;
        }
        ((ObjHitsPriorityState*)object->hitReactState)->lastHitObject = 0;
        ((ObjHitsPriorityState*)object->hitReactState)->priorityHitCount = 0;
        return;
    }
    if ((object->flags & 8) == 0) {
        object->previousLocalPosX = object->localPosX;
        object->previousLocalPosY = object->localPosY;
        object->previousLocalPosZ = object->localPosZ;
        object->previousWorldPosX = object->worldPosX;
        object->previousWorldPosY = object->worldPosY;
        object->previousWorldPosZ = object->worldPosZ;
    }
    obj->externalVelX = object->velocityX;
    obj->externalVelY = object->velocityY;
    obj->externalVelZ = object->velocityZ;
    if (obj->colorFadeFlags != 0 && obj->ownerObj == NULL && (obj->colorFadeFlags & OBJ_COLOR_FADE_FLAG_FROZEN)) {
        obj->colorFadeFrames = (s16)((f32)obj->colorFadeFrames - FH_TICK_TIME_DELTA());
        if (obj->colorFadeFrames <= 0) {
            obj->colorFadeFrames = 0;
            obj->colorFadeFlags &= ~OBJ_COLOR_FADE_FLAG_FROZEN;
            obj->fadeCounter = 0;
            ObjModel_ClearRenderAttachment(object->modelBanks[object->bankIndex]);
            cb = (*gBoneParticleEffectInterface)->spawnEffect;
            cb(obj, 0x7fb, NULL, 0x50, NULL);
            cb = (*gBoneParticleEffectInterface)->spawnEffect;
            cb(obj, 0x7fc, NULL, 0x32, NULL);
            Sfx_PlayFromObject(obj, SFXTRIG_barrel_bounce1);
        }
    }
    if (gFhHighRate && gFhHitTickDelivery && object->hitReactState != NULL) {
        if (obj->childObjs[0] != NULL) {
            fhHitUpdateBegin((ObjHitsPriorityState*)((GameObject*)obj->childObjs[0])->anim.hitReactState);
        }
        fhHitUpdateBegin((ObjHitsPriorityState*)object->hitReactState);
    }
    if ((obj->objectFlags & OBJECT_OBJFLAG_UPDATE_DISABLED) == 0) {
        do {
            switch (object->romDefNo) {
            case OBJECT_SEQID_SABRE:
            case OBJECT_SEQID_KRYSTAL:
                playerUpdate(obj);
                break;
            default:
                if (object->dll == NULL) {
                    continue;
                }
                if ((*object->dll)->update != NULL) {
                    (*object->dll)->update(obj);
                }
                break;
            }
            Obj_GetWorldPosition(obj, &object->worldPosX, &object->worldPosY, &object->worldPosZ);
        } while (0);
    }
    if (object->hitReactState != NULL) {
        if (obj->childObjs[0] != NULL) {
            t = (u8*)((GameObject*)obj->childObjs[0])->anim.hitReactState;
            if (t != 0) {
                ((ObjHitsPriorityState*)((GameObject*)obj->childObjs[0])->anim.hitReactState)->lastHitObject = 0;
                ((ObjHitsPriorityState*)((GameObject*)obj->childObjs[0])->anim.hitReactState)->priorityHitCount = 0;
            }
        }
        ((ObjHitsPriorityState*)object->hitReactState)->lastHitObject = 0;
        ((ObjHitsPriorityState*)object->hitReactState)->priorityHitCount = 0;
    }
    if (obj->anim.hitboxTransformState != NULL) {
        obj->anim.hitboxTransformState->contactObjectCount = 0;
        fhContactRestore(obj);
    }
}

void Obj_RunInitCallback(GameObject* obj, void* cb, int flags) {
    s16 mode = obj->anim.romDefNo;
    switch (mode) {
    case 0x1f:
    case 0:
        objLoadPlayerFromSave(obj);
        break;
    default: {
        ObjectInterfaceHandle p = obj->anim.dll;
        if (p != NULL) {
            ObjectInitCallback fn = (*p)->init;
            if ((intptr_t)fn != -1 && fn != NULL) {
                fn(obj, cb, flags);
            }
        }
        break;
    }
    }
    {
        ObjModelState* modelState = obj->anim.modelState;
        if (modelState != NULL) {
            modelState->flags |= OBJ_MODEL_STATE_SHADOW_INIT_CALLBACK_RAN;
        }
    }
    {
        f32 zero;
        obj->anim.previousLocalPosX = obj->anim.localPosX;
        obj->anim.previousLocalPosY = obj->anim.localPosY;
        obj->anim.previousLocalPosZ = obj->anim.localPosZ;
        obj->anim.previousWorldPosX = obj->anim.localPosX;
        obj->anim.previousWorldPosY = obj->anim.localPosY;
        obj->anim.previousWorldPosZ = obj->anim.localPosZ;
        zero = 0.0f;
        obj->externalVelX = zero;
        obj->externalVelY = zero;
        obj->externalVelZ = zero;
    }
}

void Obj_FreeObject(GameObject* obj) {
    int i;
    GameObject** base;

    if (obj->objectFlags & OBJECT_FLAG_FREED) {
        return;
    }
    Sfx_RemoveLoopedObjectSoundForObject(obj);
    Sfx_StopObjectChannel(obj, 0x7f);
    if (obj->objectFlags & OBJECT_FLAG_IN_UPDATE_LIST) {
        for (i = 0; i < gObjCount; i++) {
            if (gObjList[i] == obj) {
                break;
            }
        }
        if (i < gObjCount) {
            gObjCount--;
            for (; i < gObjCount; i++) {
                gObjList[i] = gObjList[i + 1];
            }
        } else {
            OSReport(sObjFreeNonExistentObjectWarning);
        }
        if (obj->objectFlags & OBJECT_FLAG_IN_UPDATE_LIST) {
            objList_remove(&gObjUpdateList, (uintptr_t)obj);
        }
        gObjPartitionPivot = 0;
    }
    for (i = 0; i < gObjDeferredFreeCount; i++) {
    }
    obj->objectFlags |= OBJECT_FLAG_FREED;
    if (obj->unkEA != 0) {
        i = 0;
        base = gObjPendingDefFreeList;
        for (; i < gObjPendingDefFreeCount; i++) {
            if (base[i] == obj) {
                break;
            }
        }
        if (i == gObjPendingDefFreeCount) {
            if (gObjPendingDefFreeCount < OBJ_PENDING_DEF_FREE_CAPACITY) {
                gObjPendingDefFreeList[gObjPendingDefFreeCount] = obj;
                gObjPendingDefFreeCount++;
                return;
            }
        } else {
            return;
        }
    }
    if (gObjDefCaptureMode == 2) {
        i = gObjDeferredFreeCount;
        if (gObjDeferredFreeCount != 0) {
            for (i = 0; i < gObjDeferredFreeCount; i++) {
                if (gObjDeferredFreeList[i] == obj) {
                    break;
                }
            }
        }
        if (i == gObjDeferredFreeCount) {
            gObjDeferredFreeList[gObjDeferredFreeCount] = obj;
            gObjDeferredFreeCount++;
            if (gObjDeferredFreeCount == OBJ_DEFERRED_FREE_CAPACITY) {
                gObjDeferredFreeCount--;
            }
        }
    } else {
        objFreeObjdef((u8*)obj, !gObjDefCaptureMode);
    }
}

void Obj_InsertIntoUpdateList(GameObject* obj) {
    if (obj->objectFlags & OBJECT_FLAG_IN_UPDATE_LIST) {
        ObjLinkedList* list = &gObjUpdateList;
        uintptr_t prev = 0;
        uintptr_t cur = list->head;
        int linkOff = list->nextOffset;
        while (cur != 0 && obj->anim.activeHitboxMode < ((GameObject*)cur)->anim.activeHitboxMode) {
            prev = cur;
            cur = *(uintptr_t*)((u8*)cur + linkOff);
        }
        objListAdd(&gObjUpdateList, prev, (uintptr_t)obj);
    }
}

void Obj_RemoveFromUpdateList(GameObject* obj) {
    if (obj->objectFlags & OBJECT_FLAG_IN_UPDATE_LIST) {
        objList_remove(&gObjUpdateList, (uintptr_t)obj);
    }
}

void modelInitBones(f32 scale, ObjModel* model) {
    f32* srcP;
    int off;
    int boneOff;
    f32* sumP;
    ModelFileHeader* hdr;
    ModelJointWork* tbl;
    int i;
    int parent;
    f32* src;
    ModelBone* bone;
    f32 zero;
    f32 sc;
    f32 w;
    f32 len;
    f32 vx;
    f32 vy;
    f32 vz;
    f32 v;
    f32 pv;
    f32 sums[152];
    ObjModel* m = model;

    sc = scale;
    hdr = (ModelFileHeader*)*(u8**)m;
    if ((!hdr->flags & 0x1000) || (hdr->jointCount == 0)) {
        return;
    }
    {
        if ((src = (f32*)hdr->unk18) != NULL && (tbl = m->jointWorkspace) != NULL) {
            zero = 0.0f;
            tbl->jointRadii[0] = src[0] * sc;
            if (tbl->jointRadii[0] == zero) {
                tbl->jointRadii[0] = src[1] * sc;
            }
            tbl->radiiSq[0] = tbl->jointRadii[0] * tbl->jointRadii[0];
            tbl->jointLengths[0] = 0.01f;
            tbl->jointCullDistances[0] = tbl->jointRadii[0];
            sums[0] = zero;
            i = 1;
            srcP = src + 1;
            off = 4;
            boneOff = 0x1c;
            sumP = &sums[1];
            for (; i < m->file->jointCount; srcP++, off += 4, boneOff += 0x1c, sumP++, i++) {
                *(f32*)((u8*)tbl->jointRadii + off) = sc * *srcP;
                *(f32*)((u8*)tbl->radiiSq + off) = *(f32*)((u8*)tbl->jointRadii + off) * *(f32*)((u8*)tbl->jointRadii + off);
                bone = (ModelBone*)(hdr->jointData + boneOff);
                parent = bone->parent;
                vx = bone->head[0];
                vy = bone->head[1];
                vz = bone->head[2];
                len = sqrtf(vx * vx + vy * vy + vz * vz);
                *(f32*)((u8*)tbl->jointLengths + off) = sc * len;
                v = *(f32*)((u8*)tbl->jointLengths + off);
                if (v == zero) {
                    *(f32*)((u8*)tbl->jointLengths + off) = 0.1f;
                }
                w = *(f32*)(hdr->unk1C + off);
                if (w >= 1.0f) {
                    *(f32*)((u8*)tbl->jointLengths + off) *= w;
                }
                *sumP = sums[parent] + *(f32*)((u8*)tbl->jointLengths + off);
                if (*srcP == zero) {
                    *(f32*)((u8*)tbl->jointCullDistances + off) = *(f32*)((u8*)tbl->jointCullDistances + parent * 4);
                } else {
                    *(f32*)((u8*)tbl->jointCullDistances + off) = *sumP + *(f32*)((u8*)tbl->jointRadii + off);
                    v = *(f32*)((u8*)tbl->jointCullDistances + off);
                    pv = *(f32*)((u8*)tbl->jointCullDistances + parent * 4);
                    *(f32*)((u8*)tbl->jointCullDistances + off) = (v > pv) ? v : pv;
                }
            }
        }
    }
}

int objGetTotalDataSize(void* tmpl, u8* def, s16* data, int flags) {
    ObjModelInstance* modelDef;
    int size;
    int r;
    int extra;

    modelDef = (ObjModelInstance*)def;
    size = modelDef->modelCount * sizeof(u8*) + sizeof(GameObject);
    switch (((GameObject*)tmpl)->anim.romDefNo) {
    case 0:
    case 0x1f:
        extra = sizeof(PlayerState);
        break;
    default:
        if (((GameObject*)tmpl)->anim.dll != NULL && (*((GameObject*)tmpl)->anim.dll)->getExtraSize != NULL) {
            extra = (*((GameObject*)tmpl)->anim.dll)->getExtraSize((GameObject*)tmpl);
        } else {
            extra = 0;
        }
        break;
    }
    size += extra;
    if ((flags & 0x40) || (modelDef->flags & OBJDEF_FLAG_HAS_EVENT)) {
        size = roundUpTo8(roundUpTo4(size) + sizeof(ObjAnimEventTable)) + 0x50;
    }
    if (flags & OBJLOAD_FLAG_WEAPON_DA) {
        size = roundUpTo8(roundUpTo4(size) + sizeof(ObjWeaponDaTable)) + 0x800;
    }
    if ((flags & 2) && modelDef->shadowType != OBJ_SHADOW_TYPE_NONE) {
        size = roundUpTo4(size) + sizeof(ObjModelState) + 4;
    }
    if (modelDef->hitboxStateCount != 0) {
        size = roundUpTo4(size) + sizeof(ObjHitsPriorityState);
        if ((s8)modelDef->primaryHitboxShapeFlags & 8) {
            size += sizeof(ObjHitboxTransformState);
        }
    }
    if (modelDef->jointCount != 0) {
        r = roundUpTo4(size);
        size = r + modelDef->jointCount * 0x12;
    }
    if (modelDef->textureSlotCount != 0) {
        r = roundUpTo4(size);
        size = r + modelDef->textureSlotCount * sizeof(ObjTextureRuntimeSlot);
    }
    if (modelDef->hitVolumeCount != 0) {
        r = roundUpTo4(size);
        size = r + modelDef->hitVolumeCount * 0x18;
    }
    if (modelDef->hitboxStateCount != 0 && modelDef->hitReactStateCount != 0) {
        size = roundUpTo8(size) + 0x12c;
    }
    if (modelDef->hitVolumeCount != 0) {
        r = roundUpTo4(size);
        size = r + modelDef->hitVolumeCount * 5;
    }
    return roundUpTo32(size);
}

void Obj_RegisterObject(GameObject* obj, int flags) {
    extern void Obj_RunInitCallback(GameObject * obj, void* cb, int flags);
    ObjAnimComponent* object;
    int id;
    uintptr_t prev;
    uintptr_t cur;
    int off;

    object = &obj->anim;
    if (object->parent != NULL) {
        Obj_TransformLocalPointToWorld(object->localPosX, object->localPosY, object->localPosZ, &object->worldPosX,
                                       &object->worldPosY, &object->worldPosZ, object->parent);
    } else {
        object->worldPosX = object->localPosX;
        object->worldPosY = object->localPosY;
        object->worldPosZ = object->localPosZ;
    }
    object->previousWorldPosX = object->worldPosX;
    object->previousWorldPosY = object->worldPosY;
    object->previousWorldPosZ = object->worldPosZ;
    object->previousLocalPosX = object->localPosX;
    object->previousLocalPosY = object->localPosY;
    object->previousLocalPosZ = object->localPosZ;
    Obj_RunInitCallback(obj, object->placementData, 0);
    if (object->hitReactState != NULL) {
        ((ObjHitsPriorityState*)object->hitReactState)->localPosX = object->localPosX;
        ((ObjHitsPriorityState*)object->hitReactState)->localPosY = object->localPosY;
        ((ObjHitsPriorityState*)object->hitReactState)->localPosZ = object->localPosZ;
        ((ObjHitsPriorityState*)object->hitReactState)->worldPosX = object->localPosX;
        ((ObjHitsPriorityState*)object->hitReactState)->worldPosY = object->localPosY;
        ((ObjHitsPriorityState*)object->hitReactState)->worldPosZ = object->localPosZ;
    }
    id = object->modelInstance->mapLoadObjectId;
    if (id > -1) {
        mapLoadForObject(id, obj);
    }
    if (object->modelInstance->flags & OBJDEF_FLAG_HITBOX_GROUP) {
        objAddObjectType(obj, OBJECT_OBJGROUP_HITBOX);
        if (object->activeHitboxMode != 0x5a && (object->modelInstance->flags & OBJDEF_FLAG_HITBOX_GROUP)) {
            object->activeHitboxMode = 0x5a;
        }
    } else {
        if (object->activeHitboxMode == 0) {
            object->activeHitboxMode = 0x50;
        }
    }
    if (flags & 1) {
        obj->objectFlags |= OBJECT_FLAG_IN_UPDATE_LIST;
        gObjList[gObjCount++] = obj;
        if (obj->objectFlags & OBJECT_FLAG_IN_UPDATE_LIST) {
            prev = 0;
            cur = gObjUpdateList.head;
            off = gObjUpdateList.nextOffset;
            while (cur != 0 && object->activeHitboxMode < ((GameObject*)cur)->anim.activeHitboxMode) {
                prev = cur;
                cur = *(uintptr_t*)(cur + off);
            }
            objListAdd(&gObjUpdateList, prev, (uintptr_t)obj);
        }
    }
    if (object->modelInstance->group8RegistrationCount > 0) {
        objAddObjectType(obj, OBJECT_OBJGROUP_GROUP8);
    }
    if (object->modelInstance->flags & OBJDEF_FLAG_HAS_MODELS) {
        gObjPartitionPivot = 0;
    }
}

void* loadCharacter(s16* data, int flags, int arg2, int arg3, void* parent, int unused) {
    extern void ObjAnim_LoadMoveEvents(u8 * obj, int dummy, ObjAnimEventTable* eventTable, u32 moveId, u8 load);
    int id;
    int offsets[20];
    void* models[20];
    GameObject tmpl;
    GameObject* tp;
    s16 seq;
    u8* modelPtr;
    u8* def;
    int fnFlags;
    int loadFlags;
    int idx;
    int i;
    int count;
    int total;
    ObjModelInstance* modelDef;
    GameObject* obj;
    u8** modelTable;
    int base;
    int allocSize;
    uintptr_t cursor;
    u8 n;
    u16 modelFlags;
    u8 renderFlags;
    f32 max;
    s16 seq2[1];
    u32 cullScale;
    int size;
    int dllStateSize;
    uintptr_t alignedCursor;
    int j;

    seq = *data;
    if (flags & 2) {
        id = seq;
    } else {
        if (seq > gObjSeqToObjIdMax) {
            fprintf(stderr, "[obj] seq %d > max %d\n", seq, gObjSeqToObjIdMax);
            return NULL;
        }
        id = gObjSeqToObjIdTable[seq];
    }
    memset(&tmpl, 0, sizeof(tmpl));
    tp = &tmpl;
    def = loadObjectFile(id);
    tmpl.anim.modelInstance = (ObjModelInstance*)def;
    if (def == NULL || (intptr_t)def == -1) {
        fprintf(stderr, "[obj] def load failed id=%d seq=%d def=%p\n", id, seq, (void*)def);
        return NULL;
    }
    modelDef = (ObjModelInstance*)def;
    tmpl.anim.classId = modelDef->category;
    tmpl.anim.rootMotionScale = modelDef->rootMotionScaleBase;
    tmpl.anim.flags = 2;
    if (modelDef->flags & OBJDEF_FLAG_TRANSLUCENT) {
        tmpl.anim.flags = tmpl.anim.flags | 0x80;
    }
    if (modelDef->flags & OBJDEF_FLAG_FORCE_ALPHA_SORT) {
        tmpl.objectFlags = tmpl.objectFlags | 0x80;
    }
    if (flags & 4) {
        tmpl.anim.flags = tmpl.anim.flags | 0x2000;
    }
    tmpl.anim.localPosX = ((ObjPlacement*)data)->posX;
    tmpl.anim.localPosY = ((ObjPlacement*)data)->posY;
    tmpl.anim.localPosZ = ((ObjPlacement*)data)->posZ;
    tmpl.anim.defId = id;
    tmpl.anim.placementData = data;
    tmpl.anim.romDefNo = seq;
    tmpl.romListBit = arg3;
    tmpl.anim.mapEventSlot = arg2;
    tmpl.anim.activeMove = -1;
    tmpl.seqIndex = -1;
    tmpl.anim.alpha = 0xff;
    tmpl.msgQueue = NULL;
    tmpl.sphereMapIntensity = 0xff;
    tmpl.anim.loadDistance = (f32)(int)(((ObjPlacement*)data)->loadRange << 3);
    tmpl.anim.cullDistance2 = (f32)(int)(((ObjPlacement*)data)->unk07 << 3);
    n = (((ObjPlacement*)data)->mapActFlagsHi & 0x18) >> 3;
    tmpl.lightColorSlot = n;
    if (n == 0) {
        tmpl.lightColorSlot = tmpl.anim.modelInstance->defaultModelVariant;
    } else {
        n -= 1;
        tmpl.lightColorSlot = n;
    }
    tmpl.anim.dll = NULL;
    if ((int)modelDef->dllId != -1) {
        tmpl.anim.dll = Resource_Acquire(modelDef->dllId & 0xffff, 6);
    }
    switch (tmpl.anim.romDefNo) {
    case OBJECT_SEQID_SABRE:
    case OBJECT_SEQID_KRYSTAL:
        fnFlags = 0x1cb;
        break;
    default:
        if (tmpl.anim.dll != NULL && (intptr_t)(*tmpl.anim.dll)->getObjectTypeId != -1 &&
            (*tmpl.anim.dll)->getObjectTypeId != NULL) {
            fnFlags = (*tmpl.anim.dll)->getObjectTypeId(tp);
        } else {
            fnFlags = 0;
        }
        break;
    }
    if (modelDef->flags & OBJDEF_FLAG_RELATED_TO_MODELS) {
        loadFlags = fnFlags & ~1;
    } else {
        loadFlags = fnFlags | 1;
    }
    if (modelDef->shadowType != OBJ_SHADOW_TYPE_NONE) {
        loadFlags |= OBJLOAD_FLAG_HAS_SHADOW;
    } else {
        loadFlags &= ~OBJLOAD_FLAG_HAS_SHADOW;
    }
    if (modelDef->shadowType == OBJ_SHADOW_TYPE_CRASH) {
        loadFlags |= OBJLOAD_FLAG_SHADOW_TYPE3;
    }
    if (modelDef->flags & OBJDEF_FLAG_HAS_MODELS) {
        loadFlags |= OBJLOAD_FLAG_SINGLE_MODEL;
    }
    total = 0;
    i = 0;
    count = modelDef->modelCount;
    if (loadFlags & OBJLOAD_FLAG_INDEXED_MODEL) {
        i = (loadFlags >> 0xb) & 0xf;
        if (i < count) {
            models[i] = ObjModel_Load(-fhKrystalActorModelId(modelDef, modelDef->modelFileIds[i]), loadFlags, &size);
            offsets[i] = total;
            total += size;
        }
    } else if (!(loadFlags & OBJLOAD_FLAG_SINGLE_MODEL)) {
        for (; i < count; i++) {
            models[i] = ObjModel_Load(-fhKrystalActorModelId(modelDef, modelDef->modelFileIds[i]), loadFlags, &size);
            offsets[i] = total;
            total += size;
        }
    }
    base = objGetTotalDataSize(tp, def, data, loadFlags);
    allocSize = base + total;
    obj = mmAlloc(allocSize, 0xe, 0);
    if (modelDef != NULL && modelDef->dllId == 195) sFhPlayerLoadFlags = loadFlags;
    memcpy(obj, &tmpl, sizeof(tmpl));
    memset((u8*)obj + sizeof(GameObject), 0, allocSize - sizeof(GameObject));
    modelTable = (u8**)(obj + 1);
    obj->anim.modelBanks = (ObjModel**)modelTable;
    obj->anim.modelInstance->flags |= OBJDEF_FLAG_RUNTIME_BATCHABLE;
    i = 0;
    obj->afterBonesCallback = NULL;
    if (loadFlags & OBJLOAD_FLAG_INDEXED_MODEL) {
        idx = (loadFlags >> 0xb) & 0xf;
        if (idx < count) {
            modelTable[idx] = (u8*)obj + base + offsets[idx];
            ObjModel_LoadAnimData(models[idx], loadFlags, modelTable[idx]);
            if (!(((ObjModel*)modelTable[idx])->file->flags & 0x8000)) {
                obj->anim.modelInstance->flags &= ~OBJDEF_FLAG_RUNTIME_BATCHABLE;
            }
            ObjModel_LoadRenderOpTextures(modelTable[idx], obj);
            modelInitBones(obj->anim.rootMotionScale, modelTable[idx]);
            if (obj->anim.modelInstance->flags & OBJDEF_FLAG_DEFERRED_RENDER) {
                ObjModel_SetRenderCallback(modelTable[idx], objCausticReflectionRenderCb);
            } else {
                renderFlags = obj->anim.modelInstance->renderFlags;
                if (renderFlags & 1) {
                    ObjModel_SetRenderCallback(modelTable[idx], objModelNormalDiskRenderCb);
                } else if (renderFlags & 0x80) {
                    ObjModel_SetRenderCallback(modelTable[idx], objModelProjectedIndirectRenderCb);
                }
            }
        }
    } else if (!(loadFlags & OBJLOAD_FLAG_SINGLE_MODEL)) {
        for (; i < count; i++) {
            modelTable[i] = (u8*)obj + base + offsets[i];
            ObjModel_LoadAnimData(models[i], loadFlags, modelTable[i]);
            modelFlags = ((ObjModel*)modelTable[i])->file->flags;
            if (!(modelFlags & 0x8000) && !(modelFlags & 0x4000)) {
                obj->anim.modelInstance->flags &= ~OBJDEF_FLAG_RUNTIME_BATCHABLE;
            }
            ObjModel_LoadRenderOpTextures(modelTable[i], obj);
            modelInitBones(obj->anim.rootMotionScale, modelTable[i]);
            if (obj->anim.modelInstance->flags & OBJDEF_FLAG_DEFERRED_RENDER) {
                ObjModel_SetRenderCallback(modelTable[i], objCausticReflectionRenderCb);
            } else {
                renderFlags = obj->anim.modelInstance->renderFlags;
                if (renderFlags & 1) {
                    ObjModel_SetRenderCallback(modelTable[i], objModelNormalDiskRenderCb);
                } else if (renderFlags & 0x80) {
                    ObjModel_SetRenderCallback(modelTable[i], objModelProjectedIndirectRenderCb);
                }
            }
        }
    }
    cursor = ((uintptr_t)modelTable + modelDef->modelCount * sizeof(u8*) + 3) & ~(uintptr_t)3;
    switch (obj->anim.romDefNo) {
    case OBJECT_SEQID_SABRE:
    case OBJECT_SEQID_KRYSTAL:
        dllStateSize = sizeof(PlayerState);
        break;
    default:
        if (obj->anim.dll != NULL && (*obj->anim.dll)->getExtraSize != NULL) {
            dllStateSize = (*obj->anim.dll)->getExtraSize(obj);
        } else {
            dllStateSize = 0;
        }
        break;
    }
    if (dllStateSize != 0) {
        obj->extra = (void*)cursor;
        cursor += dllStateSize;
    } else {
        obj->extra = NULL;
    }
    if ((loadFlags & OBJLOAD_FLAG_ANIM_EVENTS) || (obj->anim.modelInstance->flags & OBJDEF_FLAG_HAS_EVENT)) {
        seq2[0] = obj->anim.romDefNo;
        alignedCursor = (cursor + 3) & ~(uintptr_t)3;
        obj->anim.eventTable = (ObjAnimEventTable*)alignedCursor;
        cursor = (alignedCursor + sizeof(ObjAnimEventTable) + 7) & ~(uintptr_t)7;
        obj->anim.eventTable->entries = (s16*)cursor;
        ObjAnim_LoadMoveEvents((u8*)obj, seq2[0], obj->anim.eventTable, 0, 1);
        cursor += 0x50;
    }
    if (!(loadFlags & OBJLOAD_FLAG_WEAPON_DA) || modelTable[0] == NULL) {
        alignedCursor = cursor;
    } else {
        alignedCursor = (cursor + 3) & ~(uintptr_t)3;
        obj->anim.weaponDaTable = (ObjWeaponDaTable*)alignedCursor;
        alignedCursor = (alignedCursor + sizeof(ObjWeaponDaTable) + 7) & ~(uintptr_t)7;
        obj->anim.weaponDaTable->entries = (s16*)alignedCursor;
        alignedCursor += 0x800;
    }
    cursor = alignedCursor;
    if ((loadFlags & OBJLOAD_FLAG_HAS_SHADOW) && modelDef->shadowType != OBJ_SHADOW_TYPE_NONE) {
        cursor = shadowInit(obj, cursor, 0);
    }
    max = 10.0f;
    i = 0;
    for (; i < obj->anim.modelInstance->modelCount; i++) {
        modelPtr = modelTable[i];
        if (modelPtr != NULL) {
            if ((f32)modelFileHeaderGetCullDistance(*(ModelFileHeader**)modelPtr) > max) {
                max = modelFileHeaderGetCullDistance(*(ModelFileHeader**)modelPtr);
            }
        }
    }
    cullScale = obj->anim.modelInstance->cullDistScale;
    if (cullScale != 0) {
        max = max * ((10.0f * cullScale) / 255.0f);
    }
    obj->anim.hitboxScale = max;
    if (modelDef->hitboxStateCount != 0) {
        cursor = ObjHits_AllocObjectState(obj, cursor);
        if ((s8)modelDef->primaryHitboxShapeFlags & 8) {
            cursor = ObjHitbox_AllocRotatedBounds((ObjHitbox*)obj, cursor);
        }
    }
    if (modelDef->jointCount != 0) {
        alignedCursor = (cursor + 3) & ~(uintptr_t)3;
        obj->anim.jointPoseData = (u8*)alignedCursor;
        cursor = alignedCursor + modelDef->jointCount * 0x12;
    }
    if (modelDef->textureSlotCount != 0) {
        alignedCursor = (cursor + 3) & ~(uintptr_t)3;
        obj->anim.textureSlots = (ObjTextureRuntimeSlot*)alignedCursor;
        cursor = alignedCursor + modelDef->textureSlotCount * sizeof(ObjTextureRuntimeSlot);
    }
    if (modelDef->hitVolumeCount != 0) {
        alignedCursor = (cursor + 3) & ~(uintptr_t)3;
        obj->anim.hitVolumeTransforms = (ObjHitVolumeRuntimeTransform*)alignedCursor;
        cursor = alignedCursor + modelDef->hitVolumeCount * 0x18;
    }
    if (modelDef->hitboxStateCount != 0 && modelDef->hitReactStateCount != 0) {
        alignedCursor = (cursor + 3) & ~(uintptr_t)3;
        cursor = ObjHitReact_InitState(obj->anim.romDefNo, (ObjModel*)modelTable[0], obj->anim.hitReactState,
                                       alignedCursor, &obj->anim);
    }
    if (modelDef->hitVolumeCount != 0) {
        obj->anim.hitVolumeBounds = (ObjHitVolumeRuntimeBounds*)((cursor + 3) & ~(uintptr_t)3);
        j = 0;
        for (; j < modelDef->hitVolumeCount; j++) {
            obj->anim.hitVolumeBounds[j].flags = modelDef->hitVolumes[j].flags;
            obj->anim.hitVolumeBounds[j].bounds[0] = modelDef->hitVolumes[j].bounds[0];
            obj->anim.hitVolumeBounds[j].bounds[3] = modelDef->hitVolumes[j].bounds[3];
            obj->anim.hitVolumeBounds[j].bounds[1] = modelDef->hitVolumes[j].bounds[1];
            obj->anim.hitVolumeBounds[j].bounds[2] = modelDef->hitVolumes[j].bounds[2];
        }
    }
    obj->anim.parent = parent;
    return obj;
}

GameObject* objSetupObject(ObjPlacement* data, int flags, int mapLayer, int objIndex, void* parent) {
    GameObject* obj;
    if (getLoadedFileFlags(0) & 0x100000) {
        OSReport(sObjSetupObjectLoadingLockedWarning, objIndex);
        return NULL;
    }
    obj = loadCharacter((s16*)data, flags, mapLayer, objIndex, parent, 0);
    if (obj != NULL) {
        Obj_RegisterObject(obj, flags);
        OSReport(sObjDebugStrings, obj->anim.modelInstance->name);
    }
    return obj;
}

u8 Obj_IsLoadingLocked(void) {
    return (getLoadedFileFlags(0) & 0x100000) == 0;
}
void* getTablesBinEntry(int i) {
    if (i < 0 || i >= gObjTablesBinCount) {
        return gObjTablesBinData;
    }
    return gObjTablesBinData + gObjTablesBinIndex[i] * 4;
}

GameObject* ObjList_FindObjectById(u32 objectId) {
    ObjListObjectDef* def;
    GameObject* obj;
    int i;
    int count = gObjCount;
    GameObject** arr = gObjList;
    for (i = 0; i < count; i++) {
        obj = arr[i];
        def = (ObjListObjectDef*)obj->anim.placementData;
        if (def != NULL && def->objectId == objectId) {
            return obj;
        }
    }
    return NULL;
}

GameObject** ObjList_GetObjects(int* outA, int* outB) {
    if (outA != NULL) {
        *outA = 0;
    }
    if (outB != NULL) {
        *outB = gObjCount;
    }
    return gObjList;
}

void Obj_ApplyPendingParentLinks(void) {
    int i;
    for (i = 0; i < gObjCount; i++) {
        GameObject* obj = gObjList[i];
        obj->anim.resetHitboxFlags &= ~7;
        if (obj->pendingParentObj != NULL) {
            if (obj->anim.parent == NULL && ((GameObject*)obj->pendingParentObj)->anim.parent != NULL) {
                obj->anim.parent = ((GameObject*)obj->pendingParentObj)->anim.parent;
            }
            obj->pendingParentObj = NULL;
        }
    }
}

int ObjList_PartitionForRender(int* out) {
    void* swapObj;
    int i;
    int j;
    int hi;

    *out = gObjCount;
    i = gObjPartitionPivot;
    if (i != 0) {
        return i;
    }
    i = 0;
    j = gObjCount - 1;
    hi = j;
    while (i <= j) {
        int stop;

        stop = 0;
        while (i <= hi && stop == 0) {
            if (((ObjAnimComponent*)gObjList[i])->modelInstance->flags & OBJDEF_FLAG_HAS_MODELS) {
                i++;
            } else {
                stop = -1;
            }
        }
        stop = 0;
        while (j >= 0 && stop == 0) {
            if (!(((ObjAnimComponent*)gObjList[j])->modelInstance->flags & OBJDEF_FLAG_HAS_MODELS)) {
                j--;
            } else {
                stop = -1;
            }
        }
        if (i < j) {
            swapObj = gObjList[i];
            gObjList[i] = gObjList[j];
            gObjList[j] = swapObj;
            i++;
            j--;
        }
    }
    gObjPartitionPivot = i;
    return i;
}

void Obj_ResetObjectSystem(void) {
    int i;

    Obj_FreeDeferredObjects();
    gObjDeferredFreeCount = 0;
    gObjDefCaptureMode = 0;
    i = gObjCount - 1;
    for (; i >= 0; i--) {
        Obj_FreeObject(gObjList[i]);
    }
    Obj_FreeDeferredObjects();
    gObjDefCaptureMode = 2;
    gObjDeferredFreeCount = 0;
    gObjPendingDefFreeCount = 0;
    gObjCount = 0;
    objListInit(&gObjUpdateList, offsetof(GameObject, anim.next));
    gObjDeferredFreeCount = 0;
    gObjPendingDefFreeCount = 0;
    lbl_803DCB70 = 0;
    gObjCount = 0;
    objListInit(&gObjUpdateList, offsetof(GameObject, anim.next));
    gObjPartitionPivot = 0;
    objTypeInit();
    ObjHits_ResetWorkBuffers();
    (*gCameraInterface)->setFocus(NULL, 0);
    AudioStream_StopAll();
}

void Obj_FlushDeferredFreeList(void) {
    int i;
    for (i = 0; i < gObjDeferredFreeCount; i++) {
        void* p = gObjDeferredFreeList[i];
        if (p != NULL) {
            objFreeObjdef(p, 0);
            gObjDeferredFreeList[i] = NULL;
        }
    }
    gObjDeferredFreeCount = 0;
}

void Obj_UpdateModelBlendStates(void) {
    ObjAnimComponent* childAnim;
    ObjAnimComponent* objAnim;
    int k;
    int i;
    int j;
    GameObject* obj;
    GameObject* child;
    ObjModel* m;
    GameObject* c0;
    u8* bp;
    ObjModelState* modelState;

    i = 0;
    for (; i < gObjCount; i++) {
        obj = gObjList[i];
        objAnim = (ObjAnimComponent*)obj;
        if (obj != 0 && objAnim->modelInstance != NULL) {
            modelState = objAnim->modelState;
            if (modelState != NULL) {
                modelState->shadowCastSlot = NULL;
            }
            k = 0;
            for (; k < objAnim->modelInstance->modelCount; k++) {
                m = objAnim->modelBanks[k];
                if (m != 0) {
                    m->bufferFlags &= ~8;
                    if (m->file->morphTargetCount != 0) {
                        ObjModel_AdvanceBlendChannels((u8*)m, timeDelta);
                    }
                }
            }
            j = 0;
            for (; j < obj->childCount; j++) {
                child = obj->childObjs[j];
                childAnim = (ObjAnimComponent*)child;
                if (child != 0 && childAnim->modelInstance != NULL) {
                    k = 0;
                    for (; k < childAnim->modelInstance->modelCount; k++) {
                        m = childAnim->modelBanks[k];
                        if (m != 0) {
                            m->bufferFlags &= ~8;
                            if (m->file->morphTargetCount != 0) {
                                c0 = (GameObject*)(child->pendingParentObj);
                                if (c0 != 0) {
                                    bp = (u8*)c0->extra;
                                } else {
                                    bp = 0;
                                }
                                if (c0 == 0 || (bp != 0 && ((ObjSeqState*)bp)->movementState == 0)) {
                                    ObjModel_AdvanceBlendChannels((u8*)m, timeDelta);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

void Obj_UpdateAllObjects(u8 flags) {
    int updateFlags;
    int off;
    int timeStop;
    u8* obj2;
    uintptr_t child;
    uintptr_t obj;
    uintptr_t obj3;
    int count1;
    int count2;
    ObjHitsPriorityState* t;
    ObjectHitDetectCallback cb;
    FhHitHide fhHitHide;
    int fhHide;

    updateFlags = flags;
    gObjUpdateFlags = updateFlags;
    off = gObjUpdateList.nextOffset;
    timeStop = updateFlags & 1;
    if (timeStop == 0) {
        trackTickDynamicSlotCooldowns();
        fhContactAdvance();
    }
    Obj_UpdateModelBlendStates();
    ObjHitReact_ResetActiveObjects(gObjCount);
    obj = gObjUpdateList.head;
    while (obj != 0 && ((ObjAnimComponent*)obj)->activeHitboxMode == 0x64) {
        Obj_UpdateObject((GameObject*)obj);
        obj = *(uintptr_t*)(obj + off);
    }
    while (obj != 0 && (((ObjAnimComponent*)obj)->modelInstance->flags & OBJDEF_FLAG_HITBOX_GROUP)) {
        Obj_UpdateObject((GameObject*)obj);
        ((GameObject*)obj)->anim.transformMatrixIndex = Obj_BuildTransformMatrixSlot((GameObject*)obj);
        obj = *(uintptr_t*)(obj + off);
    }
    if (timeStop == 0) {
        ObjHitReact_UpdateResetObjects();
    }
    for (; obj != 0; obj = *(uintptr_t*)(obj + off)) {
        t = (ObjHitsPriorityState*)((void*)((GameObject*)obj)->anim.hitReactState);
        if (t != 0) {
            if ((t->shapeFlags & 8) == 0 || (t->flags & 1) == 0) {
                Obj_UpdateObject((GameObject*)obj);
            }
        } else {
            Obj_UpdateObject((GameObject*)obj);
        }
    }
    obj2 = (u8*)objGetAllOfType(0, &count1);
    if (count1 != 0) {
        obj2 = *(u8**)obj2;
    } else {
        obj2 = 0;
    }
    if (obj2 != 0 && (child = (uintptr_t)((GameObject*)obj2)->childObjs[0]) != 0) {
        ((GameObject*)child)->anim.parent = ((GameObject*)obj2)->anim.parent;
        Obj_UpdateObject(((GameObject*)obj2)->childObjs[0]);
    }
    if (timeStop == 0) {
        FH_LIST_STEP("ObjHits_Update", 0);
        ObjHits_Update(gObjCount);
        obj3 = gObjUpdateList.head;
        for (; obj3 != 0; obj3 = *(uintptr_t*)(obj3 + off)) {
            if ((((GameObject*)obj3)->objectFlags & OBJECT_OBJFLAG_HITDETECT_DISABLED) == 0) {
                FH_LIST_STEP("object hitDetect", ((GameObject*)obj3)->anim.romDefNo);
                fhHide = 0;
                if (gFhHighRate && gFhHitTickDelivery && ((GameObject*)obj3)->anim.hitReactState != NULL &&
                    (((GameObject*)obj3)->anim.romDefNo == 0 || ((GameObject*)obj3)->anim.romDefNo == 0x1f ||
                     (((GameObject*)obj3)->anim.dll != 0 && (*((GameObject*)obj3)->anim.dll)->hitDetect != NULL))) {
                    fhHitDetectBegin((GameObject*)obj3, &fhHitHide);
                    fhHide = 1;
                }
                switch (((GameObject*)obj3)->anim.romDefNo) {
                case 0:
                case 0x1f:
                    playerDoHitDetection((GameObject*)obj3);
                    break;
                default:
                    if (((GameObject*)obj3)->anim.dll == 0) {
                        continue;
                    }
                    cb = (*((GameObject*)obj3)->anim.dll)->hitDetect;
                    if (cb == NULL) {
                        continue;
                    }
                    cb((GameObject*)obj3);
                    break;
                }
                if (fhHide) {
                    fhHitDetectEnd(&fhHitHide);
                    fhHitDropRepeat((GameObject*)obj3, &fhHitHide);
                }
                Obj_GetWorldPosition((GameObject*)obj3, &((GameObject*)obj3)->anim.worldPosX,
                                     &((GameObject*)obj3)->anim.worldPosY, &((GameObject*)obj3)->anim.worldPosZ);
            }
        }
        obj2 = (u8*)objGetAllOfType(0, &count2);
        obj2 = (count2 != 0) ? *(u8**)obj2 : 0;
        if (obj2 != 0 && ((GameObject*)obj2)->childObjs[0] != 0) {
            ((GameObject*)((GameObject*)obj2)->childObjs[0])->anim.parent = ((GameObject*)obj2)->anim.parent;
            child = (uintptr_t)((GameObject*)obj2)->childObjs[0];
            if ((((GameObject*)child)->objectFlags & OBJECT_OBJFLAG_HITDETECT_DISABLED) == 0) {
                FH_LIST_STEP("child hitDetect", ((GameObject*)child)->anim.romDefNo);
                fhHide = 0;
                if (gFhHighRate && gFhHitTickDelivery && ((GameObject*)child)->anim.hitReactState != NULL) {
                    fhHitDetectBegin((GameObject*)child, &fhHitHide);
                    fhHide = 1;
                }
                do {
                    switch (((GameObject*)child)->anim.romDefNo) {
                    case 0:
                    case 0x1f:
                        playerDoHitDetection((GameObject*)child);
                        break;
                    default:
                        if (((GameObject*)child)->anim.dll == 0) {
                            continue;
                        }
                        cb = (*((GameObject*)child)->anim.dll)->hitDetect;
                        if (cb == NULL) {
                            continue;
                        }
                        cb((GameObject*)child);
                        break;
                    }
                    Obj_GetWorldPosition((GameObject*)child, &((GameObject*)child)->anim.worldPosX,
                                         &((GameObject*)child)->anim.worldPosY, &((GameObject*)child)->anim.worldPosZ);
                } while (0);
                if (fhHide) {
                    fhHitDetectEnd(&fhHitHide);
                    fhHitDropRepeat((GameObject*)child, &fhHitHide);
                }
            }
        }
        FH_LIST_STEP("waterfx", 0);
        (*gWaterfxInterface)->runFrame(framesThisStep);
    }
    if ((updateFlags & 2) == 0) {
        FH_LIST_STEP("modgfx", 0);
        (*gModgfxInterface)->updateActiveEffects();
        FH_LIST_STEP("expgfx", 0);
        (*gExpgfxInterface)->updateFrameState(0, framesThisStep);
    }
    if (timeStop == 0) {
        ObjHits_TickPriorityHitCooldowns();
        FH_LIST_STEP("sequence run", 0);
        (*gObjectTriggerInterface)->run();
        FH_LIST_STEP("sequence camera", 0);
        (*gObjectTriggerInterface)->updateCamera();
        FH_LIST_STEP("camera", 0);
        (*gCameraInterface)->update(framesThisStep);
    }
    FH_LIST_STEP("after objects", 0);
    /* collected hit reports are used up by the tick frame's passes: drop the entries that hold nothing new */
    if (sFhHitAccCount != 0) {
        if (!gFhHighRate || !gFhHitTickDelivery) {
            sFhHitAccCount = 0;
        } else if (FH_TICK() && timeStop == 0) {
            fhHitAccCompact();
        }
    }
}

void Obj_InitObjectSystem(void) {
    s16* p;
    int* q;
    int i;

    gObjDeferredFreeList = mmAlloc(OBJ_DEFERRED_FREE_CAPACITY * sizeof(*gObjDeferredFreeList), 0xe, 0);
    gObjPendingDefFreeList = mmAlloc(OBJ_PENDING_DEF_FREE_CAPACITY * sizeof(*gObjPendingDefFreeList), 0xe, 0);
    lbl_803DCBC0 = mmAlloc(0x10, 0xe, 0);
    loadAssetFileById(&gObjSeqToObjIdTable, MLDF_FILEID_OBJINDEX_BIN);
    gObjSeqToObjIdMax = (getDataFileSize(MLDF_FILEID_OBJINDEX_BIN) >> 1) - 1;
    fhSwapU16Array(gObjSeqToObjIdTable, gObjSeqToObjIdMax + 1);
    for (p = gObjSeqToObjIdTable + gObjSeqToObjIdMax; *p == 0;) {
        p--;
        gObjSeqToObjIdMax--;
    }
    loadAssetFileById(&gObjFileOffsetTable, MLDF_FILEID_OBJECTS_TAB);
    gObjFileCount = 0;
    for (q = gObjFileOffsetTable; *q != -1;) {
        q++;
        gObjFileCount++;
    }
    gObjFileCount--;
    gObjFileBufferTable = mmAlloc(gObjFileCount * sizeof(*gObjFileBufferTable), 0xe, 0);
    gObjFileRefCount = mmAlloc(gObjFileCount * sizeof(*gObjFileRefCount), 0xe, 0);
    for (i = 0; i < gObjFileCount; i++) {
        gObjFileRefCount[i] = 0;
    }
    loadAssetFileById(&gObjTablesBinData, MLDF_FILEID_TABLES_BIN);
    loadAssetFileById(&gObjTablesBinIndex, MLDF_FILEID_TABLES_TAB);
    gObjTablesBinCount = 0;
    for (q = gObjTablesBinIndex; *q != -1;) {
        q++;
        gObjTablesBinCount++;
    }
    gObjList = mmAlloc(OBJ_LIST_CAPACITY * sizeof(*gObjList), 0xe, 0);
    ObjHits_InitWorkBuffers();
    gObjDeferredFreeCount = 0;
    gObjPendingDefFreeCount = 0;
    lbl_803DCB70 = 0;
    gObjCount = 0;
    objListInit(&gObjUpdateList, offsetof(GameObject, anim.next));
    gObjPartitionPivot = 0;
    objTypeInit();
    ObjHits_ResetWorkBuffers();
}
