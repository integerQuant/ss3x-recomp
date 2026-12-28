#include "gameplay/views/algorithm.h"
#include "gameplay/views/script_shake.h"
#include "gameplay/views/view.h"
#include "scripts/runtime/script_scope.h"
#include "scripts/runtime/script_program_asset.h"
#include "scripts/actions/math.h"
#include "gameplay/views/chase.h"
#include "gameplay/views/mode42.h"
#include "player/animation/pose_math.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/source.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "player/state/channels.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "services/numeric/game_random.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "scripts/player/target.h"
#include "scripts/runtime/script_runtime.h"
#include "gameplay/views/target.h"
#include "gameplay/views/curve.h"
#include "physics/triggers/course_trigger_data.h"
#include "services/process/game_process_context.h"
#include "services/game/game_action_owner.h"
#include "frontend/startup/owner.h"
#include "replay/replay_owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
/* These are actual native virtual methods, installed by each concrete class
 * constructor; callers cannot configure a reset or destructor callback. */
struct algorithm_methods {
 int (*reset)(struct ssx3_game_view_algorithm *,uint32_t);
 int (*reset_player)(struct ssx3_game_view_algorithm *,int32_t,uint32_t);
 int (*close)(struct ssx3_game_view_algorithm *);
 int (*sample)(struct ssx3_game_view_algorithm *,const struct ssx3_render_world *,struct ssx3_game_view_algorithm_sample *);
 int (*frame)(struct ssx3_game_view_algorithm *,uint32_t,int);
 const float *(*projection)(const struct ssx3_game_view_algorithm *);
 const float *(*target)(const struct ssx3_game_view_algorithm *);
};
struct ssx3_game_view_algorithm {const struct algorithm_methods *methods;int32_t selection;};
struct chase_algorithm {struct ssx3_game_view_algorithm base;struct ssx3_game_view_chase chase;};
struct manual_algorithm {
 struct ssx3_game_view_algorithm base;
 float projection[3],position[4],first_angle,second_angle;
};
static int chase_reset(struct ssx3_game_view_algorithm *base,uint32_t tick)
{
 struct chase_algorithm *owner=(struct chase_algorithm *)base;
 int32_t identity=ssx3_game_view_target_identity(&owner->chase.calculation.target);
 return ssx3_game_view_chase_reset(&owner->chase,identity,tick);
}
static int chase_reset_player(struct ssx3_game_view_algorithm *base,int32_t identity,uint32_t tick)
{return ssx3_game_view_chase_reset(&((struct chase_algorithm *)base)->chase,identity,tick);}
static int chase_close(struct ssx3_game_view_algorithm *base)
{return ssx3_game_view_chase_close(&((struct chase_algorithm *)base)->chase);}
static int chase_sample(struct ssx3_game_view_algorithm *base,const struct ssx3_render_world *world,
 struct ssx3_game_view_algorithm_sample *out)
{
 (void)world;const struct ssx3_native_game_camera *c=&((struct chase_algorithm *)base)->chase.camera;
 memcpy(out->position,c->position,sizeof out->position);memcpy(out->orientation,c->orientation,sizeof out->orientation);
 memcpy(out->target,((struct chase_algorithm *)base)->chase.calculation.target_position,sizeof out->target);
 memcpy(out->projection,c->projection,sizeof out->projection);out->blended=0;return 0;
}
static int chase_frame(struct ssx3_game_view_algorithm *base,uint32_t tick,int secondary)
{return ssx3_game_view_chase_frame(&((struct chase_algorithm *)base)->chase,tick,secondary);}
static const float *chase_projection(const struct ssx3_game_view_algorithm *base)
{return ((const struct chase_algorithm *)base)->chase.camera.projection;}
static const float *chase_target(const struct ssx3_game_view_algorithm *base)
{return ((const struct chase_algorithm *)base)->chase.calculation.target_position;}
static const struct algorithm_methods chase_methods={chase_reset,chase_reset_player,chase_close,chase_sample,chase_frame,chase_projection,chase_target};
struct mode42_algorithm {struct ssx3_game_view_algorithm base;struct ssx3_game_view_mode42 mode;};
static int mode42_reset(struct ssx3_game_view_algorithm *v,uint32_t tick)
{struct ssx3_game_view_mode42 *o=&((struct mode42_algorithm *)v)->mode;return ssx3_game_view_mode42_reset(o,ssx3_game_view_target_identity(&o->base.calculation.target),tick);}
static int mode42_reset_player(struct ssx3_game_view_algorithm *v,int32_t id,uint32_t tick)
{return ssx3_game_view_mode42_reset(&((struct mode42_algorithm *)v)->mode,id,tick);}
static int mode42_close(struct ssx3_game_view_algorithm *v)
{return ssx3_game_view_chase_close(&((struct mode42_algorithm *)v)->mode.base);}
static int mode42_sample(struct ssx3_game_view_algorithm *v,const struct ssx3_render_world *w,struct ssx3_game_view_algorithm_sample *out)
{
 (void)w;struct ssx3_game_view_chase *b=&((struct mode42_algorithm *)v)->mode.base;
 memcpy(out->position,b->camera.position,sizeof out->position);memcpy(out->orientation,b->camera.orientation,sizeof out->orientation);
 memcpy(out->target,b->calculation.target_position,sizeof out->target);memcpy(out->projection,b->camera.projection,sizeof out->projection);out->blended=0;return 0;
}
static int mode42_frame(struct ssx3_game_view_algorithm *v,uint32_t tick,int secondary)
{(void)secondary;return ssx3_game_view_mode42_frame(&((struct mode42_algorithm *)v)->mode,tick);}
static const float *mode42_projection(const struct ssx3_game_view_algorithm *v)
{return ((const struct mode42_algorithm *)v)->mode.base.camera.projection;}
static const float *mode42_target(const struct ssx3_game_view_algorithm *v)
{return ((const struct mode42_algorithm *)v)->mode.base.calculation.target_position;}
static const struct algorithm_methods mode42_methods={mode42_reset,mode42_reset_player,mode42_close,mode42_sample,mode42_frame,mode42_projection,mode42_target};
int ssx3_game_view_algorithm_create_mode42(struct ssx3_player *p,struct ssx3_game_view_process *process,const struct ssx3_render_world *world,
 const float refinement[4],const float half[4],struct ssx3_game_view_algorithm **out)
{
 if(!out||*out||!process)return EINVAL;struct mode42_algorithm *owner=calloc(1,sizeof *owner);if(!owner)return ENOMEM;
 int e=ssx3_game_view_chase_construct(&owner->mode.base,p,process,world,refinement,half);if(e){free(owner);return e;}
 owner->base.methods=&mode42_methods;owner->base.selection=0x42;*out=&owner->base;return 0;
}

/* 60160/602F0: the finish orbit has its own direction and phase. */
struct mode44_algorithm {struct ssx3_game_view_algorithm base;struct ssx3_game_view_chase chase;float direction[4];int32_t phase;};
static __m128 mode44_length_squared(__m128 v)
{__m128 q=_mm_mul_ps(v,v);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));return _mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));}
static __m128 mode44_normalize_sqrt(__m128 v)
{__m128 q=_mm_sqrt_ps(mode44_length_squared(v)),r=_mm_rcp_ps(q);return _mm_mul_ps(v,_mm_sub_ps(_mm_add_ps(r,r),_mm_mul_ps(_mm_mul_ps(q,r),r)));}
static int mode44_update(struct mode44_algorithm *o)
{
 struct ssx3_game_view_chase *b=&o->chase;struct ssx3_player *p=b->calculation.target.player;
 if(!p||!p->manager_owner||!p->manager_owner->constructed)return ENODATA;
 struct ssx3_game_view_sample sample;int e=ssx3_game_view_calculate_velocity(&b->calculation,&b->process->finish44.velocity,b->world->zero_vector,b->refinement,b->half,&sample);if(e)return e;
 uint32_t bits=(uint32_t)o->phase+1;int32_t next;memcpy(&next,&bits,4);o->phase=next%1100;
 float f=ssx3_native_original_i32_f32(o->phase);
 f=ssx3_native_original_div_f32(f,1100.0f);
 f=ssx3_native_original_mul_f32(f,0x1.921fb6p+2f);
 float turns=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(f,0x1.45f306p-3f),0.5f));
 float whole=ssx3_native_original_floor_f32(turns);
 f=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_mul_pair_extended(whole,0x1.921fb6p+2f),f));
 float c=ssx3_native_original_cos_f32(f);
 float amplitude=ssx3_native_original_mul_f32(b->process->finish44.orbit_amplitude,0.75f);
 double wave=ssx3_native_pc24_sub_extended(1.0f,c);
 wave=ssx3_native_pc24_subtract_reverse_memory(wave,1.0f);
 float angle=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(wave,amplitude));
 turns=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(angle,0x1.45f306p-3f),0.5f));
 whole=ssx3_native_original_floor_f32(turns);
 angle=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_mul_pair_extended(whole,0x1.921fb6p+2f),angle));
 float q[4],dir[4];e=ssx3_animation_quaternion_from_axis(q,b->world->unit_axes[2],angle);if(e)return e;
 ssx3_animation_rotate_vector(dir,q,o->direction);
 float eye_height=b->process->finish44.eye_height,eye_distance=b->process->finish44.eye_distance;
 if(p->manager_owner->player_count>1){eye_height=ssx3_native_original_add_f32(eye_height,150.0f);eye_distance=ssx3_native_original_add_f32(eye_distance,200.0f);}
 struct ssx3_menu_mesh_scene *scene=p->scene_lifetime?ssx3_menu_scene_lifetime_scene(p->scene_lifetime):p->scene_load.scene;
 int32_t hips=p->load_prefix.binding.hips;
 if(!scene||!scene->bone_transforms||hips<0||(size_t)hips>=scene->pose_count)return ENODATA;
 __m128 target=_mm_add_ps(_mm_loadu_ps(scene->bone_transforms[hips]),_mm_mul_ps(_mm_loadu_ps(b->world->unit_axes[2]),_mm_set1_ps(b->process->finish44.target_height)));
 _mm_storeu_ps(b->calculation.target_position,target);
 __m128 eye=_mm_sub_ps(target,_mm_mul_ps(_mm_loadu_ps(dir),_mm_set1_ps(eye_distance)));
 eye=_mm_add_ps(eye,_mm_mul_ps(_mm_loadu_ps(b->world->unit_axes[2]),_mm_set1_ps(eye_height)));
 _mm_storeu_ps(b->calculation.camera_position,eye);return 0;
}
static int mode44_reset_player(struct ssx3_game_view_algorithm *v,int32_t identity,uint32_t tick)
{
 (void)tick;struct mode44_algorithm *o=(struct mode44_algorithm *)v;struct ssx3_game_view_chase *b=&o->chase;
 if(identity!=ssx3_game_view_target_identity(&b->calculation.target))return 0;
 int e=ssx3_game_view_base_reset_state(b,identity,0.0f);if(e)return e;
 e=mode44_update(o);if(e)return e;
 e=ssx3_game_view_commit_unaligned_pose(&b->pose,&b->position,&b->camera,b->world);if(e)return e;
 ssx3_game_view_base_reset_heading(b,100.0f,100.0f);return mode44_update(o);
}
static int mode44_reset(struct ssx3_game_view_algorithm *v,uint32_t tick)
{struct mode44_algorithm *o=(struct mode44_algorithm *)v;return mode44_reset_player(v,ssx3_game_view_target_identity(&o->chase.calculation.target),tick);}
static int mode44_close(struct ssx3_game_view_algorithm *v)
{return ssx3_game_view_chase_close(&((struct mode44_algorithm *)v)->chase);}
static int mode44_sample(struct ssx3_game_view_algorithm *v,const struct ssx3_render_world *w,struct ssx3_game_view_algorithm_sample *out)
{(void)w;struct ssx3_game_view_chase *b=&((struct mode44_algorithm *)v)->chase;
 memcpy(out->position,b->camera.position,sizeof out->position);memcpy(out->orientation,b->camera.orientation,sizeof out->orientation);
 memcpy(out->target,b->calculation.target_position,sizeof out->target);memcpy(out->projection,b->camera.projection,sizeof out->projection);out->blended=0;return 0;}
static int mode44_frame(struct ssx3_game_view_algorithm *v,uint32_t tick,int secondary)
{(void)secondary;struct mode44_algorithm *o=(struct mode44_algorithm *)v;struct ssx3_game_view_chase *b=&o->chase;int e;
 if(b->position.fallback_applied){e=mode44_reset(v,tick);if(e)return e;}
 e=mode44_update(o);if(e)return e;return ssx3_game_view_commit_unaligned_pose(&b->pose,&b->position,&b->camera,b->world);}
static const float *mode44_projection(const struct ssx3_game_view_algorithm *v)
{return ((const struct mode44_algorithm *)v)->chase.camera.projection;}
static const float *mode44_target(const struct ssx3_game_view_algorithm *v)
{return ((const struct mode44_algorithm *)v)->chase.calculation.target_position;}
static const struct algorithm_methods mode44_methods={mode44_reset,mode44_reset_player,mode44_close,mode44_sample,mode44_frame,mode44_projection,mode44_target};
int ssx3_game_view_algorithm_create_mode44(struct ssx3_player *p,struct ssx3_game_view_process *process,const struct ssx3_render_world *world,
 const float refinement[4],const float half[4],struct ssx3_game_view_algorithm **out)
{
 if(!out||*out||!process)return EINVAL;struct mode44_algorithm *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 int e=ssx3_game_view_chase_construct(&o->chase,p,process,world,refinement,half);if(e){free(o);return e;}
 __m128 v=_mm_loadu_ps(ssx3_game_view_target_velocity(&o->chase.calculation.target));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(mode44_length_squared(v)));
 if(ssx3_native_original_compare_f32(speed,1.0f)==SSX3_NUM_GREATER){
  __m128 q=mode44_length_squared(v),r=_mm_rsqrt_ps(q);
  v=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(refinement),_mm_mul_ps(_mm_mul_ps(q,r),r)),r),_mm_loadu_ps(half)),v);
 }else v=_mm_loadu_ps(ssx3_game_view_target_direction(&o->chase.calculation.target));
 _mm_storeu_ps(o->direction,v);o->direction[2]=0.0f;v=_mm_loadu_ps(o->direction);
 float length=_mm_cvtss_f32(_mm_sqrt_ps(mode44_length_squared(v)));
 if(ssx3_native_original_compare_f32(length,0.01f)==SSX3_NUM_GREATER)_mm_storeu_ps(o->direction,mode44_normalize_sqrt(v));
 else memcpy(o->direction,world->unit_axes[0],sizeof o->direction);
 o->base.methods=&mode44_methods;o->base.selection=0x44;*out=&o->base;return 0;
}

/* Both concrete vtables inherit these exact empty methods (5CD00/5CDD0).
 * 5C900's input virtual is also empty; Manual pose production is5CF10. */
static int manual_reset(struct ssx3_game_view_algorithm *base,uint32_t tick)
{(void)base;(void)tick;return 0;}
static int manual_reset_player(struct ssx3_game_view_algorithm *base,int32_t identity,uint32_t tick)
{(void)identity;return manual_reset(base,tick);}
static int manual_close(struct ssx3_game_view_algorithm *base)
{(void)base;return 0;}
static int manual_sample(struct ssx3_game_view_algorithm *base,const struct ssx3_render_world *w,
 struct ssx3_game_view_algorithm_sample *out)
{
 struct manual_algorithm *o=(struct manual_algorithm *)base;float matrix[16];
 memcpy(matrix,w->identity_matrix,sizeof matrix);ssx3_native_matrix_append_translation(matrix,o->position);
 /*5CF10 rotates Y by NEG(+30), then Z by POS(+34). Do not substitute
  * Chase's yaw/pitch signs or its final quaternion conjugation. */
 if(!ssx3_native_matrix_rotate_axis(matrix,w->unit_axes[1],ssx3_native_original_negate_f32(o->first_angle),w->homogeneous_origin)||
    !ssx3_native_matrix_rotate_axis(matrix,w->unit_axes[2],o->second_angle,w->homogeneous_origin))return EDOM;
 memcpy(out->position,matrix+12,sizeof out->position);ssx3_game_view_matrix_orientation(out->orientation,matrix);
 memcpy(out->projection,o->projection,sizeof out->projection);out->blended=0;return 0;
}
static int manual_frame(struct ssx3_game_view_algorithm *base,uint32_t tick,int secondary)
{(void)base;(void)tick;(void)secondary;return 0;}
static const float *manual_projection(const struct ssx3_game_view_algorithm *base)
{return ((const struct manual_algorithm *)base)->projection;}
static const struct algorithm_methods manual_methods={manual_reset,manual_reset_player,manual_close,manual_sample,manual_frame,manual_projection,NULL};
int ssx3_game_view_algorithm_create_manual(const float origin[4],int editor,
 struct ssx3_game_view_algorithm **out)
{
 if(!out||*out||!origin)return EINVAL;
 struct manual_algorithm *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->base.methods=&manual_methods;o->base.selection=editor?0x50:0x51;
 o->projection[0]=0x1.921fb6p-1f;o->projection[1]=10.0f;o->projection[2]=30000.0f;
 memcpy(o->position,origin,sizeof o->position);o->first_angle=o->second_angle=0.0f;
 *out=&o->base;return 0;
}
/* 689E0 / 674E0 / 676E0. The Script object and its attached handler/scope
 * are borrowed until 68D10 has removed this owned algorithm. */
struct script_class0_algorithm {
 struct ssx3_game_view_algorithm base;
 struct ssx3_game_view_script_object *object;
 const struct ssx3_native_script_task *task;
 float projection[3],eye[4],target[4],roll,yaw,pitch;
 struct ssx3_game_view_script_shake shake;
 struct ssx3_game_view_target player;
};
static const struct algorithm_methods script_methods,script_class1_methods,script_class2_methods,script_class3_methods;
struct ssx3_game_view_script_shake *ssx3_game_view_algorithm_script_shake(struct ssx3_game_view_algorithm *base)
{
 if(!base||(base->methods!=&script_methods&&base->methods!=&script_class1_methods&&base->methods!=&script_class2_methods&&base->methods!=&script_class3_methods))return NULL;
 struct script_class0_algorithm *o=(struct script_class0_algorithm *)base;
 if(o->task&&o->task->retiring)return NULL;
 return &o->shake;
}
/* 5C910/5D240/5D330: this is owned by each Script algorithm, not
 * the Chase shake. The two translation axes draw before the roll axis. */
static float script_random_signed(struct ssx3_game_random *r)
{
 uint32_t bits=(ssx3_game_random_next(r)&0x7fffffu)|0x3f800000u;float value;memcpy(&value,&bits,4);
 double fraction=ssx3_native_pc24_sub_extended(value,1.0f);
 double centered=ssx3_native_pc24_sub_memory_extended(fraction,0.5f);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(centered,centered));
}
/* FUCOMPP signals for an SNaN load but not a quiet NaN. Keep the raw
 * strength for Source's MOV stores; the load supplies FLD's exception flags. */
static int script_nonzero(float x)
{
 uint32_t bits;memcpy(&bits,&x,sizeof bits);
 (void)ssx3_native_pc24_load_extended(x);
 return (bits&0x7fffffffu)!=0;
}
void ssx3_game_view_script_shake_construct(struct ssx3_game_view_script_shake *s)
{
 memset(s,0,sizeof *s);
 s->position_period=s->rotation_period=0.05f;
 s->position_elapsed=s->rotation_elapsed=1.05f;
}
void ssx3_game_view_script_shake_position(struct ssx3_game_view_script_shake *s,struct ssx3_game_random *random,float position)
{
 s->position_strength=position;
 if(script_nonzero(position)){
  if(ssx3_native_original_compare_f32(s->position_elapsed,s->position_period)==SSX3_NUM_GREATER){
   s->previous[0]=s->current[0];s->previous[1]=s->current[1];
   s->current[0]=script_random_signed(random);s->current[1]=script_random_signed(random);s->position_elapsed=0.0f;
  }else s->position_elapsed=ssx3_native_original_add_f32(s->position_elapsed,0x1.111112p-6f);
 }else{
  s->previous[0]=s->previous[1]=s->current[0]=s->current[1]=s->position_elapsed=0.0f;
 }
}
void ssx3_game_view_script_shake_rotation(struct ssx3_game_view_script_shake *s,struct ssx3_game_random *random,float rotation)
{
 s->rotation_strength=rotation;
 if(script_nonzero(rotation)){
  if(ssx3_native_original_compare_f32(s->rotation_elapsed,s->rotation_period)==SSX3_NUM_GREATER){
   s->previous[2]=s->current[2];
   enum ssx3_numeric_order c=ssx3_native_original_compare_f32(
    ssx3_native_original_sub_f32(s->previous[2],s->current[2]),0.5f);
   if(c!=SSX3_NUM_UNORDERED){
    do{s->current[2]=script_random_signed(random);
     float d=ssx3_native_original_sub_f32(s->previous[2],s->current[2]);
     uint32_t bits;memcpy(&bits,&d,4);bits&=0x7fffffffu;memcpy(&d,&bits,4);
     c=ssx3_native_original_compare_f32(d,0.5f);
    }while(c==SSX3_NUM_LESS);
   }
   s->rotation_elapsed=0.0f;
  }else s->rotation_elapsed=ssx3_native_original_add_f32(s->rotation_elapsed,0x1.111112p-6f);
 }else{s->previous[2]=s->current[2]=s->rotation_elapsed=0.0f;}
}
static int script_shake_frame(struct script_class0_algorithm *o,float position,float rotation)
{
 if(!o->object->view||!o->object->view->game||!o->object->view->game->world||!o->object->view->game->world->render)return ENODATA;
 struct ssx3_game_random *random=&o->object->view->game->world->render->random;
 struct ssx3_game_view_script_shake *shake=ssx3_game_view_algorithm_script_shake(&o->base);if(!shake)return EBUSY;
 ssx3_game_view_script_shake_position(shake,random,position);
 ssx3_game_view_script_shake_rotation(shake,random,rotation);
 return 0;
}
void ssx3_game_view_script_shake_translation(const struct ssx3_game_view_script_shake *s,const struct ssx3_render_world *w,float yaw,float pitch,float movement[4])
{
 memcpy(movement,w->zero_vector,4*sizeof(float));
 if(script_nonzero(s->position_strength)){
  float sp=ssx3_native_original_sin_f32(pitch);
  float cp=ssx3_native_original_cos_f32(pitch);
  float sy=ssx3_native_original_sin_f32(yaw);
  float cp2=ssx3_native_original_cos_f32(pitch);
  float cy=ssx3_native_original_cos_f32(yaw);
  float direction[4]={ssx3_native_original_mul_f32(cy,cp2),ssx3_native_original_mul_f32(sy,cp),ssx3_native_original_negate_f32(sp),0.0f};
  cy=ssx3_native_original_cos_f32(yaw);sy=ssx3_native_original_sin_f32(yaw);
  float side[4]={sy,ssx3_native_original_negate_f32(cy),0.0f,0.0f};
  double ratio_extended=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(s->position_elapsed),s->position_period);
  __m128 a=_mm_loadu_ps(direction),b=_mm_loadu_ps(side);
  __m128 shuffled=_mm_shuffle_ps(b,b,0xc9);
  __m128 product=_mm_mul_ps(a,shuffled);
  __m128 cross=_mm_sub_ps(_mm_shuffle_ps(product,product,0xc9),
   _mm_mul_ps(shuffled,_mm_shuffle_ps(a,a,0xd2)));
  float ratio=ssx3_native_pc24_store_extended(ratio_extended);
  float x=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(s->current[0],s->previous[0]),ratio));
  float y=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(s->current[1],s->previous[1]),ratio));
  float scale=ssx3_native_original_mul_f32(s->position_strength,10.0f);
  _mm_storeu_ps(movement,_mm_mul_ps(_mm_add_ps(_mm_mul_ps(b,_mm_set1_ps(x)),_mm_mul_ps(cross,_mm_set1_ps(y))),_mm_set1_ps(scale)));
 }
}
float ssx3_game_view_script_shake_roll(const struct ssx3_game_view_script_shake *s)
{
 if(script_nonzero(s->rotation_strength)){
  double r=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(s->rotation_elapsed),s->rotation_period);
  r=ssx3_native_pc24_mul_registers(r,ssx3_native_pc24_sub_extended(s->current[2],s->previous[2]));
  double scale=ssx3_native_pc24_mul_pair_extended(s->rotation_strength,0x1.921fb6p+1f);
  scale=ssx3_native_pc24_divide_memory(scale,400.0f);
  return ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_registers(r,scale));
 }
 return 0.0f;
}
static void script_transform(float out[4],const float m[16],const float v[4])
{
 __m128 a=_mm_mul_ps(_mm_loadu_ps(m),_mm_set1_ps(v[0]));
 __m128 b=_mm_mul_ps(_mm_loadu_ps(m+4),_mm_set1_ps(v[1]));
 __m128 c=_mm_mul_ps(_mm_loadu_ps(m+8),_mm_set1_ps(v[2]));
 __m128 d=_mm_mul_ps(_mm_loadu_ps(m+12),_mm_set1_ps(v[3]));
 _mm_storeu_ps(out,_mm_add_ps(d,_mm_add_ps(c,_mm_add_ps(b,a))));
}
static int script_camera_values(const struct ssx3_native_script_scope *scope,struct ssx3_native_script_value_view *values,size_t count)
{
 int e=ssx3_native_script_scope_read_values(scope,values,count);if(e)return e;
 for(size_t i=0;i<count;i++)if(values[i].kind){
  if(values[i].kind>3)return ENOTSUP;
  uint32_t bits=values[i].current.count;memcpy(&values[i].current.scalar,&bits,sizeof bits);
 }
 return 0;
}
static int script_frame(struct ssx3_game_view_algorithm *base,uint32_t tick,int secondary)
{
 (void)tick;(void)secondary;
 struct script_class0_algorithm *o=(struct script_class0_algorithm *)base;
 struct ssx3_game_view_script_object *object=o->object;
 if(o->task&&o->task->retiring)return EBUSY;
 if(!object->handler||!object->handler->scope)return EINVAL;
 const struct ssx3_native_script_scope *scope=object->handler->scope;
 const struct ssx3_script_program_command *command=scope->command;
 if(!command||command->observer_key!=0||command->metadata_bytes<8||!command->encoded_metadata)return ENOTSUP;
 struct ssx3_native_script_value_view v[10];
 int e=script_camera_values(scope,v,10);if(e)return e;
 memcpy(o->projection+1,command->encoded_metadata,2*sizeof(float));
 o->projection[0]=ssx3_native_original_mul_f32(v[7].current.scalar,0x1.1df46ap-6f);
 float eye[4]={v[0].current.scalar,v[1].current.scalar,v[2].current.scalar,1.0f};
 float target[4]={v[3].current.scalar,v[4].current.scalar,v[5].current.scalar,1.0f};
 script_transform(o->eye,object->relative_matrix,eye);
 o->roll=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_mul_pair_extended(v[6].current.scalar,0x1.1df46ap-6f),object->rotation[0]));
 script_transform(o->target,object->relative_matrix,target);
 float delta[4];_mm_storeu_ps(delta,_mm_sub_ps(_mm_loadu_ps(o->target),_mm_loadu_ps(o->eye)));
 o->yaw=ssx3_action_atan2(delta[1],delta[0]);
 double sum=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(delta[1],delta[1]),
  ssx3_native_pc24_mul_pair_extended(delta[0],delta[0]));
 float squared=ssx3_native_pc24_store_extended(sum);
 float horizontal=ssx3_native_original_sqrt_f32(squared);
 o->pitch=ssx3_action_atan2(delta[2],horizontal);
 return script_shake_frame(o,v[8].current.scalar,v[9].current.scalar);
}
/* 68A60 / 677F0 / 679E0: authored target, distance and angles.
 * The target is transformed by F4C00's relative frame; the distance vector
 * uses the separately accumulated Euler angles, as in Source. */
static int script_class1_frame(struct ssx3_game_view_algorithm *base,uint32_t tick,int secondary)
{
 (void)tick;(void)secondary;
 struct script_class0_algorithm *o=(struct script_class0_algorithm *)base;
 struct ssx3_game_view_script_object *object=o->object;
 if(o->task&&o->task->retiring)return EBUSY;
 const struct ssx3_native_script_scope *scope=object->handler?object->handler->scope:NULL;
 if(!scope)return EINVAL;
 const struct ssx3_script_program_command *command=scope->command;
 if(!command||command->observer_key!=1||command->metadata_bytes<8||!command->encoded_metadata)return ENOTSUP;
 struct ssx3_native_script_value_view v[10];
 int e=script_camera_values(scope,v,10);if(e)return e;
 memcpy(o->projection+1,command->encoded_metadata,2*sizeof(float));
 o->projection[0]=ssx3_native_original_mul_f32(v[7].current.scalar,0x1.1df46ap-6f);
 o->yaw=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_mul_pair_extended(v[5].current.scalar,0x1.1df46ap-6f),object->rotation[2]));
 o->pitch=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_mul_pair_extended(v[4].current.scalar,0x1.1df46ap-6f),object->rotation[1]));
 o->roll=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_mul_pair_extended(v[6].current.scalar,0x1.1df46ap-6f),object->rotation[0]));
 float target[4]={v[0].current.scalar,v[1].current.scalar,v[2].current.scalar,1.0f};
 script_transform(o->target,object->relative_matrix,target);
 float cy,sy,cp,sp;
 if(!ssx3_native_original_sincos_f32(o->yaw,&cy,&sy)||
    !ssx3_native_original_sincos_f32(o->pitch,&cp,&sp))return EDOM;
 float direction[4]={ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(cp,cy)),
  ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(cp,sy)),sp,0.0f};
 _mm_storeu_ps(o->eye,_mm_sub_ps(_mm_loadu_ps(o->target),
  _mm_mul_ps(_mm_loadu_ps(direction),_mm_set1_ps(v[3].current.scalar))));
 return script_shake_frame(o,v[8].current.scalar,v[9].current.scalar);
}
static int script_class1_reset(struct ssx3_game_view_algorithm *base,uint32_t tick)
{return script_class1_frame(base,tick,0);}
static int script_class1_reset_player(struct ssx3_game_view_algorithm *base,int32_t identity,uint32_t tick)
{(void)identity;return script_class1_frame(base,tick,0);}
/* 67AF0 resolves the role every frame; retain the currently resolved Player
 * across the camera's lifetime and switch that loan if the descriptor changes. */
static int script_class2_frame(struct ssx3_game_view_algorithm *base,uint32_t tick,int secondary)
{
 (void)tick;(void)secondary;
 struct script_class0_algorithm *o=(struct script_class0_algorithm *)base;
 struct ssx3_game_view_script_object *object=o->object;
 if(o->task&&o->task->retiring)return EBUSY;
 const struct ssx3_native_script_scope *scope=object->handler?object->handler->scope:NULL;
 if(!scope||!scope->command||!scope->task||!scope->task->context||!scope->task->context->descriptor)return ENODATA;
 const struct ssx3_script_program_command *command=scope->command;
 if(command->observer_key!=2||!command->encoded_metadata||command->metadata_bytes<35)return ENOTSUP;
 struct ssx3_player_manager *manager=object->view->game->players;
 if(!manager)return ENODATA;
 int8_t selector;memcpy(&selector,command->encoded_metadata+34,1);
 struct ssx3_player *player=NULL;
 int e=ssx3_player_script_target(manager,scope->task->context->descriptor->roles,selector,&player);if(e)return e;
 if(!player)player=manager->humans[0];
 if(!player)return ENODATA;
 if(o->player.player!=player){
  struct ssx3_game_view_target incoming={0};e=ssx3_game_view_target_bind(&incoming,player);if(e)return e;
  e=ssx3_game_view_target_close(&o->player);if(e){ssx3_game_view_target_close(&incoming);return e;}
  o->player=incoming;
 }
 /* Read the current actor-owned Scene, never a cached replacement. The Player
  * loan blocks normal actor/Scene retirement while this algorithm is live. */
 struct ssx3_menu_scene_lifetime *scene_loan=player->scene_lifetime;
 if(!scene_loan||!ssx3_menu_scene_lifetime_retain(scene_loan))return ENODATA;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(scene_loan);
 if(!scene){ssx3_menu_scene_lifetime_release(&scene_loan);return ENODATA;}
 float scale[2];memcpy(scale,scene->scale,sizeof scale);
 ssx3_menu_scene_lifetime_release(&scene_loan);
 struct ssx3_native_script_value_view v[9];e=script_camera_values(scope,v,9);if(e)return e;
 memcpy(o->projection+1,command->encoded_metadata,2*sizeof(float));
 o->projection[0]=ssx3_native_original_mul_f32(v[6].current.scalar,0x1.1df46ap-6f);
 o->roll=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_mul_pair_extended(v[5].current.scalar,0x1.1df46ap-6f),object->rotation[0]));
 float eye[4]={v[0].current.scalar,v[1].current.scalar,v[2].current.scalar,o->eye[3]};
 script_transform(o->eye,object->relative_matrix,eye);
 float up=ssx3_native_original_mul_f32(scale[0],v[4].current.scalar);
 float forward=ssx3_native_original_mul_f32(scale[1],v[3].current.scalar);
 __m128 target=_mm_add_ps(_mm_loadu_ps(player->motion.position),_mm_mul_ps(_mm_loadu_ps(player->transform+4),_mm_set1_ps(forward)));
 target=_mm_add_ps(target,_mm_mul_ps(_mm_loadu_ps(player->transform+8),_mm_set1_ps(up)));
 _mm_storeu_ps(o->target,target);
 float delta[4];_mm_storeu_ps(delta,_mm_sub_ps(target,_mm_loadu_ps(o->eye)));
 o->yaw=ssx3_action_atan2(delta[1],delta[0]);
 float squared=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(
  ssx3_native_pc24_mul_pair_extended(delta[1],delta[1]),ssx3_native_pc24_mul_pair_extended(delta[0],delta[0])));
 o->pitch=ssx3_action_atan2(delta[2],ssx3_native_original_sqrt_f32(squared));
 return script_shake_frame(o,v[7].current.scalar,v[8].current.scalar);
}
static int script_class2_reset(struct ssx3_game_view_algorithm *base,uint32_t tick)
{return script_class2_frame(base,tick,0);}
static int script_class3_update(struct ssx3_game_view_algorithm *base,int reset)
{
 struct script_class0_algorithm *o=(struct script_class0_algorithm *)base;
 if(o->task&&o->task->retiring)return EBUSY;
 struct ssx3_game_view_script_object *object=o->object;
 const struct ssx3_native_script_scope *scope=object&&object->handler?object->handler->scope:NULL;
 if(!scope||!scope->command||!scope->task||!scope->task->context||!scope->task->context->descriptor)return ENODATA;
 const struct ssx3_script_program_command *command=scope->command;
 if(command->observer_key!=3||!command->encoded_metadata||command->metadata_bytes<31)return ENOTSUP;
 struct ssx3_player_manager *manager=object->view->game->players;if(!manager)return ENODATA;
 int8_t selector;memcpy(&selector,command->encoded_metadata+29,1);struct ssx3_player *player=NULL;
 int e=ssx3_player_script_target(manager,scope->task->context->descriptor->roles,selector,&player);if(e)return e;
 if(!player)player=manager->humans[0];if(!player)return ENODATA;
 if(o->player.player!=player){struct ssx3_game_view_target incoming={0};e=ssx3_game_view_target_bind(&incoming,player);if(e)return e;
  e=ssx3_game_view_target_close(&o->player);if(e){ssx3_game_view_target_close(&incoming);return e;}o->player=incoming;}
 struct ssx3_menu_scene_lifetime *scene_loan=player->scene_lifetime;
 if(!scene_loan||!ssx3_menu_scene_lifetime_retain(scene_loan))return ENODATA;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(scene_loan);if(!scene){ssx3_menu_scene_lifetime_release(&scene_loan);return ENODATA;}
 float scale[2];memcpy(scale,scene->scale,sizeof scale);ssx3_menu_scene_lifetime_release(&scene_loan);
 struct ssx3_native_script_value_view v[9];e=script_camera_values(scope,v,9);if(e)return e;
 const unsigned char *metadata=command->encoded_metadata;memcpy(o->projection+1,metadata,8);
 o->projection[0]=ssx3_native_original_mul_f32(v[6].current.scalar,0x1.1df46ap-6f);
 o->roll=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_mul_pair_extended(v[5].current.scalar,0x1.1df46ap-6f),object->rotation[0]));
 float pitch,yaw;
 if(!metadata[30]){const float *forward=player->transform+4;
  float squared=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(
   ssx3_native_pc24_mul_pair_extended(forward[1],forward[1]),ssx3_native_pc24_mul_pair_extended(forward[0],forward[0])));
  float direction_pitch=ssx3_action_atan2(forward[2],ssx3_native_original_sqrt_f32(squared));
  pitch=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(
   ssx3_native_pc24_mul_pair_extended(v[3].current.scalar,0x1.1df46ap-6f),direction_pitch));
  float direction_yaw=ssx3_action_atan2(forward[1],forward[0]);
  yaw=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(
   ssx3_native_pc24_mul_pair_extended(v[4].current.scalar,0x1.1df46ap-6f),direction_yaw));
 }else {pitch=ssx3_native_original_mul_f32(v[3].current.scalar,0x1.1df46ap-6f);yaw=ssx3_native_original_mul_f32(v[4].current.scalar,0x1.1df46ap-6f);}
 pitch=ssx3_native_original_add_f32(pitch,object->rotation[1]);yaw=ssx3_native_original_add_f32(yaw,object->rotation[2]);
 float up=ssx3_native_original_mul_f32(scale[0],v[1].current.scalar),forward=ssx3_native_original_mul_f32(scale[1],v[0].current.scalar);
 __m128 target=_mm_add_ps(_mm_loadu_ps(player->motion.position),_mm_mul_ps(_mm_loadu_ps(player->transform+4),_mm_set1_ps(forward)));
 target=_mm_add_ps(target,_mm_mul_ps(_mm_loadu_ps(player->transform+8),_mm_set1_ps(up)));_mm_storeu_ps(o->target,target);
 float cy,sy,cp,sp;if(!ssx3_native_original_sincos_f32(yaw,&cy,&sy)||!ssx3_native_original_sincos_f32(pitch,&cp,&sp))return EDOM;
 float direction[4]={ssx3_native_original_mul_f32(cp,cy),ssx3_native_original_mul_f32(cp,sy),ssx3_native_original_negate_f32(sp),0.0f};
 __m128 desired=_mm_sub_ps(target,_mm_mul_ps(_mm_loadu_ps(direction),_mm_set1_ps(v[2].current.scalar)));
 if(reset)_mm_storeu_ps(o->eye,desired);
 else {float blend,maximum;memcpy(&blend,metadata+20,4);memcpy(&maximum,metadata+24,4);
  __m128 old=_mm_loadu_ps(o->eye);__m128 next=_mm_add_ps(_mm_mul_ps(desired,_mm_set1_ps(blend)),_mm_mul_ps(old,_mm_set1_ps(ssx3_native_original_sub_f32(1.0f,blend))));
  float position[4];_mm_storeu_ps(position,next);position[3]=1.0f;next=_mm_loadu_ps(position);
  __m128 delta=_mm_sub_ps(next,old),square=mode44_length_squared(delta);float distance=_mm_cvtss_f32(_mm_sqrt_ps(square));
  float speed=ssx3_native_original_div_f32(distance,0x1.111112p-6f);
  if(ssx3_native_original_compare_f32(speed,maximum)==SSX3_NUM_GREATER){struct ssx3_render_world *world=object->view->game->world->render;if(!world)return ENODATA;
   __m128 inverse=_mm_rsqrt_ps(square);__m128 unit=_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(world->normalization_refinement),_mm_mul_ps(_mm_mul_ps(square,inverse),inverse)),inverse),_mm_loadu_ps(world->normalization_half));
   unit=_mm_mul_ps(unit,delta);next=_mm_add_ps(old,_mm_mul_ps(unit,_mm_set1_ps(ssx3_native_original_mul_f32(maximum,0x1.111112p-6f))));
   _mm_storeu_ps(position,next);position[3]=1.0f;next=_mm_loadu_ps(position);}
  _mm_storeu_ps(o->eye,next);float toward[4];_mm_storeu_ps(toward,_mm_sub_ps(target,next));o->yaw=ssx3_action_atan2(toward[1],toward[0]);
  float squared=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(toward[1],toward[1]),ssx3_native_pc24_mul_pair_extended(toward[0],toward[0])));
  o->pitch=ssx3_action_atan2(toward[2],ssx3_native_original_sqrt_f32(squared));
 }
 return script_shake_frame(o,v[7].current.scalar,v[8].current.scalar);
}
static int script_class3_frame(struct ssx3_game_view_algorithm *base,uint32_t tick,int secondary)
{(void)tick;(void)secondary;return script_class3_update(base,0);}
static int script_class3_reset(struct ssx3_game_view_algorithm *base,uint32_t tick)
{(void)tick;return script_class3_update(base,1);}
static int script_class3_reset_player(struct ssx3_game_view_algorithm *base,int32_t identity,uint32_t tick)
{(void)identity;(void)tick;return script_class3_update(base,1);}
static int script_class2_reset_player(struct ssx3_game_view_algorithm *base,int32_t identity,uint32_t tick)
{(void)identity;return script_class2_frame(base,tick,0);}
static int script_class2_close(struct ssx3_game_view_algorithm *base)
{return ssx3_game_view_target_close(&((struct script_class0_algorithm *)base)->player);}
static int script_reset(struct ssx3_game_view_algorithm *base,uint32_t tick)
{return script_frame(base,tick,0);}
static int script_reset_player(struct ssx3_game_view_algorithm *base,int32_t identity,uint32_t tick)
{(void)identity;return script_frame(base,tick,0);}
static int script_close(struct ssx3_game_view_algorithm *base)
{(void)base;return 0;}
static int script_sample(struct ssx3_game_view_algorithm *base,const struct ssx3_render_world *w,
 struct ssx3_game_view_algorithm_sample *out)
{
 struct script_class0_algorithm *o=(struct script_class0_algorithm *)base;
 if(o->task&&o->task->retiring)return EBUSY;
 struct ssx3_game_view_script_shake *shake=ssx3_game_view_algorithm_script_shake(base);if(!shake)return EBUSY;
 float matrix[16],rotation[16],movement[4];
 ssx3_game_view_script_shake_translation(shake,w,o->yaw,o->pitch,movement);
 memcpy(matrix,w->identity_matrix,sizeof matrix);
 float eye[4];_mm_storeu_ps(eye,_mm_add_ps(_mm_loadu_ps(o->eye),_mm_loadu_ps(movement)));
 ssx3_native_matrix_append_translation(matrix,eye);
 float roll=ssx3_game_view_script_shake_roll(shake);
 const float angles[3]={ssx3_native_original_add_f32(o->roll,roll),ssx3_native_original_negate_f32(o->pitch),o->yaw};
 for(unsigned i=0;i<3;i++){
  if(!ssx3_native_matrix_axis_angle(rotation,w->unit_axes[i],angles[i]))return EDOM;
  ssx3_native_matrix_multiply(matrix,rotation);
 }
 memcpy(out->position,matrix+12,sizeof out->position);
 ssx3_game_view_matrix_orientation(out->orientation,matrix);
 memcpy(out->target,o->target,sizeof out->target);memcpy(out->projection,o->projection,sizeof out->projection);
 out->blended=0;return 0;
}
static const float *script_projection(const struct ssx3_game_view_algorithm *base)
{return ((const struct script_class0_algorithm *)base)->projection;}
static const float *script_target(const struct ssx3_game_view_algorithm *base)
{return ((const struct script_class0_algorithm *)base)->target;}
static const struct algorithm_methods script_methods={script_reset,script_reset_player,script_close,script_sample,script_frame,script_projection,script_target};
static const struct algorithm_methods script_class1_methods={script_class1_reset,script_class1_reset_player,script_close,script_sample,script_class1_frame,script_projection,script_target};
static const struct algorithm_methods script_class2_methods={script_class2_reset,script_class2_reset_player,script_class2_close,script_sample,script_class2_frame,script_projection,script_target};
static const struct algorithm_methods script_class3_methods={script_class3_reset,script_class3_reset_player,script_class2_close,script_sample,script_class3_frame,script_projection,script_target};
int ssx3_game_view_algorithm_create_script_class0(struct ssx3_game_view_script_object *object,
 const struct ssx3_render_world *world,struct ssx3_game_view_algorithm **out)
{
 if(!object||!world||!out||*out||!object->handler||!object->handler->scope)return EINVAL;
 const struct ssx3_script_program_command *command=object->handler->scope->command;
 if(!command||command->observer_key!=0)return ENOTSUP;
 struct script_class0_algorithm *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->base.methods=&script_methods;o->base.selection=0x56;o->object=object;o->task=object->handler->scope->task;
 o->projection[0]=0x1.921fb6p-1f;o->projection[1]=10.0f;o->projection[2]=30000.0f;
 ssx3_game_view_script_shake_construct(&o->shake);
 memcpy(o->eye,world->homogeneous_origin,sizeof o->eye);memcpy(o->target,world->homogeneous_origin,sizeof o->target);
 *out=&o->base;return 0;
}
int ssx3_game_view_algorithm_create_script_class1(struct ssx3_game_view_script_object *object,
 const struct ssx3_render_world *world,struct ssx3_game_view_algorithm **out)
{
 if(!object||!world||!out||*out||!object->handler||!object->handler->scope)return EINVAL;
 const struct ssx3_script_program_command *command=object->handler->scope->command;
 if(!command||command->observer_key!=1)return ENOTSUP;
 struct script_class0_algorithm *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->base.methods=&script_class1_methods;o->base.selection=0x57;o->object=object;o->task=object->handler->scope->task;
 o->projection[0]=0x1.921fb6p-1f;o->projection[1]=10.0f;o->projection[2]=30000.0f;
 ssx3_game_view_script_shake_construct(&o->shake);
 memcpy(o->eye,world->homogeneous_origin,sizeof o->eye);memcpy(o->target,world->homogeneous_origin,sizeof o->target);
 *out=&o->base;return 0;
}
int ssx3_game_view_algorithm_create_script_class2(struct ssx3_game_view_script_object *object,
 const struct ssx3_render_world *world,struct ssx3_game_view_algorithm **out)
{
 if(!object||!world||!out||*out||!object->handler||!object->handler->scope)return EINVAL;
 const struct ssx3_script_program_command *command=object->handler->scope->command;
 if(!command||command->observer_key!=2)return ENOTSUP;
 struct script_class0_algorithm *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->base.methods=&script_class2_methods;o->base.selection=0x58;o->object=object;o->task=object->handler->scope->task;
 o->projection[0]=0x1.921fb6p-1f;o->projection[1]=10.0f;o->projection[2]=30000.0f;
 ssx3_game_view_script_shake_construct(&o->shake);
 memcpy(o->eye,world->homogeneous_origin,sizeof o->eye);memcpy(o->target,world->homogeneous_origin,sizeof o->target);
 *out=&o->base;return 0;
}
int ssx3_game_view_algorithm_create_script_class3(struct ssx3_game_view_script_object *object,
 const struct ssx3_render_world *world,struct ssx3_game_view_algorithm **out)
{
 if(!object||!world||!out||*out||!object->handler||!object->handler->scope)return EINVAL;
 const struct ssx3_script_program_command *command=object->handler->scope->command;
 if(!command||command->observer_key!=3)return ENOTSUP;
 struct script_class0_algorithm *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->base.methods=&script_class3_methods;o->base.selection=0x59;o->object=object;o->task=object->handler->scope->task;
 o->projection[0]=0x1.921fb6p-1f;o->projection[1]=10.0f;o->projection[2]=30000.0f;
 ssx3_game_view_script_shake_construct(&o->shake);
 memcpy(o->eye,world->homogeneous_origin,sizeof o->eye);memcpy(o->target,world->homogeneous_origin,sizeof o->target);
 *out=&o->base;return 0;
}
int ssx3_game_view_algorithm_reset(struct ssx3_game_view_algorithm *o,uint32_t tick)
{return o?o->methods->reset(o,tick):EINVAL;}
int ssx3_game_view_algorithm_reset_player(struct ssx3_game_view_algorithm *o,int32_t identity,uint32_t tick)
{return o?o->methods->reset_player(o,identity,tick):EINVAL;}
int32_t ssx3_game_view_algorithm_selection(const struct ssx3_game_view_algorithm *o)
{return o->selection;}
int ssx3_game_view_algorithm_manual_input(struct ssx3_game_view_algorithm *o,const float position[4],float first,float second)
{
 if(!o||!position||o->methods!=&manual_methods)return EINVAL;
 struct manual_algorithm *m=(struct manual_algorithm *)o;
 memcpy(m->position,position,sizeof m->position);m->first_angle=first;m->second_angle=second;return 0;
}
int ssx3_game_view_algorithm_sample(struct ssx3_game_view_algorithm *o,const struct ssx3_render_world *w,
 struct ssx3_game_view_algorithm_sample *out)
{if(!o||!w||!out)return EINVAL;return o->methods->sample(o,w,out);}
int ssx3_game_view_algorithms_pose(struct ssx3_game_view_algorithm_list *list,const struct ssx3_render_world *w,
 struct ssx3_game_view_algorithm_sample *out)
{
 if(!list||!w||!out)return EINVAL;
 if(list->retiring)return EBUSY;if(!list->first)return ENODATA;
 if(list->count==1||list->first->algorithm->selection==0x4a)
  return ssx3_game_view_algorithm_sample(list->first->algorithm,w,out);
 /* Admission precedes virtual samples and any published blend. Manual's
  * separate controller always owns one node; its weighted target is unbacked. */
 for(const struct ssx3_game_view_algorithm_node *n=list->first;n;n=n->next)
  if(!n->algorithm->methods->target)return ENOTSUP;
 __m128 position=_mm_loadu_ps(w->zero_vector),target=position;float total=0.0f;
 for(struct ssx3_game_view_algorithm_node *n=list->first;n;n=n->next){
  if(ssx3_native_original_compare_f32(n->pose_weight,0.0001f)!=SSX3_NUM_GREATER)continue;
  total=ssx3_native_original_add_f32(total,n->pose_weight);
  float incoming=ssx3_native_original_div_f32(n->pose_weight,total);
  float retained=ssx3_native_original_sub_f32(1.0f,incoming);
  struct ssx3_game_view_algorithm_sample sample;
  int e=ssx3_game_view_algorithm_sample(n->algorithm,w,&sample);if(e)return e;
  position=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(sample.position),_mm_set1_ps(incoming)),_mm_mul_ps(position,_mm_set1_ps(retained)));
  target=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(n->algorithm->methods->target(n->algorithm)),_mm_set1_ps(incoming)),_mm_mul_ps(target,_mm_set1_ps(retained)));
 }
 _mm_storeu_ps(out->position,position);_mm_storeu_ps(out->target,target);
 out->position[3]=out->target[3]=1.0f;out->blended=1;return 0;
}
int ssx3_game_view_algorithms_projection(const struct ssx3_game_view_algorithm_list *list,float projection[3])
{
 if(!list||!projection)return EINVAL;if(list->retiring)return EBUSY;
 /*5C3C4..5C464 includes raw negative/unordered weights, unlike pose's
  * strict cubic threshold. Preserve the F32 stores and x87 product order. */
 float total=0.0f;memset(projection,0,3*sizeof(float));
 for(const struct ssx3_game_view_algorithm_node *n=list->first;n;n=n->next){
  if(ssx3_native_original_compare_f32(n->weight,0.0f)==SSX3_NUM_EQUAL)continue;
  total=ssx3_native_original_add_f32(total,n->weight);
  float incoming=ssx3_native_original_div_f32(n->weight,total);
  float retained=ssx3_native_original_sub_f32(1.0f,incoming);
  const float *sample=n->algorithm->methods->projection(n->algorithm);
  for(unsigned i=0;i<3;i++){
   double old=ssx3_native_pc24_mul_pair_extended(retained,projection[i]);
   double next=ssx3_native_pc24_mul_pair_extended(sample[i],incoming);
   projection[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(next,old));
  }
 }
 return 0;
}
static int retire_node(struct ssx3_game_view_algorithm_list *list)
{
 struct ssx3_game_view_algorithm_node *n=list->retiring;
 if(!n)return 0;
 if(n->owned){int e=ssx3_game_view_algorithm_destroy(&n->algorithm);if(e)return e;}
 free(n);list->retiring=NULL;--list->count;return 0;
}
static int remove_node(struct ssx3_game_view_algorithm_list *list,struct ssx3_game_view_algorithm_node *n)
{
 if(list->retiring)return EBUSY;
 if(n->previous)n->previous->next=n->next;else list->first=n->next;
 if(n->next)n->next->previous=n->previous;
 list->retiring=n;return retire_node(list);
}
static float cubic_weight(float value)
{
 float square=ssx3_native_original_mul_f32(value,value);
 double third=ssx3_native_pc24_mul_pair_extended(value,square);
 double result=ssx3_native_pc24_sub_registers(ssx3_native_pc24_mul_pair_extended(square,3.0f),ssx3_native_pc24_add_registers(third,third));
 float weight=ssx3_native_pc24_store_extended(result);
 return ssx3_native_original_compare_f32(weight,1.0f)==SSX3_NUM_GREATER?1.0f:weight;
}
static int nonpositive(float value)
{enum ssx3_numeric_order c=ssx3_native_original_compare_f32(value,0.0f);return c==SSX3_NUM_LESS||c==SSX3_NUM_EQUAL;}
int ssx3_game_view_algorithms_frame(struct ssx3_game_view_algorithm_list *list,uint32_t tick)
{
 if(!list)return EINVAL;if(list->retiring)return EBUSY;
 struct ssx3_game_view_algorithm_node *head=list->first;if(!head)return ENODATA;
 int e=head->algorithm->methods->frame(head->algorithm,tick,0);if(e)return e;
 /* The incoming HEAD's step applies to every outgoing node. Their own
  * retained steps are not used to decay weights during this transition. */
 float step=head->target;
 head->weight=ssx3_player_channel_approach(head->weight,1.0f,step);head->pose_weight=cubic_weight(head->weight);
 if(!head->next)return 0;
 float upper=ssx3_native_original_add_f32(step,0.0f);
 for(struct ssx3_game_view_algorithm_node *n=head->next;n;){
  struct ssx3_game_view_algorithm_node *next=n->next;
  if(ssx3_native_original_compare_f32(n->weight,upper)==SSX3_NUM_GREATER)n->weight=ssx3_native_original_sub_f32(n->weight,step);
  else if(ssx3_native_pc24_compare_registers(ssx3_native_pc24_sub_extended(0.0f,step),ssx3_native_pc24_load_extended(n->weight))==SSX3_NUM_GREATER)
   n->weight=ssx3_native_original_add_f32(n->weight,step);
  else n->weight=0.0f;
  n->pose_weight=cubic_weight(n->weight);
  if(n->algorithm->selection==0x4a)n->weight=0.0f;
  if(nonpositive(n->weight)||nonpositive(n->pose_weight))e=remove_node(list,n);
  else e=n->algorithm->methods->frame(n->algorithm,tick,1);
  if(e)return e;n=next;
 }
 return 0;
}
int ssx3_game_view_algorithm_create_chase(struct ssx3_player *player,struct ssx3_game_view_process *process,
 const struct ssx3_render_world *world,const float refinement[4],const float half[4],
 struct ssx3_game_view_algorithm **out)
{return ssx3_game_view_algorithm_create_chase_selection(player,process,world,refinement,half,0x3d,out);}
int ssx3_game_view_algorithm_create_chase_selection(struct ssx3_player *player,struct ssx3_game_view_process *process,
 const struct ssx3_render_world *world,const float refinement[4],const float half[4],int32_t selection,
 struct ssx3_game_view_algorithm **out)
{
 if(!out||*out||!process)return EINVAL;
 const struct ssx3_game_view_chase_tuning *tuning;
 switch(selection){
 case 0x3c:tuning=&process->close_chase;break;
 case 0x3d:tuning=&process->default_chase;break;
 case 0x3e:tuning=&process->far_chase;break;
 default:return ENOTSUP;
 }
 struct chase_algorithm *owner=calloc(1,sizeof *owner);if(!owner)return ENOMEM;
 int e=ssx3_game_view_chase_construct(&owner->chase,player,process,world,refinement,half);
 if(e){free(owner);return e;}
 owner->chase.tuning=tuning;owner->base.methods=&chase_methods;owner->base.selection=selection;*out=&owner->base;return 0;
}
int ssx3_game_view_algorithm_destroy(struct ssx3_game_view_algorithm **slot)
{
 if(!slot)return EINVAL;if(!*slot)return 0;
 int e=(*slot)->methods->close(*slot);if(e)return e;
 free(*slot);*slot=NULL;return 0;
}
int ssx3_game_view_algorithms_insert(struct ssx3_game_view_algorithm_list *list,
 struct ssx3_game_view_algorithm **slot,float blend,uint8_t owned,uint32_t tick)
{
 if(!list||!slot||!*slot)return EINVAL;
 if(list->retiring)return EBUSY;
 int e=(*slot)->methods->reset(*slot,tick);if(e)return e;
 struct ssx3_game_view_algorithm_node *node=malloc(sizeof *node);if(!node)return ENOMEM;
 uint32_t bits;memcpy(&bits,&blend,sizeof bits);
 node->algorithm=*slot;node->weight=bits==0x3f800000u?blend:0.0f;node->target=blend;node->pose_weight=0.0f;
 node->owned=owned;node->previous=NULL;node->next=list->first;
 if(node->next)node->next->previous=node;list->first=node;++list->count;if(owned)*slot=NULL;return 0;
}
int ssx3_game_view_algorithms_reset(struct ssx3_game_view_algorithm_list *list,uint32_t tick)
{
 if(!list)return EINVAL;
 if(list->retiring)return EBUSY;
 for(struct ssx3_game_view_algorithm_node *node=list->first;node;node=node->next){
  int e=node->algorithm->methods->reset(node->algorithm,tick);if(e)return e;
 }
 return 0;
}
int ssx3_game_view_algorithms_close(struct ssx3_game_view_algorithm_list *list)
{
 if(!list)return EINVAL;
 int e=retire_node(list);if(e)return e;
 while(list->first){
  struct ssx3_game_view_algorithm_node *node=list->first;
  e=remove_node(list,node);if(e)return e;
 }
 return 0;
}

/* 68D10 removes the first node matching the object's precise pointer.
 * A failed owned destructor remains in list->retiring and can be retried. */
int ssx3_game_view_algorithms_remove_exact(struct ssx3_game_view_algorithm_list *list,
 struct ssx3_game_view_algorithm *algorithm)
{
 if(!list||!algorithm)return EINVAL;
 if(list->retiring){
  if(list->retiring->algorithm!=algorithm)return EBUSY;
  return retire_node(list);
 }
 for(struct ssx3_game_view_algorithm_node *n=list->first;n;n=n->next)
  if(n->algorithm==algorithm)return remove_node(list,n);
 return 0;
}
/* 68D80 is separate from 67130: Script weight belongs to the object and
 * does not decay. Visit every node in physical order, then virtual frame. */
int ssx3_game_view_script_algorithms_frame(struct ssx3_game_view_algorithm_list *list,uint32_t tick)
{
 if(!list)return EINVAL;if(list->retiring)return EBUSY;
 for(struct ssx3_game_view_algorithm_node *n=list->first;n;n=n->next){
  if(n->algorithm->methods!=&script_methods&&n->algorithm->methods!=&script_class1_methods&&n->algorithm->methods!=&script_class2_methods&&n->algorithm->methods!=&script_class3_methods)return ENOTSUP;
  struct script_class0_algorithm *o=(struct script_class0_algorithm *)n->algorithm;
  if(o->task&&o->task->retiring)return EBUSY;
  n->weight=o->object->weight;n->pose_weight=cubic_weight(n->weight);
  int e=n->algorithm->methods->frame(n->algorithm,tick,0);if(e)return e;
 }
 return 0;
}

struct replay_camera_algorithm {
 struct ssx3_game_view_algorithm base;struct ssx3_game_view_chase chase;
 struct ssx3_native_game_action_owner *actions;struct ssx3_native_ui_controller *input;unsigned input_index;
 int32_t variant;float angle,previous_target[4],previous_difference[4];uint8_t initialized;
};
static float replay_camera_abs(float value)
{uint32_t bits;memcpy(&bits,&value,4);bits&=0x7fffffffu;memcpy(&value,&bits,4);return value;}
static __m128 replay_camera_cross(__m128 first,__m128 second)
{
 __m128 x=_mm_mul_ps(first,_mm_shuffle_ps(second,second,0xc9));
 return _mm_sub_ps(_mm_shuffle_ps(x,x,0xc9),_mm_mul_ps(_mm_shuffle_ps(first,first,0xd2),_mm_shuffle_ps(second,second,0xc9)));
}
static struct ssx3_native_gameplay_state *replay_camera_game(struct ssx3_player *p,struct ssx3_game_view_process *process)
{
 struct ssx3_native_gameplay_state *g=p&&p->manager_owner?p->manager_owner->gameplay:NULL;
 return g&&g->constructed&&g->process&& &g->process->camera==process?g:NULL;
}
static int32_t camera_constructor(int32_t selection)
{
 if(selection==1)return 0x3e;
 if(selection==2)return 0x3c;
 if(selection==0||(selection>=3&&selection<=6)||selection==8||selection==12||
    (selection>=14&&selection<=17)||(selection>=26&&selection<=31)||
    (selection>=42&&selection<=59)||(selection>=63&&selection<=65)||selection==0x4a)return 0x3d;
 return selection;
}
int ssx3_game_view_algorithm_selection_preflight(struct ssx3_player *p,struct ssx3_game_view_process *process,int32_t selection)
{
 if(!p||!process)return EINVAL;
 selection=camera_constructor(selection);
 if((selection>=0x3c&&selection<=0x3e)||selection==0x42||selection==0x44||selection==0x5e||selection==0x5f||selection==0x60||selection==0x61)return 0;
 if(selection==7||selection==9||selection==10||selection==13||(selection>=18&&selection<=25)||(selection>=32&&selection<=41))return 0;
 if(selection!=0x0b)return ENOTSUP;
 struct ssx3_native_gameplay_state *g=replay_camera_game(p,process);
 if(!g||!g->replay||!g->replay->constructed||!g->process->frontend||!g->process->frontend->actions)return ENODATA;
 if(g->replay->reset_24>=4)return ERANGE;
 struct ssx3_native_game_action_owner *actions=g->process->frontend->actions;
 return actions->attached&&actions->input?0:ENODATA;
}
struct replay_camera_input_call {struct replay_camera_algorithm *owner;float values[3];int error;};
static void replay_camera_read_on_source(void *context)
{
 struct replay_camera_input_call *call=context;struct replay_camera_algorithm *o=call->owner;
 struct ssx3_native_gameplay_state *g=replay_camera_game(o->chase.calculation.target.player,o->chase.process);
 if(!g||!g->replay||!g->replay->constructed||!g->process->frontend||!g->process->frontend->actions){call->error=ENODATA;return;}
 unsigned index=g->replay->reset_24;if(index>=4){call->error=ERANGE;return;}
 struct ssx3_native_game_action_owner *actions=g->process->frontend->actions;
 if(o->input&&o->actions!=actions){call->error=EBUSY;return;}
 if(!o->input){call->error=ssx3_native_game_actions_acquire_controller(actions,index,&o->input);if(call->error)return;o->actions=actions;}
 o->input=&actions->controllers[index];o->input_index=index;
 for(unsigned i=0;i<3;i++)if(!ssx3_native_action_value(o->input->actions,o->input->controls,0xbeu+i,call->values+i)){call->error=EIO;return;}
}
static void replay_camera_release_on_source(void *context)
{
 struct replay_camera_input_call *call=context;struct replay_camera_algorithm *o=call->owner;
 call->error=ssx3_native_game_actions_release_controller(o->actions);if(!call->error){o->input=NULL;o->actions=NULL;}
}
static int replay_camera_source_call(struct replay_camera_input_call *call,int release)
{
 if(!call->owner->chase.world||!call->owner->chase.world->renderer)return ENODATA;
 int native=0;if(!ssx3_renderer_source_call(call->owner->chase.world->renderer,release?replay_camera_release_on_source:replay_camera_read_on_source,call,&native))return native?native:EIO;
 return call->error;
}
static int replay_manual_update(struct replay_camera_algorithm *o)
{
 struct ssx3_game_view_chase *b=&o->chase;struct ssx3_game_view_process *p=b->process;struct ssx3_game_view_sample sample;
 int e=ssx3_game_view_calculate_velocity(&b->calculation,&p->replay_camera.velocity,b->world->zero_vector,b->refinement,b->half,&sample);if(e)return e;
 if(!p->replay_camera.distance_initialized){p->replay_camera.distance=p->replay_camera.initial_distance;p->replay_camera.distance_initialized=1;}
 struct replay_camera_input_call call={.owner=o};e=replay_camera_source_call(&call,0);if(e)return e;
 float input[3];memcpy(input,call.values,sizeof input);
 input[2]=ssx3_native_original_negate_f32(input[2]);
 for(unsigned i=0;i<3;i++)input[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(replay_camera_abs(input[i]),input[i]));
 p->replay_camera.yaw=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(p->replay_camera.angular_rate,input[0]),p->replay_camera.yaw);
 if(ssx3_native_original_compare_f32(p->replay_camera.yaw,0x1.921fb6p+2f)==SSX3_NUM_GREATER)p->replay_camera.yaw=ssx3_native_original_sub_f32(p->replay_camera.yaw,0x1.921fb6p+2f);
 else if(ssx3_native_original_compare_f32(p->replay_camera.yaw,0.0f)==SSX3_NUM_LESS)p->replay_camera.yaw=ssx3_native_original_add_f32(p->replay_camera.yaw,0x1.921fb6p+2f);
 p->replay_camera.pitch=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(p->replay_camera.angular_rate,input[1]),p->replay_camera.pitch);
 if(ssx3_native_original_compare_f32(p->replay_camera.pitch,0.0f)==SSX3_NUM_LESS)p->replay_camera.pitch=0.0f;
 else if(ssx3_native_original_compare_f32(p->replay_camera.pitch,0x1.8209f6p+0f)==SSX3_NUM_GREATER)p->replay_camera.pitch=0x1.8209f6p+0f;
 b->pose.yaw=p->replay_camera.yaw;b->pose.pitch=p->replay_camera.pitch;
 float matrix[16];memcpy(matrix,b->world->identity_matrix,sizeof matrix);
 if(!ssx3_native_matrix_rotate_axis(matrix,b->world->unit_axes[1],ssx3_native_original_negate_f32(b->pose.pitch),b->world->homogeneous_origin)||
    !ssx3_native_matrix_rotate_axis(matrix,b->world->unit_axes[2],ssx3_native_original_negate_f32(b->pose.yaw),b->world->homogeneous_origin))return EDOM;
 __m128 direction=mode44_normalize_sqrt(_mm_loadu_ps(matrix));
 float low=ssx3_native_original_add_f32(p->replay_camera.minimum_distance,50.0f);
 float high=ssx3_native_original_mul_f32(ssx3_native_original_add_f32(p->replay_camera.maximum_distance,1000.0f),0.5f);
 double distance=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_mul_pair_extended(p->replay_camera.zoom_rate,input[2]),1.0f);
 float next=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(distance,p->replay_camera.distance));
 if(ssx3_native_original_compare_f32(next,low)==SSX3_NUM_LESS)p->replay_camera.distance=low;
 else if(ssx3_native_original_compare_f32(next,high)==SSX3_NUM_GREATER)p->replay_camera.distance=high;
 else p->replay_camera.distance=next;
 memcpy(b->calculation.target_position,sample.head_position,sizeof sample.head_position);
 _mm_storeu_ps(b->calculation.camera_position,_mm_sub_ps(_mm_loadu_ps(sample.head_position),_mm_mul_ps(direction,_mm_set1_ps(p->replay_camera.distance))));
 return 0;
}
static int replay_orbit_update(struct replay_camera_algorithm *o)
{
 struct ssx3_game_view_chase *b=&o->chase;struct ssx3_game_view_process *p=b->process;struct ssx3_game_view_sample sample;
 int e=ssx3_game_view_calculate_velocity(&b->calculation,&p->replay_camera.velocity,b->world->zero_vector,b->refinement,b->half,&sample);if(e)return e;
 float direction[4];
 if(ssx3_native_original_compare_f32(replay_camera_abs(sample.velocity[0]),0.001f)==SSX3_NUM_GREATER||
    ssx3_native_original_compare_f32(replay_camera_abs(sample.velocity[1]),0.001f)==SSX3_NUM_GREATER)memcpy(direction,sample.velocity,sizeof direction);
 else {memcpy(direction,ssx3_game_view_target_direction(&b->calculation.target),sizeof direction);
  if(ssx3_native_original_compare_f32(replay_camera_abs(direction[0]),0.001f)==SSX3_NUM_LESS&&
     ssx3_native_original_compare_f32(replay_camera_abs(direction[1]),0.001f)==SSX3_NUM_LESS)memcpy(direction,b->world->unit_axes[0],sizeof direction);}
 direction[2]=0.0f;__m128 forward=_mm_loadu_ps(direction),up=_mm_loadu_ps(b->world->unit_axes[2]);
 __m128 side=replay_camera_cross(up,forward);forward=mode44_normalize_sqrt(forward);side=mode44_normalize_sqrt(side);
 int matrix=o->variant==41;
 if(matrix)o->angle=ssx3_action_wrap_angle(ssx3_native_original_mul_add_f32(p->matrix_orbit.rate,0.01f,o->angle));
 float height=matrix?p->matrix_orbit.height:p->replay_camera.orbit_height;
 float distance=matrix?p->matrix_orbit.distance:p->replay_camera.orbit_distance;
 float raise=matrix?p->matrix_orbit.target_height:p->replay_camera.raised_target;
 __m128 target=_mm_add_ps(_mm_loadu_ps(sample.head_position),_mm_mul_ps(up,_mm_set1_ps(raise)));
 if(o->initialized)target=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(o->previous_target),_mm_set1_ps(0x1.70a3d8p-2f)),_mm_mul_ps(target,_mm_set1_ps(0x1.47ae14p-1f)));
 _mm_storeu_ps(o->previous_target,target);_mm_storeu_ps(b->calculation.target_position,target);
 float sine=ssx3_native_original_sin_f32(o->angle),cosine=ssx3_native_original_cos_f32(o->angle);
 float lateral=matrix?ssx3_native_original_mul_f32(sine,distance):ssx3_native_original_mul3_f32(sine,distance,1.8f);
 float axial=matrix?ssx3_native_original_mul_f32(cosine,distance):ssx3_native_original_mul3_f32(cosine,distance,1.8f);
 __m128 eye=_mm_add_ps(_mm_add_ps(_mm_add_ps(target,_mm_mul_ps(forward,_mm_set1_ps(axial))),_mm_mul_ps(side,_mm_set1_ps(lateral))),_mm_mul_ps(up,_mm_set1_ps(height)));
 if(o->initialized){__m128 difference=_mm_sub_ps(target,eye);
  difference=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(o->previous_difference),_mm_set1_ps(0x1.f0a3d8p-1f)),_mm_mul_ps(difference,_mm_set1_ps(0x1.eb8500p-6f)));
  eye=_mm_sub_ps(target,difference);}
 _mm_storeu_ps(b->calculation.camera_position,eye);_mm_storeu_ps(o->previous_difference,_mm_sub_ps(target,eye));o->initialized=!matrix;return 0;
}
static float camera_dot(__m128 first,__m128 second)
{__m128 x=_mm_mul_ps(first,second);x=_mm_add_ps(x,_mm_shuffle_ps(x,x,0xb1));return _mm_cvtss_f32(_mm_add_ps(x,_mm_shuffle_ps(x,x,0x4e)));}
static int camera_head(struct ssx3_game_view_chase *b,float out[4])
{
 struct ssx3_player *p=b->calculation.target.player;
 struct ssx3_menu_mesh_scene *scene=p->scene_lifetime?ssx3_menu_scene_lifetime_scene(p->scene_lifetime):p->scene_load.scene;
 int32_t head=p->load_prefix.binding.head;
 if(!scene||!scene->bone_transforms||head<0||(size_t)head>=scene->pose_count)return ENODATA;
 memcpy(out,scene->bone_transforms[head],4*sizeof(float));return 0;
}
static float camera_length(__m128 v)
{return _mm_cvtss_f32(_mm_sqrt_ps(mode44_length_squared(v)));}
static int replay_stationary_update(struct replay_camera_algorithm *o)
{
 struct ssx3_game_view_chase *b=&o->chase;struct ssx3_game_view_process *p=b->process;
 struct ssx3_game_view_calculation *c=&b->calculation;struct ssx3_game_view_sample s;
 int e=ssx3_game_view_calculate_velocity(c,&p->velocity,b->world->zero_vector,b->refinement,b->half,&s);if(e)return e;
 int idle=o->base.selection==7;
 __m128 up=_mm_loadu_ps(b->world->unit_axes[2]),eye=_mm_loadu_ps(c->camera_position);
 __m128 target=_mm_add_ps(_mm_loadu_ps(s.head_position),_mm_mul_ps(up,_mm_set1_ps(idle?p->idle.target_height:p->lazy.target_height)));
 _mm_storeu_ps(c->target_position,target);
 __m128 axis=_mm_sub_ps(target,eye);
 float length=camera_length(axis);
 if(ssx3_native_original_compare_f32(length,0.0f)!=SSX3_NUM_GREATER)return 0;
 if(idle){
  float zoom=ssx3_native_original_mul_div_f32(p->idle.span,p->idle.zoom,length);
  if(ssx3_native_original_compare_f32(zoom,1.0f)==SSX3_NUM_GREATER)zoom=1.0f;
  b->camera.projection[0]=ssx3_native_original_mul_f32(zoom,0x1.921fb6p-1f);
 }else{
  __m128 desired=_mm_sub_ps(target,_mm_mul_ps(axis,_mm_set1_ps(ssx3_native_original_div_f32(p->lazy.range,length))));
  float ratio=ssx3_game_view_remap(p->lazy.near_limit,p->lazy.far_limit,length);
  double near_part=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,ratio),p->lazy.near_retention);
  double far_part=ssx3_native_pc24_mul_pair_extended(p->lazy.far_retention,ratio);
  float keep=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(near_part,far_part));
  __m128 next=_mm_mul_ps(desired,_mm_set1_ps(ssx3_native_original_sub_f32(1.0f,keep)));
  _mm_storeu_ps(c->camera_position,_mm_add_ps(_mm_mul_ps(eye,_mm_set1_ps(keep)),next));
 }
 return 0;
}
static int replay_compass(struct replay_camera_algorithm *o)
{
 struct ssx3_game_view_chase *b=&o->chase;struct ssx3_game_view_calculation *c=&b->calculation;
 __m128 target=_mm_loadu_ps(c->target_position);
 float delta[4],axis[4],q[4],rotated[4];
 _mm_storeu_ps(delta,_mm_sub_ps(target,_mm_loadu_ps(c->camera_position)));
 float height=delta[2];delta[2]=0.0f;
 float distance=camera_length(_mm_loadu_ps(delta));
 if(ssx3_native_original_compare_f32(distance,0.0f)!=SSX3_NUM_GREATER)return 0;
 _mm_storeu_ps(axis,_mm_mul_ps(_mm_loadu_ps(b->world->unit_axes[0]),_mm_set1_ps(distance)));axis[2]=height;
 int e=ssx3_animation_quaternion_from_axis(q,b->world->unit_axes[2],o->angle);if(e)return e;
 ssx3_animation_rotate_vector(rotated,q,axis);
 _mm_storeu_ps(c->camera_position,_mm_sub_ps(target,_mm_loadu_ps(rotated)));
 return ssx3_game_view_position_guard(&b->position,b->world->unit_axes[2]);
}
static int replay_side_shift(struct replay_camera_algorithm *o)
{
 struct ssx3_game_view_chase *b=&o->chase;struct ssx3_game_view_calculation *c=&b->calculation;
 __m128 target=_mm_loadu_ps(c->target_position),eye=_mm_loadu_ps(c->camera_position);
 __m128 axis=_mm_sub_ps(target,eye),side=replay_camera_cross(_mm_loadu_ps(b->world->unit_axes[2]),axis);
 float width=camera_length(side);
 if(ssx3_native_original_compare_f32(width,0.0f)!=SSX3_NUM_GREATER)return 0;
 float offset=b->tuning->side_offset;
 if(o->variant==9)offset=ssx3_native_original_negate_f32(offset);
 side=_mm_mul_ps(side,_mm_set1_ps(ssx3_native_original_mul_div_f32(camera_length(axis),offset,width)));
 _mm_storeu_ps(c->camera_position,_mm_add_ps(eye,side));
 _mm_storeu_ps(c->target_position,_mm_add_ps(target,_mm_mul_ps(side,_mm_set1_ps(b->tuning->target_shift))));
 return ssx3_game_view_position_guard(&b->position,b->world->unit_axes[2]);
}
static int replay_look_back(struct ssx3_game_view_chase *b)
{
 struct ssx3_game_view_calculation *c=&b->calculation;
 __m128 eye=_mm_loadu_ps(c->camera_position),axis=_mm_sub_ps(_mm_loadu_ps(c->target_position),eye);
 float distance=camera_length(axis);
 float range=ssx3_native_original_add_f32(b->process->look_back_extension,distance);
 axis=_mm_mul_ps(axis,_mm_set1_ps(ssx3_native_original_div_f32(range,distance)));
 eye=_mm_add_ps(eye,axis);
 float head[4];int e=camera_head(b,head);if(e)return e;
 float projection=ssx3_native_original_div_f32(camera_dot(_mm_sub_ps(_mm_loadu_ps(head),eye),axis),camera_dot(axis,axis));
 _mm_storeu_ps(c->camera_position,eye);
 _mm_storeu_ps(c->target_position,_mm_add_ps(_mm_mul_ps(axis,_mm_set1_ps(projection)),eye));
 return 0;
}
static int replay_camera_update(struct replay_camera_algorithm *o,uint32_t tick)
{
 switch(o->variant){
 case 7:case 13:return replay_stationary_update(o);
 case 11:return replay_manual_update(o);
 case 9:case 10:case 32:break;
 default:if(o->chase.tuning->path!=SSX3_CHASE_COMPASS)return replay_orbit_update(o);
 }
 int e=ssx3_game_view_chase_update(&o->chase,tick);if(e)return e;
 if(o->chase.tuning->path==SSX3_CHASE_COMPASS)return replay_compass(o);
 e=replay_side_shift(o);if(e)return e;
 return o->variant==32?replay_look_back(&o->chase):0;
}
static int replay_camera_commit(struct replay_camera_algorithm *o)
{
 struct ssx3_game_view_chase *b=&o->chase;
 if(b->tuning==&b->process->mid_chase||b->tuning->path==SSX3_CHASE_COMPASS)
  return ssx3_game_view_commit_pose(&b->pose,&b->position,&b->camera,b->world,b->process->pitch_first,b->process->pitch_second,b->tuning->pitch_rising,b->tuning->pitch_falling);
 return ssx3_game_view_commit_unaligned_pose(&b->pose,&b->position,&b->camera,b->world);
}
static int replay_camera_reset_player(struct ssx3_game_view_algorithm *base,int32_t identity,uint32_t tick)
{
 struct replay_camera_algorithm *o=(struct replay_camera_algorithm *)base;struct ssx3_game_view_chase *b=&o->chase;
 if(identity!=ssx3_game_view_target_identity(&b->calculation.target))return 0;
 if(o->variant==7||o->variant==13){
  float head[4];int e=camera_head(b,head);if(e)return e;
  __m128 up=_mm_loadu_ps(b->world->unit_axes[2]);
  __m128 eye=_mm_add_ps(_mm_loadu_ps(head),_mm_mul_ps(up,_mm_set1_ps(o->variant==7?b->process->idle.eye_height:100.0f)));
  if(o->variant==7)eye=_mm_add_ps(eye,_mm_loadu_ps(b->world->unit_axes[0]));
  else eye=_mm_sub_ps(eye,_mm_mul_ps(_mm_loadu_ps(ssx3_game_view_target_direction(&b->calculation.target)),_mm_set1_ps(200.0f)));
  _mm_storeu_ps(b->calculation.camera_position,eye);
 }
 int tuned=o->variant==7||b->tuning!=&b->process->default_chase;
 int e=ssx3_game_view_base_reset_state(b,identity,b->tuning==&b->process->mid_chase?b->tuning->initial_height:0.0f);if(e)return e;
 e=replay_camera_update(o,tick);if(e)return e;e=replay_camera_commit(o);if(e)return e;
 ssx3_game_view_base_reset_heading(b,tuned?b->tuning->reset_direction_scale:100.0f,tuned?b->tuning->reset_up_scale:100.0f);
 o->initialized=0;return replay_camera_update(o,tick);
}
static int replay_camera_reset(struct ssx3_game_view_algorithm *base,uint32_t tick)
{struct replay_camera_algorithm *o=(struct replay_camera_algorithm *)base;return replay_camera_reset_player(base,ssx3_game_view_target_identity(&o->chase.calculation.target),tick);}
static int replay_camera_close(struct ssx3_game_view_algorithm *base)
{
 struct replay_camera_algorithm *o=(struct replay_camera_algorithm *)base;
 if(o->input){struct replay_camera_input_call call={.owner=o};int e=replay_camera_source_call(&call,1);if(e)return e;}
 return ssx3_game_view_chase_close(&o->chase);
}
static int replay_camera_sample(struct ssx3_game_view_algorithm *base,const struct ssx3_render_world *world,struct ssx3_game_view_algorithm_sample *out)
{
 (void)world;struct ssx3_game_view_chase *b=&((struct replay_camera_algorithm *)base)->chase;
 memcpy(out->position,b->camera.position,sizeof out->position);memcpy(out->orientation,b->camera.orientation,sizeof out->orientation);
 memcpy(out->target,b->calculation.target_position,sizeof out->target);memcpy(out->projection,b->camera.projection,sizeof out->projection);out->blended=0;return 0;
}
static int replay_camera_frame(struct ssx3_game_view_algorithm *base,uint32_t tick,int secondary)
{
 (void)secondary;struct replay_camera_algorithm *o=(struct replay_camera_algorithm *)base;struct ssx3_game_view_chase *b=&o->chase;
 if(b->position.fallback_applied){int e=replay_camera_reset(base,tick);if(e)return e;}
 int e=replay_camera_update(o,tick);return e?e:replay_camera_commit(o);
}
static const float *replay_camera_projection(const struct ssx3_game_view_algorithm *base)
{return ((const struct replay_camera_algorithm *)base)->chase.camera.projection;}
static const float *replay_camera_target(const struct ssx3_game_view_algorithm *base)
{return ((const struct replay_camera_algorithm *)base)->chase.calculation.target_position;}
static const struct algorithm_methods replay_camera_methods={replay_camera_reset,replay_camera_reset_player,replay_camera_close,replay_camera_sample,replay_camera_frame,replay_camera_projection,replay_camera_target};
int ssx3_game_view_algorithm_create_replay_selection(struct ssx3_player *player,struct ssx3_game_view_process *process,const struct ssx3_render_world *world,const float refinement[4],const float half[4],int32_t selection,struct ssx3_game_view_algorithm **out)
{
 if(!out||*out||!world||!refinement||!half)return EINVAL;
 int e=ssx3_game_view_algorithm_selection_preflight(player,process,selection);if(e)return e;
 selection=camera_constructor(selection);
 if(selection>=0x3c&&selection<=0x3e)return ssx3_game_view_algorithm_create_chase_selection(player,process,world,refinement,half,selection,out);
 if(selection==0x42)return ssx3_game_view_algorithm_create_mode42(player,process,world,refinement,half,out);
 if(selection==0x44)return ssx3_game_view_algorithm_create_mode44(player,process,world,refinement,half,out);
 struct replay_camera_algorithm *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 e=ssx3_game_view_chase_construct(&o->chase,player,process,world,refinement,half);if(e){free(o);return e;}
 o->base.methods=&replay_camera_methods;o->variant=selection;o->base.selection=selection==10?9:selection;
 if(selection==9||selection==10)o->chase.tuning=&process->mid_chase;
 else if(selection==32)o->chase.tuning=&process->look_back_chase;
 else if(selection>=18&&selection<=25){
  o->chase.tuning=&process->compass_chase;
  o->angle=ssx3_native_original_mul_f32((float)(selection-18),0x1.921fb6p-1f);
 }else if(selection>=33&&selection<=40)o->angle=ssx3_native_original_mul_f32((float)(selection-33),0x1.921fb6p-1f);
 else if(selection>=0x5e&&selection<=0x61){static const uint32_t angles[4]={0xbec90fdb,0x3ec90fdb,0xc016cbe4,0x4016cbe4};memcpy(&o->angle,angles+(selection-0x5e),4);}
 *out=&o->base;return 0;
}

struct authored_camera_algorithm {
 struct ssx3_game_view_algorithm base;struct ssx3_game_view_chase chase;struct ssx3_course_trigger_event event;
 struct ssx3_game_view_curve curves[3];float duration,cursor,speed,direction_offset,target_height;
 float first[4],second[4],distance,height,tilt,angular_scale;
};
static __m128 authored_camera_unit(__m128 value,const float refinement[4],const float half[4])
{
 __m128 square=mode44_length_squared(value),inverse=_mm_rsqrt_ps(square);
 __m128 factor=_mm_mul_ps(_mm_mul_ps(_mm_sub_ps(_mm_loadu_ps(refinement),_mm_mul_ps(_mm_mul_ps(square,inverse),inverse)),inverse),_mm_loadu_ps(half));
 return _mm_mul_ps(factor,value);
}
static int authored_camera_matrix(float out[16],const float words[21],const struct ssx3_render_world *world,int inverse,int scaled)
{
 float translation[4],rotation[16];memcpy(out,world->identity_matrix,16*sizeof(float));
 if(inverse){
  if(scaled)for(unsigned i=0;i<3;i++){
   float factor=ssx3_native_original_div_f32(1.0f,words[6+i]);_mm_storeu_ps(out+4*i,_mm_mul_ps(_mm_loadu_ps(out+4*i),_mm_set1_ps(factor)));}
  const unsigned axis[3]={2,1,0},angle[3]={3,5,4};
  for(unsigned i=0;i<3;i++){
   if(!ssx3_native_matrix_axis_angle(rotation,world->unit_axes[axis[i]],ssx3_native_original_negate_f32(words[angle[i]])))return EDOM;
   ssx3_native_matrix_multiply(out,rotation);}
  for(unsigned i=0;i<3;i++)translation[i]=ssx3_native_original_negate_f32(words[i]);translation[3]=1.0f;
  ssx3_native_matrix_append_translation(out,translation);return 0;
 }
 memcpy(translation,words,3*sizeof(float));translation[3]=1.0f;ssx3_native_matrix_append_translation(out,translation);
 const unsigned angle[3]={4,5,3};
 for(unsigned i=0;i<3;i++){
  if(!ssx3_native_matrix_axis_angle(rotation,world->unit_axes[i],words[angle[i]]))return EDOM;
  ssx3_native_matrix_multiply(out,rotation);}
 if(scaled)for(unsigned i=0;i<4;i++)_mm_storeu_ps(out+4*i,_mm_mul_ps(_mm_loadu_ps(out+4*i),_mm_set1_ps(i==3?1.0f:words[6+i])));
 return 0;
}
static int authored_camera_point(struct authored_camera_algorithm *o,unsigned point,float out[4])
{
 float matrix[16],local[4];int e=authored_camera_matrix(matrix,o->event.shape_words,o->chase.world,0,1);if(e)return e;
 unsigned offset=9+point*3;if(offset+3>21)return ERANGE;
 memcpy(local,o->event.shape_words+offset,3*sizeof(float));local[3]=1.0f;
 ssx3_native_project_vector(out,local,matrix);return 0;
}
static int authored_camera_project(struct authored_camera_algorithm *o,float point[4])
{
 const struct ssx3_course_trigger_event *event=&o->event;const struct ssx3_render_world *w=o->chase.world;
 if(event->shape_type==3){memcpy(point,event->shape_words,3*sizeof(float));point[3]=1.0f;return 0;}
 if(event->shape_type==2){
  float first[4],second[4];int e=authored_camera_point(o,0,first);if(e)return e;e=authored_camera_point(o,1,second);if(e)return e;
  __m128 a=_mm_loadu_ps(first),axis=_mm_sub_ps(_mm_loadu_ps(second),a),relative=_mm_sub_ps(_mm_loadu_ps(point),a);
  float numerator=camera_dot(relative,axis),denominator=camera_dot(axis,axis);
  float amount=ssx3_native_original_div_f32(numerator,denominator);_mm_storeu_ps(point,_mm_add_ps(a,_mm_mul_ps(axis,_mm_set1_ps(amount))));return 0;
 }
 if(event->shape_type!=0&&event->shape_type!=1)return ENOTSUP;
 float matrix[16],local[4];int e=authored_camera_matrix(matrix,event->shape_words,w,1,event->shape_type==0);if(e)return e;
 ssx3_native_project_vector(local,point,matrix);
 if(event->shape_type==0){
  local[3]=0.0f;double z=ssx3_native_pc24_mul_pair_extended(local[2],local[2]),y=ssx3_native_pc24_mul_pair_extended(local[1],local[1]),x=ssx3_native_pc24_mul_pair_extended(local[0],local[0]);
  double length=ssx3_native_pc24_add_registers(ssx3_native_pc24_add_registers(z,y),x);
  if(ssx3_native_pc24_compare_registers(length,ssx3_native_pc24_load_extended(1.0f))==SSX3_NUM_LESS)return 0;
  _mm_storeu_ps(local,authored_camera_unit(_mm_loadu_ps(local),o->chase.refinement,o->chase.half));local[3]=1.0f;
 }else {
  local[3]=1.0f;struct ssx3_native_gameplay_state *g=replay_camera_game(o->chase.calculation.target.player,o->chase.process);if(!g)return ENODATA;
  struct ssx3_player_process *process=&g->process->player;
  if(!(process->trigger_box_basis_flags&1u)){process->trigger_box_basis_flags|=1u;memcpy(process->trigger_box_basis,w->unit_axes,sizeof process->trigger_box_basis);}
  float positive[4],negative[4];memcpy(positive,event->shape_words+6,3*sizeof(float));positive[3]=1.0f;
  for(unsigned i=0;i<3;i++)negative[i]=ssx3_native_original_negate_f32(positive[i]);negative[3]=1.0f;
  __m128 next=_mm_loadu_ps(local),low=_mm_sub_ps(next,_mm_loadu_ps(negative)),high=_mm_sub_ps(next,_mm_loadu_ps(positive));
  for(unsigned i=0;i<3;i++){
   __m128 axis=_mm_loadu_ps(process->trigger_box_basis[i]),opposite=_mm_sub_ps(_mm_loadu_ps(process->impact_zero_direction),axis);
   float distance=camera_dot(opposite,low);if(ssx3_native_original_compare_f32(distance,0.0f)==SSX3_NUM_GREATER)next=_mm_sub_ps(next,_mm_mul_ps(opposite,_mm_set1_ps(distance)));
   distance=camera_dot(axis,high);if(ssx3_native_original_compare_f32(distance,0.0f)==SSX3_NUM_GREATER)next=_mm_sub_ps(next,_mm_mul_ps(axis,_mm_set1_ps(distance)));
  }
  _mm_storeu_ps(local,next);
 }
 e=authored_camera_matrix(matrix,event->shape_words,w,0,event->shape_type==0);if(e)return e;
 ssx3_native_project_vector(point,local,matrix);point[3]=1.0f;return 0;
}
static float authored_camera_wrap(float angle)
{
 float turns=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(angle,0x1.45f306p-3f),0.5f);
 float whole=ssx3_native_original_floor_f32(turns);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_mul_pair_extended(whole,0x1.921fb6p+2f),angle));
}
static void authored_camera_angles(struct authored_camera_algorithm *o,const float target[4])
{
 float delta[4];_mm_storeu_ps(delta,_mm_sub_ps(_mm_loadu_ps(target),_mm_loadu_ps(o->chase.calculation.camera_position)));
 o->chase.pose.yaw=ssx3_action_atan2(delta[1],delta[0]);
 double horizontal=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(delta[1],delta[1]),ssx3_native_pc24_mul_pair_extended(delta[0],delta[0]));
 float stored=ssx3_native_pc24_store_extended(horizontal),length=ssx3_native_original_sqrt_f32(stored);
 o->chase.pose.pitch=ssx3_action_atan2(delta[2],length);
}
static void authored_camera_event_fields(struct authored_camera_algorithm *o)
{
 o->distance=o->event.parameters[1];o->chase.camera.projection[0]=o->event.parameters[2];
 o->height=o->event.parameters[3];o->tilt=o->event.parameters[4];o->direction_offset=o->event.parameters[5];
}
static int authored_camera_event_target(struct authored_camera_algorithm *o,float out[4])
{
 if(o->event.parameter_id==1){memcpy(out,o->event.parameter_vector,3*sizeof(float));out[3]=1.0f;return 0;}
 float head[4];int e=camera_head(&o->chase,head);if(e)return e;
 __m128 target=_mm_add_ps(_mm_loadu_ps(head),_mm_mul_ps(_mm_loadu_ps(ssx3_game_view_target_direction(&o->chase.calculation.target)),_mm_set1_ps(o->direction_offset)));
 _mm_storeu_ps(out,_mm_add_ps(target,_mm_mul_ps(_mm_loadu_ps(o->chase.world->unit_axes[2]),_mm_set1_ps(o->height))));return 0;
}
static int authored_camera_event_update(struct authored_camera_algorithm *o)
{
 authored_camera_event_fields(o);float target[4];int e=authored_camera_event_target(o,target);if(e)return e;
 memcpy(o->chase.calculation.target_position,target,sizeof target);e=authored_camera_project(o,o->chase.calculation.camera_position);if(e)return e;
 authored_camera_angles(o,target);return 0;
}
static int authored_camera_event_reset(struct authored_camera_algorithm *o)
{
 float prior_target[4],head[4];int e=authored_camera_event_target(o,prior_target);if(e)return e;authored_camera_event_fields(o);
 e=camera_head(&o->chase,head);if(e)return e;float direction[4];memcpy(direction,ssx3_game_view_target_direction(&o->chase.calculation.target),sizeof direction);
 float yaw=authored_camera_wrap(ssx3_action_atan2(direction[1],direction[0]));
 double horizontal=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(direction[1],direction[1]),ssx3_native_pc24_mul_pair_extended(direction[0],direction[0]));
 float length=ssx3_native_original_sqrt_f32(ssx3_native_pc24_store_extended(horizontal)),tilt=ssx3_action_atan2(direction[2],length);
 double desired=ssx3_native_pc24_mul_pair_extended(o->tilt,-0x1.1df46ap-6f);
 desired=ssx3_native_pc24_sub_registers(desired,ssx3_native_pc24_mul_pair_extended(tilt,o->angular_scale));
 float pitch=authored_camera_wrap(ssx3_native_pc24_store_extended(desired)),cy,sy,cp,sp;
 if(!ssx3_native_original_sincos_f32(yaw,&cy,&sy)||!ssx3_native_original_sincos_f32(ssx3_native_original_negate_f32(pitch),&cp,&sp))return EDOM;
 float axis[4]={ssx3_native_original_mul_f32(cp,cy),ssx3_native_original_mul_f32(cp,sy),ssx3_native_original_negate_f32(sp),0.0f};
 __m128 eye=_mm_add_ps(_mm_add_ps(_mm_loadu_ps(head),_mm_mul_ps(_mm_loadu_ps(o->chase.world->unit_axes[2]),_mm_set1_ps(o->height))),_mm_mul_ps(_mm_loadu_ps(direction),_mm_set1_ps(o->direction_offset)));
 _mm_storeu_ps(o->chase.calculation.camera_position,_mm_sub_ps(eye,_mm_mul_ps(_mm_loadu_ps(axis),_mm_set1_ps(o->distance))));
 e=authored_camera_event_update(o);if(e)return e;e=authored_camera_project(o,o->chase.calculation.camera_position);if(e)return e;
 authored_camera_angles(o,prior_target);return 0;
}
static int authored_camera_curve_point(struct authored_camera_algorithm *o,float time,float out[4])
{for(unsigned i=0;i<3;i++){int e=ssx3_game_view_curve_sample(o->curves+i,time,out+i);if(e)return e;}out[3]=1.0f;return 0;}
static float authored_camera_minimum(float limit,float value)
{return ssx3_native_original_compare_f32(limit,value)==SSX3_NUM_LESS?limit:value;}
static int authored_camera_curves(struct authored_camera_algorithm *o)
{
 float points[4][4];int e;for(unsigned i=0;i<4;i++){e=authored_camera_point(o,i,points[i]);if(e)return e;}
 o->duration=o->event.parameters[3];o->direction_offset=o->event.parameters[2];o->target_height=o->event.parameters[4];o->chase.camera.projection[0]=o->event.parameters[1];
 float times[4]={0.0f,ssx3_native_original_mul_f32(o->duration,0x1.55553ep-2f),ssx3_native_original_mul_f32(o->duration,0x1.555560p-1f),o->duration};
 for(unsigned i=0;i<3;i++){
  e=ssx3_game_view_curve_replace(o->curves+i,4,0,0.0f,0.0f);if(e)return e;
  for(unsigned j=0;j<4;j++){e=ssx3_game_view_curve_append(o->curves+i,times[j],points[j][i]);if(e)return e;}}
 float previous[4],next[4];e=authored_camera_curve_point(o,0.0f,previous);if(e)return e;float total=0.0f;
 for(int32_t i=1;i<=100;i++){
  double time=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(i),o->duration);time=ssx3_native_pc24_divide_memory(time,100.0f);
  float sample=authored_camera_minimum(o->duration,ssx3_native_pc24_store_extended(time));e=authored_camera_curve_point(o,sample,next);if(e)return e;
  float distance=_mm_cvtss_f32(_mm_sqrt_ps(mode44_length_squared(_mm_sub_ps(_mm_loadu_ps(next),_mm_loadu_ps(previous)))));
  total=ssx3_native_original_add_f32(total,distance);memcpy(previous,next,sizeof previous);
 }
 o->speed=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_mul_pair_extended(total,0.9f),o->duration));return 0;
}
static int authored_camera_curve_update(struct authored_camera_algorithm *o)
{
 float next=authored_camera_minimum(o->duration,ssx3_native_original_add_f32(o->cursor,0x1.111112p-6f)),point[4];
 int e=authored_camera_curve_point(o,next,point);if(e)return e;
 float distance=_mm_cvtss_f32(_mm_sqrt_ps(mode44_length_squared(_mm_sub_ps(_mm_loadu_ps(point),_mm_loadu_ps(o->chase.calculation.camera_position)))));
 float travel=ssx3_native_original_mul_f32(o->speed,0x1.111112p-6f);
 if(ssx3_native_original_compare_f32(distance,0.0f)==SSX3_NUM_GREATER){
  float ratio=ssx3_native_original_div_f32(distance,travel),step=ssx3_native_original_div_f32(ssx3_native_original_sub_f32(next,o->cursor),ratio);
  o->cursor=authored_camera_minimum(o->duration,ssx3_native_original_add_f32(step,o->cursor));e=authored_camera_curve_point(o,o->cursor,o->chase.calculation.camera_position);if(e)return e;
 }
 float head[4];e=camera_head(&o->chase,head);if(e)return e;
 __m128 target=_mm_add_ps(_mm_loadu_ps(head),_mm_mul_ps(_mm_loadu_ps(o->chase.world->unit_axes[2]),_mm_set1_ps(o->target_height)));
 _mm_storeu_ps(o->chase.calculation.target_position,_mm_add_ps(target,_mm_mul_ps(_mm_loadu_ps(ssx3_game_view_target_direction(&o->chase.calculation.target)),_mm_set1_ps(o->direction_offset))));return 0;
}
static int authored_camera_line_eye(struct authored_camera_algorithm *o,float out[4])
{
 float head[4];int e=camera_head(&o->chase,head);if(e)return e;
 __m128 first=_mm_loadu_ps(o->first),axis=authored_camera_unit(_mm_sub_ps(first,_mm_loadu_ps(o->second)),o->chase.refinement,o->chase.half),relative=_mm_sub_ps(_mm_loadu_ps(head),first);
 float projection=ssx3_native_original_div_f32(camera_dot(relative,axis),camera_dot(axis,axis));
 __m128 point=_mm_add_ps(first,_mm_mul_ps(axis,_mm_set1_ps(projection)));
 _mm_storeu_ps(out,_mm_sub_ps(point,_mm_mul_ps(axis,_mm_set1_ps(o->chase.process->authored_line.line_offset))));return 0;
}
static int authored_camera_line_target(struct authored_camera_algorithm *o,float out[4])
{
 float head[4];int e=camera_head(&o->chase,head);if(e)return e;
 _mm_storeu_ps(out,_mm_add_ps(_mm_loadu_ps(head),_mm_mul_ps(_mm_loadu_ps(o->chase.world->unit_axes[2]),_mm_set1_ps(o->chase.process->authored_line.target_height))));return 0;
}
static int authored_camera_line_update(struct authored_camera_algorithm *o)
{
 struct ssx3_game_view_chase *b=&o->chase;struct ssx3_game_view_process *p=b->process;struct ssx3_game_view_sample sample;
 int e=ssx3_game_view_calculate_velocity(&b->calculation,&p->authored_line.velocity,b->world->zero_vector,b->refinement,b->half,&sample);if(e)return e;
 b->camera.projection[0]=ssx3_native_original_mul_f32(p->authored_line.fov,0x1.921fb6p-1f);
 e=authored_camera_line_eye(o,b->calculation.camera_position);if(e)return e;e=authored_camera_line_target(o,b->calculation.target_position);if(e)return e;
 __m128 target=_mm_loadu_ps(b->calculation.target_position),difference=_mm_sub_ps(target,_mm_loadu_ps(b->calculation.camera_position));
 float distance=_mm_cvtss_f32(_mm_sqrt_ps(mode44_length_squared(difference)));
 enum ssx3_numeric_order low=ssx3_native_original_compare_f32(distance,1.0f);
 if(low!=SSX3_NUM_LESS&&ssx3_native_original_compare_f32(distance,p->authored_line.maximum_distance)==SSX3_NUM_GREATER){
  float factor=ssx3_native_original_div_f32(p->authored_line.maximum_distance,distance);
  _mm_storeu_ps(b->calculation.camera_position,_mm_sub_ps(target,_mm_mul_ps(difference,_mm_set1_ps(factor))));}
 return 0;
}
static int authored_camera_commit(struct authored_camera_algorithm *o)
{
 struct ssx3_game_view_chase *b=&o->chase;struct ssx3_game_view_process *p=b->process;
 if(o->base.selection==0x43)return ssx3_game_view_commit_pose(&b->pose,&b->position,&b->camera,b->world,p->authored_line.pose_first,p->authored_line.pose_second,p->authored_line.pose_rising,p->authored_line.pose_falling);
 return ssx3_game_view_commit_unaligned_pose(&b->pose,&b->position,&b->camera,b->world);
}
static int authored_camera_reset_player(struct ssx3_game_view_algorithm *base,int32_t identity,uint32_t tick)
{
 (void)tick;struct authored_camera_algorithm *o=(struct authored_camera_algorithm *)base;struct ssx3_game_view_chase *b=&o->chase;
 if(identity!=ssx3_game_view_target_identity(&b->calculation.target))return 0;
 if(base->selection==0x5b)return authored_camera_event_reset(o);
 if(base->selection==0x43){int e=authored_camera_line_eye(o,b->calculation.camera_position);if(e)return e;e=authored_camera_line_target(o,b->calculation.target_position);if(e)return e;}
 int e=ssx3_game_view_base_reset_state(b,identity,base->selection==0x43?b->process->authored_line.initial_height:0.0f);if(e)return e;
 e=base->selection==0x43?authored_camera_line_update(o):authored_camera_curve_update(o);if(e)return e;e=authored_camera_commit(o);if(e)return e;
 if(base->selection==0x43)ssx3_game_view_base_reset_heading(b,b->process->authored_line.reset_direction,b->process->authored_line.reset_up);
 return base->selection==0x43?authored_camera_line_update(o):authored_camera_curve_update(o);
}
static int authored_camera_reset(struct ssx3_game_view_algorithm *base,uint32_t tick)
{struct authored_camera_algorithm *o=(struct authored_camera_algorithm *)base;return authored_camera_reset_player(base,ssx3_game_view_target_identity(&o->chase.calculation.target),tick);}
static int authored_camera_close(struct ssx3_game_view_algorithm *base)
{
 struct authored_camera_algorithm *o=(struct authored_camera_algorithm *)base;
 for(unsigned i=3;i-->0;)ssx3_game_view_curve_close(o->curves+i);
 return ssx3_game_view_chase_close(&o->chase);
}
static int authored_camera_sample(struct ssx3_game_view_algorithm *base,const struct ssx3_render_world *world,struct ssx3_game_view_algorithm_sample *out)
{
 struct authored_camera_algorithm *o=(struct authored_camera_algorithm *)base;struct ssx3_game_view_chase *b=&o->chase;
 if(base->selection==0x5b){float matrix[16],rotation[16];memcpy(matrix,world->identity_matrix,sizeof matrix);ssx3_native_matrix_append_translation(matrix,b->calculation.camera_position);
  if(!ssx3_native_matrix_axis_angle(rotation,world->unit_axes[1],ssx3_native_original_negate_f32(b->pose.pitch)))return EDOM;
  ssx3_native_matrix_multiply(matrix,rotation);
  if(!ssx3_native_matrix_axis_angle(rotation,world->unit_axes[2],b->pose.yaw))return EDOM;ssx3_native_matrix_multiply(matrix,rotation);
  memcpy(out->position,matrix+12,sizeof out->position);ssx3_game_view_matrix_orientation(out->orientation,matrix);
 }else {memcpy(out->position,b->camera.position,sizeof out->position);memcpy(out->orientation,b->camera.orientation,sizeof out->orientation);}
 memcpy(out->target,b->calculation.target_position,sizeof out->target);memcpy(out->projection,b->camera.projection,sizeof out->projection);out->blended=0;return 0;
}
static int authored_camera_frame(struct ssx3_game_view_algorithm *base,uint32_t tick,int secondary)
{
 (void)secondary;struct authored_camera_algorithm *o=(struct authored_camera_algorithm *)base;
 if(base->selection==0x5b)return authored_camera_event_update(o);
 if(o->chase.position.fallback_applied){int e=authored_camera_reset(base,tick);if(e)return e;}
 int e=base->selection==0x43?authored_camera_line_update(o):authored_camera_curve_update(o);return e?e:authored_camera_commit(o);
}
static const float *authored_camera_projection(const struct ssx3_game_view_algorithm *base)
{return ((const struct authored_camera_algorithm *)base)->chase.camera.projection;}
static const float *authored_camera_target(const struct ssx3_game_view_algorithm *base)
{return ((const struct authored_camera_algorithm *)base)->chase.calculation.target_position;}
static const struct algorithm_methods authored_camera_methods={authored_camera_reset,authored_camera_reset_player,authored_camera_close,authored_camera_sample,authored_camera_frame,authored_camera_projection,authored_camera_target};
int ssx3_game_view_algorithm_authored_preflight(const struct ssx3_course_trigger_event *event,int32_t selection)
{
 if(!event||(selection!=0x5b&&selection!=0x5c))return EINVAL;
 if(selection==0x5b)return event->type==1&&event->shape_type>=0&&event->shape_type<=3?0:EINVAL;
 return event->type==2?0:EINVAL;
}
int ssx3_game_view_algorithm_create_authored(struct ssx3_player *player,struct ssx3_game_view_process *process,const struct ssx3_render_world *world,const float refinement[4],const float half[4],const struct ssx3_course_trigger_event *event,int32_t selection,struct ssx3_game_view_algorithm **out)
{
 if(!out||*out||!player||!process||!world||!refinement||!half)return EINVAL;
 int e=ssx3_game_view_algorithm_authored_preflight(event,selection);if(e)return e;
 struct ssx3_native_gameplay_state *g=replay_camera_game(player,process);if(!g||!g->replay||!g->replay->constructed)return ENODATA;
 struct authored_camera_algorithm *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 e=ssx3_game_view_chase_construct(&o->chase,player,process,world,refinement,half);if(e){free(o);return e;}
 o->base.methods=&authored_camera_methods;o->event=*event;
 if(selection==0x5c){o->base.selection=0x4b;e=authored_camera_curves(o);}
 else if(!(g->replay->state!=0&&g->replay->state<10)&&event->shape_type==2){o->base.selection=0x43;e=authored_camera_point(o,0,o->first);if(!e)e=authored_camera_point(o,1,o->second);}
 else {o->base.selection=0x5b;o->distance=400.0f;o->height=70.0f;o->tilt=20.0f;o->angular_scale=0.8f;}
 if(e){for(unsigned i=0;i<3;i++)ssx3_game_view_curve_close(o->curves+i);int close=ssx3_game_view_chase_close(&o->chase);if(close){*out=&o->base;return e;}free(o);return e;}
 *out=&o->base;return 0;
}

static struct ssx3_game_view_target *algorithm_target(struct ssx3_game_view_algorithm *o)
{
 struct ssx3_game_view_target *target=NULL;
 if(o->methods==&chase_methods)target=&((struct chase_algorithm *)o)->chase.calculation.target;
 else if(o->methods==&mode42_methods)target=&((struct mode42_algorithm *)o)->mode.base.calculation.target;
 else if(o->methods==&mode44_methods)target=&((struct mode44_algorithm *)o)->chase.calculation.target;
 else if(o->methods==&replay_camera_methods)target=&((struct replay_camera_algorithm *)o)->chase.calculation.target;
 else if(o->methods==&authored_camera_methods)target=&((struct authored_camera_algorithm *)o)->chase.calculation.target;
 return target;
}
const struct ssx3_player *ssx3_game_view_algorithm_player(struct ssx3_game_view_algorithm *o)
{
 struct ssx3_game_view_target *target=o?algorithm_target(o):NULL;
 return target?target->player:NULL;
}
int ssx3_game_view_algorithm_retarget(struct ssx3_game_view_algorithm *o,struct ssx3_player *previous,struct ssx3_player *player)
{
 if(!o||!previous||!player)return EINVAL;
 struct ssx3_game_view_target *target=algorithm_target(o);
 if(!target||target->player!=previous)return 0;
 return ssx3_game_view_target_replace(target,player);
}
