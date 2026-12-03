#include "native_player_script.h"
#include "native_script_program_asset.h"
#include "native_renderer_owner.h"
#include "native_renderer_matrix.h"
#include "native_renderer_numeric.h"
#include "native_player_script_target.h"
#include "native_script_runtime.h"
#include <errno.h>
#include <string.h>

/* 5CB00 creates each authored rotation and 5A550 applies it, in source order. */
static int rotate(float matrix[16],const float axis[4],float angle)
{
 float r[16];if(!ssx3_native_matrix_axis_angle(r,axis,angle))return EDOM;
 ssx3_native_matrix_multiply(matrix,r);return 0;
}
static int rotation_sequence(float matrix[16],const struct ssx3_render_world *w,const float angle[3])
{
 int e=rotate(matrix,w->unit_axes[2],ssx3_native_original_negate_f32(angle[0]));if(e)return e;
 e=rotate(matrix,w->unit_axes[1],angle[1]);if(e)return e;
 return rotate(matrix,w->unit_axes[0],angle[2]);
}
int ssx3_player_script_transform_begin(struct ssx3_player_script *o,const struct ssx3_script_rider_metadata *r)
{
 if(!o||!o->world||!r)return EINVAL;
 const float degrees=0x1.1df46ap-6f;
 memcpy(o->relative_matrix,o->world->identity_matrix,sizeof o->relative_matrix);
 memset(o->rotation,0,sizeof o->rotation);
 o->rotation[0]=ssx3_native_original_mul_f32(r->rotation_degrees[2],degrees);
 o->rotation[1]=ssx3_native_original_mul_f32(r->rotation_degrees[1],degrees);
 o->rotation[2]=ssx3_native_original_mul_f32(r->rotation_degrees[0],degrees);
 memcpy(o->authored_matrix,o->world->identity_matrix,sizeof o->authored_matrix);
 float pos[4]={r->translation[0],r->translation[1],r->translation[2],1.0f};
 ssx3_native_matrix_append_translation(o->authored_matrix,pos);
 const float angle[3]={o->rotation[2],o->rotation[1],o->rotation[0]};
 return rotation_sequence(o->authored_matrix,o->world,angle);
}
/* position and rotation are the actual FA5B0 outputs from the live relative
 * frame owner; that operation must run between begin and finish. */
int ssx3_player_script_transform_finish(struct ssx3_player_script *o,const float position[4],const float rotation[3])
{
 if(!o||!o->world||!position||!rotation)return EINVAL;
 ssx3_native_matrix_append_translation(o->relative_matrix,position);
 int e=rotation_sequence(o->relative_matrix,o->world,rotation);if(e)return e;
 ssx3_native_matrix_multiply(o->relative_matrix,o->authored_matrix);
 o->rotation[0]=ssx3_native_original_add_f32(rotation[2],o->rotation[0]);
 o->rotation[1]=ssx3_native_original_add_f32(rotation[1],o->rotation[1]);
 o->rotation[2]=ssx3_native_original_add_f32(rotation[0],o->rotation[2]);
 return 0;
}
int ssx3_player_script_enter_transform(struct ssx3_player_script *o,struct ssx3_native_script_scope *scope,
 const struct ssx3_player_track_data *paths,const struct ssx3_player_script_markers *markers,
 const struct ssx3_grid_world *grid,struct ssx3_player_world_owner *world,const int32_t *course_id)
{
 if(!o||!scope||!scope->command||!scope->task||!scope->task->program_owner)return EINVAL;
 const struct ssx3_script_rider_metadata *r=&scope->command->rider;
 const struct ssx3_script_program_asset *program=&scope->task->program_owner->asset;
 int e=ssx3_player_script_transform_begin(o,r);if(e)return e;
 const int32_t *roles=scope->task->context&&scope->task->context->descriptor?scope->task->context->descriptor->roles:NULL;
 float position[4],rotation[3];
 e=ssx3_player_script_relative_frame(r->relative_frame,program->relative_frame_mode,course_id,
  o->players,roles,paths,markers,grid,world,position,rotation);if(e)return e;
 e=ssx3_player_script_transform_finish(o,position,rotation);if(e)return e;
 int32_t key;memcpy(&key,&program->source_key,sizeof key);
 return ssx3_player_script_bind_assets(o,key);
}
