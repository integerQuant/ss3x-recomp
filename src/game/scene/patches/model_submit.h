struct ssx3_grid_crowd3d;
#ifndef SSX3_NATIVE_PATCH_MODEL_SUBMIT_H
#define SSX3_NATIVE_PATCH_MODEL_SUBMIT_H
struct ssx3_grid_texture_attachment;
#include "scene/patches/producer.h"
/* Each part is a real decoded model-owned object; a -1 parent denotes a root.
 * The transform pointer can be the process identity object itself. */
struct ssx3_patch_motion_knot {float values[6];};
struct ssx3_patch_motion_curve {struct ssx3_patch_motion_knot *knots;size_t count;};
struct ssx3_patch_motion_secondary {
 float defaults[6];uint32_t flags;
 struct ssx3_patch_motion_curve *curves;size_t curve_count;
};
struct ssx3_patch_model_part { int32_t parent;const float *transform;
 struct ssx3_patch_motion_secondary *secondary; };
struct ssx3_patch_model_asset;
struct ssx3_patch_model {
 struct ssx3_patch_model_asset *asset_owner;
 struct ssx3_patch_source_descriptor descriptor;
 const struct ssx3_patch_model_part *parts;
 const struct ssx3_patch_source_group *const *groups;
 float source_2c; /* 1E25B0's authored model upper motion bound. */
 int32_t part_count;size_t part_capacity;
};
struct ssx3_patch_model_request {
 const struct ssx3_patch_source_object *object;
 struct ssx3_patch_binding **bindings;size_t binding_count;
 struct ssx3_grid_texture_attachment *binding_owner;struct ssx3_grid_crowd3d *crowd_owner;
 const float *transform;
 float blend;
 const float (*part_transforms)[16];size_t part_transform_count;
 const float *uv_offset;
 uint32_t flags;
};
/* 1C0460. The actual scene/resource actor admits and owns the model, groups,
 * bindings, transforms and command-bank backing through their real consumers. */
int ssx3_renderer_submit_patch_model(struct ssx3_renderer *,
 struct ssx3_patch_source_world *,const struct ssx3_patch_model_request *);
#endif
