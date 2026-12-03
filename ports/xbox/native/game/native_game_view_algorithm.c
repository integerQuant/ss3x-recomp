#include "native_game_view_algorithm.h"
#include "native_game_view_script_shake.h"
#include "native_game_view.h"
#include "native_script_scope.h"
#include "native_script_program_asset.h"
#include "native_action_math.h"
#include "native_game_view_chase.h"
#include "native_game_view_mode42.h"
#include "native_animation_pose_math.h"
#include "native_renderer_owner.h"
#include "native_renderer_matrix.h"
#include "native_renderer_numeric.h"
#include "native_player_channels.h"
#include "native_gameplay_owner.h"
#include "native_gameplay_world.h"
#include "native_game_random.h"
#include "native_player_manager.h"
#include "native_player_owner.h"
#include "native_player_script_target.h"
#include "native_script_runtime.h"
#include "native_game_view_target.h"
#include "native_menu_scene_lifetime.h"
#include "native_menu_mesh_scene.h"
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
static const struct algorithm_methods script_methods,script_class1_methods,script_class2_methods;
struct ssx3_game_view_script_shake *ssx3_game_view_algorithm_script_shake(struct ssx3_game_view_algorithm *base)
{
 if(!base||(base->methods!=&script_methods&&base->methods!=&script_class1_methods&&base->methods!=&script_class2_methods))return NULL;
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
 int e=ssx3_native_script_scope_read_values(scope,v,10);if(e)return e;
 for(unsigned i=0;i<10;i++)if(v[i].kind!=0)return ENOTSUP;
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
 int e=ssx3_native_script_scope_read_values(scope,v,10);if(e)return e;
 for(unsigned i=0;i<10;i++)if(v[i].kind!=0)return ENOTSUP;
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
 struct ssx3_native_script_value_view v[9];e=ssx3_native_script_scope_read_values(scope,v,9);if(e)return e;
 for(unsigned i=0;i<9;i++)if(v[i].kind!=0)return ENOTSUP;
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
  if(n->algorithm->methods!=&script_methods&&n->algorithm->methods!=&script_class1_methods&&n->algorithm->methods!=&script_class2_methods)return ENOTSUP;
  struct script_class0_algorithm *o=(struct script_class0_algorithm *)n->algorithm;
  if(o->task&&o->task->retiring)return EBUSY;
  n->weight=o->object->weight;n->pose_weight=cubic_weight(n->weight);
  int e=n->algorithm->methods->frame(n->algorithm,tick,0);if(e)return e;
 }
 return 0;
}
