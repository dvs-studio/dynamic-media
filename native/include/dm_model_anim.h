#ifndef DM_MODEL_ANIM_H
#define DM_MODEL_ANIM_H

#include "dm_types.h"

#define DM_ANIM_MAX_BONES 256
#define DM_ANIM_MAX_CLIPS 64
#define DM_ANIM_MAX_BVH_FRAMES 16384

typedef struct DmModelBone {
    int32_t parent_index; /* -1 for root */
    float rest_pos[3];
    bool is_root;
    char name[64];
} DmModelBone;

typedef struct DmModelClip {
    int32_t index;
    int64_t duration_ms;
    int32_t frame_count;
    float fps;
    char name[96];
} DmModelClip;

typedef struct DmModelSkeletonInfo {
    bool valid;
    bool has_mesh;
    bool has_skeleton;
    bool bvh_multi_root;
    uint32_t mesh_count;
    uint32_t bone_count;
    uint32_t clip_count;
    DmModelBone bones[DM_ANIM_MAX_BONES];
    DmModelClip clips[DM_ANIM_MAX_CLIPS];
    char importer[32];
    char error_reason[256];
} DmModelSkeletonInfo;

typedef struct DmModelPoseJoint {
    int32_t parent_index;
    bool is_root;
    float pos[3];
} DmModelPoseJoint;

typedef struct DmModelPoseEval {
    bool valid;
    uint32_t joint_count;
    DmModelPoseJoint joints[DM_ANIM_MAX_BONES];
    float min_v[3];
    float max_v[3];
    bool has_bounds;
    int64_t eval_time_ms;
} DmModelPoseEval;

/* Inspects FBX, glTF/GLB, or BVH for mesh/skeleton/clip metadata (external image/texture reads disabled). */
bool dm_model_anim_inspect(const char *model_path, DmModelSkeletonInfo *out_info);

/* Evaluates rest pose (clip_index < 0) or animated pose at time_ms for FBX, glTF/GLB, or BVH. */
bool dm_model_anim_evaluate_pose(
    const char *model_path,
    int32_t clip_index,
    int64_t time_ms,
    DmModelPoseEval *out_pose,
    char *out_err,
    size_t err_cap
);

/* Software-rasterizes an evaluated skeleton pose into straight-alpha BGRA for static .xpng baking or canvas blitting. */
bool dm_model_anim_rasterize_pose(
    const DmModelPoseEval *pose,
    int32_t size_px,
    int32_t bg_style,
    float yaw_offset_rad,
    float pitch_offset_rad,
    float zoom_scale,
    float pan_x,
    float pan_y,
    uint8_t **out_bgra
);

/* Formats capability string e.g. "Mesh: Yes | Skeleton: 24 bones | Clips: 2" */
void dm_model_format_capability_summary(
    bool has_mesh,
    bool has_skeleton,
    uint32_t bone_count,
    uint32_t clip_count,
    char *out_buf,
    size_t out_cap
);

#endif /* DM_MODEL_ANIM_H */
