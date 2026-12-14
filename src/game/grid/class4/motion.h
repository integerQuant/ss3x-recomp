#ifndef SSX3_NATIVE_GRID_CLASS4_MOTION_H
#define SSX3_NATIVE_GRID_CLASS4_MOTION_H
#include "scene/patches/model_submit.h"
#include <stdint.h>
/* One real 1E4420/1E43F0 part motion instance. The secondary remains owned
 * by the admitted model for the lifetime of this class-4 actor. */
struct ssx3_grid_class4_motion {
 const struct ssx3_patch_motion_secondary *secondary;
 uint32_t cursor[16];float values[16];
 float local_matrix[16];unsigned local_ready;
};
int ssx3_grid_class4_motion_bind(struct ssx3_grid_class4_motion *,const struct ssx3_patch_motion_secondary *);
int ssx3_grid_class4_motion_sample(struct ssx3_grid_class4_motion *,float time);
/* 1E4870 -> 1DD740: sample the six authored channels and construct the
 * actual local rigid transform, using Source's degree conversion and FSINCOS. */
int ssx3_grid_class4_rigid_pose(const float position[4],const float angles[3],float matrix[16]);
int ssx3_grid_class4_motion_pose(struct ssx3_grid_class4_motion *,float time,float matrix[16]);
/* 1E4710: authored curve derivatives and the original angular-vector stores. */
int ssx3_grid_class4_motion_rates(struct ssx3_grid_class4_motion *,float time,float linear[4],float angular[4]);
/* 1EB960/1EBFF0: the owner supplies the live base pose, actual admitted
 * model, per-part motion state and native model-part destination. */
int ssx3_grid_class4_compose_snapshot(const struct ssx3_patch_model *,struct ssx3_grid_class4_motion *,
 float time,float object_scale,const float base[16],float (*parts)[16],size_t count,const float (*snapshot)[16]);
int ssx3_grid_class4_compose(const struct ssx3_patch_model *,struct ssx3_grid_class4_motion *,
 float time,float object_scale,const float base[16],float (*parts)[16],size_t count);
#endif
