#include "native_grid_class9_owner.h"
#include "native_grid_actor_process.h"
#include "native_grid_script_actor_ops.h"
#include "native_player_impact.h"
#include "native_grid_actor_change_queue.h"
#include "native_wscript_process.h"
#include "native_grid_object_quad.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_game_world_parent.h"
#include "native_grid_actor.h"
#include "native_renderer_internal.h"
#include "native_renderer_matrix.h"
#include "native_renderer_owner.h"
#include "native_renderer_numeric.h"
#include "native_mesh_strip_producer.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_wscript_object_controller_finish(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *);

static uint32_t read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void write32(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static float word_float(uint32_t x){float f;memcpy(&f,&x,4);return f;}
static uint32_t float_word(float f){uint32_t x;memcpy(&x,&f,4);return x;}
/* Original initialized .data survives reconstruction of the owning actor. */
struct ssx3_grid_class9_tuning *ssx3_grid_class9_process_tuning(void)
{
 static struct ssx3_grid_class9_tuning t={{0.0f,0x1.87daa4p-2f,0x1.6a0902p-1f,0x1.d9057ep-1f,
  0x1.d9057ep-1f,0x1.6a0902p-1f,0x1.87daa4p-2f,0.0f}};return &t;
}
static void destroy(void *p)
{
 struct ssx3_grid_class9_actor *a=p;
 ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 if(a->object)ssx3_grid_object_query_release(a->object);
 if(a->script)ssx3_wscript_actor_release(a->script);
 ssx3_grid_deform_geometry_close(&a->geometry);free(a);
}
/* 1DEFE0: scalar amplitude product spills before two ordered SSE products;
 * both xyz lanes are added even when the original axis lane is zero. */
static int publish(struct ssx3_grid_class9_actor *a)
{
 if(!a||!a->strip||!a->geometry.vertices||a->geometry.points!=8)return EINVAL;
 float scale=ssx3_native_original_mul_f32(a->displacement,word_float(a->source_words[2]));
 __m128 axis=_mm_set_ps(0.0f,0.0f,0.0f,200.0f);
 __m128 strength=_mm_mul_ps(axis,_mm_set1_ps(scale));
 struct ssx3_grid_class9_tuning *t=ssx3_grid_class9_process_tuning();
 for(size_t i=0;i<8;i++){
  float offset[4];_mm_storeu_ps(offset,_mm_mul_ps(strength,_mm_set1_ps(t->wave[i])));
  for(unsigned side=0;side<2;side++)for(unsigned k=0;k<3;k++){
   float base=a->geometry.vertices[i+side*8][k];
   if(side==0||a->source_words[1]==1)base=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(offset[k]),base));
   a->positions[(i+side*8)*3+k]=base;
  }
 }
 return ssx3_native_mesh_strip_update_positions(a->strip,a->positions,sizeof a->positions)?0:EIO;
}
static int init_geometry(struct ssx3_grid_class9_actor *a,const struct ssx3_grid_object_quad *q)
{
 int e=ssx3_grid_deform_geometry_open(&a->geometry,q,8);if(e)return e;
 /* 1DF8B0 spills each color difference before the loop, then multiplies
  * by the integer index before 1/7, retaining PC24 until the final add.
  * The class5 owner instead multiplies by step before index. */
 for(unsigned side=0;side<2;side++)for(unsigned k=1;k<4;k++){
  unsigned from=2*side,to=from+1;
  float difference=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(q->color[to][k],q->color[from][k]));
  for(unsigned i=0;i<8;i++){double value=ssx3_native_pc24_mul_pair_extended(difference,ssx3_native_original_i32_f32((int32_t)i));
   value=ssx3_native_pc24_mul_extended(value,0x1.24924ap-3f);
   a->geometry.color[i+side*8][k]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(value,q->color[from][k]));}
 }
 if(!ssx3_renderer_create_mesh_strip(a->render->renderer,8,2,&a->strip))return EIO;
 for(size_t i=0;i<16;i++)for(unsigned k=0;k<3;k++)a->positions[3*i+k]=a->geometry.vertices[i][k];
 if(!ssx3_native_mesh_strip_update_all(a->strip,a->positions,sizeof a->positions,&a->geometry.color[0][0],16*4*sizeof(float),&a->geometry.uv[0][0],16*2*sizeof(float)))return EIO;
 return publish(a);
}
int ssx3_grid_class9_restore_stream(struct ssx3_grid_class9_actor **out,struct ssx3_grid_world *world,
 struct ssx3_grid_actor_process *actors,unsigned bucket,struct ssx3_render_world *render,struct ssx3_wscript_process *script,
 const void *data,size_t size,size_t *consumed)
{
 if(!out||*out||!world||!world->world||!render||world->world!=render||world->closing||!actors||!actors->changes||!render->renderer||!script||!data||!consumed)return EINVAL;
 *consumed=0;
 if(!script->map_process||!script->map_process->parent||
    &script->map_process->parent->grid.world!=world||script->map_process->parent->grid.process!=render)return ENODATA;
 if(size<52)return EINVAL;const unsigned char *b=data;
 uint32_t type=read32(b),id=read32(b+4),selector=read32(b+8),flags=read32(b+12);
 if((type&0xffffu)!=9)return EINVAL;
 unsigned category=(unsigned char)selector;size_t index=selector>>8;
 struct ssx3_world_resource_collection *c=category==255?world->shared:(category<world->category_count?world->categories[category]:NULL);
 if(!c||!c->slots[3]||index>=c->count[3]||!c->slots[3][index].object)return ENODEV;
 struct ssx3_grid_object *object=c->slots[3][index].object;
 if(object->retired||object->actor)return EBUSY;
 struct ssx3_grid_object_quad q;int e=ssx3_grid_object_read_quad(object,0,&q);if(e)return e;
 struct ssx3_grid_class9_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 e=ssx3_wscript_actor_acquire(script);if(e){free(a);return e;}a->script=script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(script);free(a);return EBUSY;}
 a->object=object;a->world=world;a->render=render;a->object_selector=selector;a->object_flags=flags;*out=a;
 e=ssx3_grid_actor_process_restore(actors,&a->actor,bucket,9,id);if(e)goto fail;
 a->actor.kind=SSX3_GRID_ACTOR_CLASS9;a->actor.class9=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;
 a->actor.bound=1;a->actor.source_flags=(unsigned short)(type>>16);object->actor=&a->actor;
 uint32_t old=object->draw.lighting_subject.flags;
 object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);
 for(unsigned i=0;i<4;i++)a->source_words[i]=read32(b+16+i*4);
 a->displacement=word_float(read32(b+32));a->motion.amplitude=word_float(read32(b+36));a->motion.velocity=word_float(read32(b+40));
 uint32_t x=read32(b+44);memcpy(&a->motion.left_countdown,&x,4);x=read32(b+48);memcpy(&a->motion.right_countdown,&x,4);
 /* 1DF8B0 resets neighbors and publishes the object's real flag bits. */
 object->draw.lighting_subject.flags=(object->draw.lighting_subject.flags&~2u)|4u;
 object->spatial.kind=object->draw.lighting_subject.flags;
 e=init_geometry(a,&q);if(e)goto fail;*consumed=52;return 0;
fail:a->failure=e;return e;
}
/* 1E03A0: declared caller inputs are the live object, four game words and
 * the actual impact record. 1DF8B0 clears both neighbor pointers; they are
 * checked after the initial impulse exactly as in the source constructor. */
int ssx3_grid_class9_open_impact(struct ssx3_grid_class9_actor **out,
 const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_object *object,
 const uint32_t words[4],const struct ssx3_player_impact *impact)
{
 if(!out||*out||!s||!s->world||!s->world->world||s->world->closing||!s->actors||!s->actors->changes||
    !s->render||s->world->world!=s->render||!s->render->renderer||!s->script||!object||!words||!impact)return EINVAL;
 if(!s->script->map_process||!s->script->map_process->parent||
    &s->script->map_process->parent->grid.world!=s->world||s->script->map_process->parent->grid.process!=s->render)return ENODATA;
 if(object->retired||object->actor)return EBUSY;
 uint32_t selector=object->draw.lighting_subject.handle;unsigned category=(unsigned char)selector;size_t index=selector>>8;
 struct ssx3_world_resource_collection *c=category==255?s->world->shared:
  category<s->world->category_count?s->world->categories[category]:NULL;
 if(!c||!c->slots[3]||index>=c->count[3]||c->slots[3][index].object!=object)return ENODATA;
 struct ssx3_grid_object_quad q;int e=ssx3_grid_object_read_quad(object,0,&q);if(e)return e;
 struct ssx3_grid_class9_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 e=ssx3_wscript_actor_acquire(s->script);if(e){free(a);return e;}a->script=s->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}
 a->object=object;a->world=s->world;a->render=s->render;a->object_selector=selector;*out=a;
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,9);if(e)goto fail;
 a->actor.kind=SSX3_GRID_ACTOR_CLASS9;a->actor.class9=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;
 a->actor.bound=1;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto fail;}
 memcpy(a->source_words,words,sizeof a->source_words);a->source_words[0]=UINT32_MAX;
 object->draw.lighting_subject.flags=(object->draw.lighting_subject.flags&~2u)|4u;
 object->spatial.kind=object->draw.lighting_subject.flags;
 e=init_geometry(a,&q);if(e)goto fail;
 float axis[4];ssx3_native_project_vector(axis,s->render->unit_axes[0],object->draw.lighting_subject.transform);
 __m128 v=_mm_loadu_ps(axis),square=_mm_mul_ps(v,v);
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 __m128 inverse=_mm_rsqrt_ps(square);
 __m128 factor=_mm_sub_ps(_mm_loadu_ps(s->render->normalization_refinement),_mm_mul_ps(_mm_mul_ps(square,inverse),inverse));
 v=_mm_mul_ps(_mm_mul_ps(_mm_mul_ps(factor,inverse),_mm_loadu_ps(s->render->normalization_half)),v);
 v=_mm_mul_ps(v,_mm_loadu_ps(impact->origin));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));float dot=_mm_cvtss_f32(v);
 float magnitude=word_float(float_word(impact->strength)&UINT32_C(0x7fffffff));
 double product=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(magnitude),dot);
 float impulse=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(product,0.001f));
 ssx3_grid_class9_impulse(&a->motion,impulse);
 if(a->left){e=ssx3_grid_class9_propagate(a,a->left,1);if(e)goto fail;}
 if(a->right){e=ssx3_grid_class9_propagate(a,a->right,0);if(e)goto fail;}
 return 0;
fail:a->failure=e;return e;
}
/* 1DFFB0 is reached by a real existing Fence's 1E0130 propagation. */
static int spawn_neighbor(struct ssx3_grid_class9_actor *source,struct ssx3_grid_object *object,float impulse)
{
 uint32_t selector=object->draw.lighting_subject.handle;unsigned category=(unsigned char)selector;size_t index=selector>>8;
 struct ssx3_world_resource_collection *c=category==255?source->world->shared:
  category<source->world->category_count?source->world->categories[category]:NULL;
 if(!c||!c->slots[3]||index>=c->count[3]||c->slots[3][index].object!=object)return ENODATA;
 struct ssx3_grid_object_quad q;int e=ssx3_grid_object_read_quad(object,0,&q);if(e)return e;
 struct ssx3_grid_class9_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 e=ssx3_wscript_actor_acquire(source->script);if(e){free(a);return e;}a->script=source->script;
 if(!ssx3_grid_object_query_retain(object)){ssx3_wscript_actor_release(a->script);free(a);return EBUSY;}
 a->object=object;a->world=source->world;a->render=source->render;a->object_selector=selector;
 e=ssx3_grid_actor_process_construct(source->actor.process,&a->actor,1,9);if(e){ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.kind=SSX3_GRID_ACTOR_CLASS9;a->actor.class9=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;a->actor.bound=1;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){e=ssx3_grid_actor_change_enqueue(a->actor.process->changes,object);if(e)goto fail;}
 memcpy(a->source_words,source->source_words,sizeof a->source_words);a->source_words[0]=UINT32_MAX;
 object->draw.lighting_subject.flags=(object->draw.lighting_subject.flags&~2u)|4u;object->spatial.kind=object->draw.lighting_subject.flags;
 e=init_geometry(a,&q);if(e)goto fail;
 ssx3_grid_class9_impulse(&a->motion,impulse);a->motion.left_countdown=a->motion.right_countdown=4;return 0;
fail:a->failure=e;return e;
}
/* 1E0130 never searches for a neighbor: its caller supplies the actual
 * World object read from the source actor's own neighbor pointer. */
int ssx3_grid_class9_propagate(struct ssx3_grid_class9_actor *a,struct ssx3_grid_object *target,int side)
{
 if(!a||!a->actor.bound)return EINVAL;if(a->retiring)return EBUSY;if(a->failure)return a->failure;
 if(!a->strip||!target)return 0;
 enum ssx3_numeric_order v=ssx3_native_original_compare_f32(a->motion.velocity,0.0f);
 float factor=v==SSX3_NUM_LESS?0.4f:-0.4f;
 float impulse=ssx3_native_original_mul_f32(a->motion.amplitude,factor);
 float magnitude=word_float(float_word(impulse)&UINT32_C(0x7fffffff));
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(magnitude,0.25f);
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)return 0;
 struct ssx3_grid_actor *other=target->actor;
 if(!other)return spawn_neighbor(a,target,impulse);
 if(other->source_class!=9)return 0;
 if(other->kind!=SSX3_GRID_ACTOR_CLASS9||!other->class9)return ENOTSUP;
 struct ssx3_grid_object *neighbor=side?a->left:a->right;
 if(!neighbor||!neighbor->actor)return 0;
 if(neighbor->actor->kind!=SSX3_GRID_ACTOR_CLASS9||!neighbor->actor->class9)return ENOTSUP;
 struct ssx3_grid_class9_actor *n=neighbor->actor->class9;
 if(n->retiring)return EBUSY;if(n->failure)return n->failure;
 ssx3_grid_class9_impulse(&n->motion,impulse);
 int *countdown=side?&n->motion.left_countdown:&n->motion.right_countdown;
 if(!*countdown)*countdown=4;return 0;
}
int ssx3_grid_class9_notify(struct ssx3_grid_class9_actor *a,const struct ssx3_player_impact *impact)
{if(!a||!impact||!a->actor.bound)return EINVAL;if(a->retiring)return EBUSY;if(a->failure)return a->failure;ssx3_grid_class9_notify_motion(&a->motion,impact);return 0;}
int ssx3_grid_class9_frame(struct ssx3_grid_class9_actor *a,int *finished)
{
 if(!a||!finished||!a->actor.bound)return EINVAL;*finished=0;if(a->retiring)return EBUSY;if(a->failure)return a->failure;
 if(a->motion.left_countdown>0&&!--a->motion.left_countdown){int e=ssx3_grid_class9_propagate(a,a->left,1);if(e){a->failure=e;return e;}}
 if(a->motion.right_countdown>0&&!--a->motion.right_countdown){int e=ssx3_grid_class9_propagate(a,a->right,0);if(e){a->failure=e;return e;}}
 float p=ssx3_native_original_add_f32(a->displacement,a->motion.velocity);a->displacement=p;
 uint32_t bits=float_word(p)&UINT32_C(0x7fffffff);float magnitude=word_float(bits);
 if(ssx3_native_original_compare_f32(a->motion.amplitude,0.01f)==SSX3_NUM_LESS&&ssx3_native_original_compare_f32(magnitude,0.01f)==SSX3_NUM_LESS){*finished=1;return 0;}
 enum ssx3_numeric_order sign=ssx3_native_original_compare_f32(a->motion.velocity,0.0f);
 float bound=a->motion.amplitude;
 if(sign==SSX3_NUM_LESS||sign==SSX3_NUM_UNORDERED){float negative=-bound;enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p,negative);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL){a->displacement=negative;a->motion.amplitude=ssx3_native_original_mul_f32(bound,0.5f);a->motion.velocity=ssx3_native_original_mul_f32(a->motion.amplitude,0.1f);}}
 else {enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p,bound);
  if(order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL){a->displacement=bound;a->motion.amplitude=ssx3_native_original_mul_f32(bound,0.5f);a->motion.velocity=ssx3_native_original_mul_f32(a->motion.amplitude,-0.1f);}}
 int e=publish(a);if(e)a->failure=e;return e;
}
/* 1DFE20 passes object+98 (model) to the factory drawable +1C adapter.
 * 1C2370 reads the first material texture word, then dispatches +18. */
/* 1D64F0(1) consults the actual object-finish script before base flags
 * and virtual destruction. Keep the actor alive during script re-entry. */
int ssx3_grid_class9_finish(struct ssx3_grid_class9_actor *a)
{
 if(!a||!a->actor.bound||!a->script)return EINVAL;
 if(!ssx3_scene_spatial_lifetime_retain(&a->lifetime))return EBUSY;
 int handled=0,e=ssx3_wscript_object_controller_finish(a->script,a->object,&handled);
 if(e&&a->actor.bound)a->failure=e;
 if(!e&&!handled&&a->actor.bound){e=ssx3_grid_actor_base_finish_flags(&a->actor,0);
  if(!e){struct ssx3_grid_class9_actor *owner=a;e=ssx3_grid_class9_close(&owner);}}
 ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;
}
int ssx3_grid_class9_draw(struct ssx3_grid_class9_actor *a,struct ssx3_renderer *r,
 struct ssx3_patch_source_world *world)
{
 if(!a||!a->actor.bound||!r||!world)return EINVAL;if(a->retiring)return EBUSY;if(a->failure)return a->failure;
 if(!a->object||!a->script||!a->script->map_process||!a->script->map_process->parent)return ENODATA;
 struct ssx3_grid_object *o=a->object;unsigned section=(o->key>>8)&255u;int16_t group=(int16_t)(o->key>>16);
 if(section!=255){struct ssx3_native_grid_actor *grid=&a->script->map_process->parent->grid;
  if(!grid->sections.sections||grid->sections.scheduler!=&grid->scheduler||!grid->scheduler.descriptor)return ENODATA;
  if(section>=grid->scheduler.descriptor->section_count)return ERANGE;
  if(grid->sections.sections[section].state!=6)return 0;
  if(!grid->scheduler.groups)return ENODATA;if(group<0||(size_t)group>=grid->scheduler.descriptor->group_count)return ERANGE;
  if(grid->scheduler.groups[group].state!=3)return 0;}
 if(!r->owner||r->owner->world!=a->render||!r->camera_matrix||!r->current_draw_state)return ENODATA;
 float matrix[16];memcpy(matrix,r->first_transform,sizeof matrix);ssx3_native_matrix_multiply(matrix,r->camera_matrix);
 if(ssx3_native_box_visibility(o->box.minimum,o->box.maximum,matrix)==1)return 0;
 if(!ssx3_renderer_state_scope_available(r))return EBUSY;
 struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;
 r->current_draw_state->raster=(r->current_draw_state->raster&~0x68u)|0x14u;
 int e=0;
 if(a->strip){
  if(a->strip->renderer!=r)e=EINVAL;
  else if(!o->model||!o->model->binding_count||!o->model->bindings||!o->model->bindings[0])e=ENODATA;
  else if(!ssx3_patch_model_crowd_binding_ready(o->model))e=EBUSY;
  else {ssx3_native_mesh_strip_draw(a->strip,o->model->bindings[0]->texture[0],o->draw.lighting_subject.transform,NULL);
   if(ssx3_renderer_has_error(r))e=r->native_error?r->native_error:EIO;}
 }else if(!ssx3_grid_object_draw(o,r,world,NULL,0,NULL,0,NULL))e=EIO;
 r->current_draw_state=saved;return e;
}
int ssx3_grid_class9_write_stream(const struct ssx3_grid_class9_actor *a,void *data,size_t size,size_t *written)
{
 if(!a||!a->actor.bound||!data||!written)return EINVAL;*written=0;if(a->retiring)return EBUSY;if(size<52)return EINVAL;
 if(!a->world||!a->world->world||a->world->closing)return ENODATA;
 unsigned category=(unsigned char)a->object_selector;size_t index=a->object_selector>>8;
 struct ssx3_world_resource_collection *c=category==255?a->world->shared:
  category<a->world->category_count?a->world->categories[category]:NULL;
 if(!c||!c->slots[3]||index>=c->count[3]||c->slots[3][index].object!=a->object)return ENODATA;
 unsigned char *b=data;write32(b,9u|((uint32_t)a->actor.source_flags<<16));write32(b+4,a->actor.source_id);
 write32(b+8,a->object_selector);write32(b+12,a->object->draw.lighting_subject.flags);
 for(unsigned i=0;i<4;i++)write32(b+16+i*4,a->source_words[i]);
 write32(b+32,float_word(a->displacement));write32(b+36,float_word(a->motion.amplitude));write32(b+40,float_word(a->motion.velocity));
 uint32_t x;memcpy(&x,&a->motion.left_countdown,4);write32(b+44,x);memcpy(&x,&a->motion.right_countdown,4);write32(b+48,x);*written=52;return 0;
}
int ssx3_grid_class9_close(struct ssx3_grid_class9_actor **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_grid_class9_actor *a=*slot;int admission=ssx3_grid_actor_retire_admit(&a->actor);if(admission)return admission;a->retiring=1;
 if(a->strip&&!ssx3_renderer_defer_mesh_strip(&a->strip))return EBUSY;
 ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);*slot=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return 0;
}
