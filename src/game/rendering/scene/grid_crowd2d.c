#include "rendering/scene/grid_crowd2d.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "replay/grid_replay_object.h"
#include "gameplay/session/owner.h"
#include "replay/replay_frames.h"
#include "grid/objects/object_quad.h"
#include "services/numeric/game_random.h"
#include "rendering/renderer/internal.h"
#include "rendering/frames/source.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/geometry/rotated_quad.h"
#include "rendering/commands/command_banks.h"
#include "rendering/textures/texture_table.h"
#include "audio/process/sound_process.h"
#include "audio/world/group.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/process/game_loop.h"
#include "services/process/process_callbacks.h"
#include <stdatomic.h>
#include <errno.h>
#include <limits.h>
#include <string.h>
#include <xmmintrin.h>

static int32_t frombits(uint32_t bits){int32_t x;memcpy(&x,&bits,4);return x;}
static void drop(struct ssx3_grid_crowd2d_entry *e)
{if(e->object)ssx3_grid_object_query_release(e->object);e->object=NULL;e->handle=UINT32_MAX;}
struct crowd_material_call {struct ssx3_grid_crowd2d *crowd;struct ssx3_renderer *renderer;int error;};
static void crowd_material_open_source(void *context)
{
 struct crowd_material_call *q=context;struct ssx3_grid_crowd2d *c=q->crowd;
 struct ssx3_renderer *r=q->renderer;
 if(r->owner->crowd2d_material_active||r->owner->crowd2d_model_borrowers){q->error=EBUSY;return;}
 struct ssx3_patch_material *m=&r->owner->crowd2d_material;
 memset(m,0,sizeof *m);m->binding.texture[0]=(int16_t)c->animation.texture[0];
 m->binding.texture[1]=-1;m->word4=UINT32_MAX;m->binding.flags=0x20000u;
 r->owner->crowd2d_material_active=1;c->material_owned=1;
}
static void crowd_material_admit_close_source(void *context)
{
 struct crowd_material_call *q=context;
 if(!q->crowd->animation.initialized)return;
 /* Commands capture actual image objects; patch commands also retain their
  * sampled selector until execution finishes. Preflight the whole animation
  * before removing any image, so a late-frame reader cannot leave a partial
  * close. Unrelated records and already-consumed roots are immaterial. */
 for(unsigned i=0;i<16;i++){
  int32_t id=q->crowd->animation.texture[i];
  if(id<0)continue;
  if(id>=2048){q->error=EINVAL;return;}
  struct ssx3_game_texture *t=q->renderer->textures.entry[id];
  if(t&&(t->queued_readers||t->command_readers)){q->error=EBUSY;return;}
 }
}
static void crowd_material_close_source(void *context)
{
 struct crowd_material_call *q=context;struct ssx3_grid_crowd2d *c=q->crowd;
 if(!c->material_owned)return;
 if(!q->renderer->owner->crowd2d_material_active){q->error=EINVAL;return;}
 q->renderer->owner->crowd2d_material_active=0;c->material_owned=0;
}
int ssx3_grid_crowd2d_open(struct ssx3_grid_crowd2d *c,struct ssx3_renderer *r,
 struct ssx3_native_file_channel *f,int priority,struct ssx3_native_game_process_context *process,
 struct ssx3_native_sound_process *sound,struct ssx3_game_random *random)
{
 if(!c||!r||!r->owner||!f||!random||!process||!process->frontend||!process->frontend->game_loop||!sound||c->initialized)return EINVAL;
 if(r->owner->crowd2d_material_active||r->owner->crowd2d_model_borrowers)return EBUSY;
 int committed=0;int error=ssx3_native_sound_process_acquire_world_resource_attempt(sound,&committed);
 if(!committed)return error?error:EIO;
 memset(c,0,sizeof *c);c->random=random;c->renderer=r;c->sound=sound;c->process=process;c->initialized=1;
 for(unsigned i=0;i<128;i++)c->entries[i].handle=UINT32_MAX;
 if(error)return error;
 int32_t tick=frombits(atomic_load_explicit(&process->frontend->game_loop->game_updates,memory_order_relaxed));
 for(unsigned i=0;i<128;i++)c->entries[i].handle=UINT32_MAX;
 error=ssx3_crowd2d_animation_open(&c->animation,r,f,priority,tick);if(error)return error;
 struct crowd_material_call call={.crowd=c,.renderer=r};int native=0;
 if(!ssx3_renderer_source_call(r,crowd_material_open_source,&call,&native))return native?native:EIO;
 if(call.error)return call.error;
 /* Only renderer mutation moves to Source. Keep the original constructor's
  * random draws on its serialized loading caller, after material setup. */
 for(unsigned i=0;i<128;i++)c->entries[i].remaining=(int32_t)(ssx3_game_random_next(random)%300u)+300;
 return 0;
}
/* C9170 uses object+98, which aliases the model-owned pointer array. */
int ssx3_grid_crowd2d_material(struct ssx3_grid_crowd2d *c,struct ssx3_grid_object *o,int32_t part,int32_t strip_index)
{
 if(c&&c->snapshot_active)return EBUSY;
 if(!c||!c->initialized||!c->animation.opened||!o||!o->model||!c->animation.renderer||!c->animation.renderer->owner)return EINVAL;
 const struct ssx3_patch_model *model=&o->model->model;
 /* Source signed upper bounds are no-ops; reject negative unsafe indexing. */
 if(part>=model->part_count)return 0;if(part<0||(size_t)part>=model->part_capacity||!model->groups)return ERANGE;
 const struct ssx3_patch_source_group *group=model->groups[part];if(!group)return ENODATA;
 if(strip_index>=group->draw.count)return 0;if(strip_index<0||(size_t)strip_index>=group->draw.admitted_count||!group->draw.strips||!group->draw.strips[strip_index])return ERANGE;
 int32_t binding=group->draw.strips[strip_index]->binding;
 if(binding<0||(size_t)binding>=o->model->binding_count||!o->model->bindings)return ERANGE;
 struct ssx3_patch_model_asset *asset=o->model;struct ssx3_renderer_owner *owner=c->animation.renderer->owner;
 if(!owner->crowd2d_material_active)return EBUSY;
 if(asset->crowd2d_binding_owner&&asset->crowd2d_binding_owner!=owner)return EBUSY;
 if(!asset->crowd2d_binding_owner){if(owner->crowd2d_model_borrowers==SIZE_MAX)return EOVERFLOW;
  ++owner->crowd2d_model_borrowers;asset->crowd2d_binding_owner=owner;}
 asset->bindings[binding]=&owner->crowd2d_material.binding;
 return 0;
}
static int crowd_add_at(struct ssx3_grid_crowd2d *c,struct ssx3_grid_object *o,unsigned i)
{
 if(!c||!c->initialized||!o||i>=128)return EINVAL;
 if(c->entries[i].handle!=UINT32_MAX)return EBUSY;
 struct ssx3_grid_object_quad q;int error=ssx3_grid_object_read_quad(o,0,&q);if(error)return error;
 if(!ssx3_grid_object_query_retain(o))return EBUSY;
 float p[4][4];for(unsigned j=0;j<4;j++){float local[4]={q.position[j][0],q.position[j][1],q.position[j][2],1.0f};ssx3_native_project_vector(p[j],local,o->draw.lighting_subject.transform);}
 struct ssx3_grid_crowd2d_entry *e=&c->entries[i];
 __m128 p0=_mm_loadu_ps(p[0]),p1=_mm_loadu_ps(p[1]),p2=_mm_loadu_ps(p[2]),p3=_mm_loadu_ps(p[3]);
 _mm_storeu_ps(e->base,_mm_add_ps(_mm_add_ps(p0,_mm_mul_ps(_mm_sub_ps(p3,p0),_mm_set1_ps(0.5f))),_mm_set_ps(0.0f,150.0f,0.0f,0.0f)));
 _mm_storeu_ps(e->axis1,_mm_mul_ps(_mm_sub_ps(p2,p0),_mm_set1_ps(0.45f)));
 _mm_storeu_ps(e->axis2,_mm_mul_ps(_mm_sub_ps(p1,p0),_mm_set1_ps(0.45f)));
 e->object=o;e->handle=o->draw.lighting_subject.handle;return 0;
}
int ssx3_grid_crowd2d_add(struct ssx3_grid_crowd2d *c,struct ssx3_grid_object *o)
{
 if(!c||!c->initialized||!o)return EINVAL;
 if(c->snapshot_active)return EBUSY;
 unsigned i=0;while(i<64&&c->entries[i].handle!=UINT32_MAX)++i;if(i==64)return 0;
 return crowd_add_at(c,o,i);
}
static int crowd_restart(struct ssx3_grid_crowd2d *c)
{
 if(!c||!c->initialized||!c->random)return EINVAL;
 for(unsigned i=0;i<128;i++)if(c->entries[i].handle!=UINT32_MAX)drop(&c->entries[i]);
 memset(c->entries,0,sizeof c->entries);c->action=0;c->cursor=0;
 for(unsigned i=0;i<128;i++){c->entries[i].handle=UINT32_MAX;c->entries[i].remaining=(int32_t)(ssx3_game_random_next(c->random)%300u)+300;}
 memset(c->particles,0,sizeof c->particles);return 0;
}
int ssx3_grid_crowd2d_restart(struct ssx3_grid_crowd2d *c)
{
 if(c&&c->snapshot_active)return EBUSY;
 return crowd_restart(c);
}
int ssx3_grid_crowd2d_remove(struct ssx3_grid_crowd2d *c,uint32_t handle)
{if(!c||!c->initialized)return EINVAL;if(c->snapshot_active)return EBUSY;for(unsigned i=0;i<64;i++)if(c->entries[i].handle==handle){drop(&c->entries[i]);break;}return 0;}
int ssx3_grid_crowd2d_remove_category(struct ssx3_grid_crowd2d *c,uint8_t category)
{if(!c||!c->initialized)return EINVAL;if(c->snapshot_active)return EBUSY;for(unsigned i=0;i<128;i++)if(c->entries[i].handle!=UINT32_MAX&&(uint8_t)c->entries[i].handle==category)drop(&c->entries[i]);return 0;}
static float random_signed(struct ssx3_game_random *r)
{
 uint32_t bits=(ssx3_game_random_next(r)&0x7fffffu)|0x3f800000u;float v;memcpy(&v,&bits,4);
 double a=ssx3_native_pc24_sub_extended(v,1.0f);a=ssx3_native_pc24_add_registers(a,a);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(a,1.0f));
}
int ssx3_grid_crowd2d_frame_at(struct ssx3_grid_crowd2d *c,int32_t tick)
{
 if(c&&c->snapshot_active)return EBUSY;
 if(!c||!c->initialized||!c->animation.opened||!c->sound||!c->sound->published||!c->process||!c->process->frontend||!c->process->frontend->game_loop)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(c->sound->callbacks))return EPERM;
 int error=ssx3_crowd2d_animation_tick(&c->animation,tick);if(error)return error;
 c->animation.renderer->owner->crowd2d_material.binding.texture[0]=(int16_t)c->animation.texture[c->animation.frame];
 struct ssx3_sound_event_owner *events=&c->sound->published->events;
 int32_t action=0;
 /* 100C00 compares signed index 0 with Source +18 before +1C. */
 if(events->event_group_count>0){
  struct ssx3_world_audio_group_owner *groups=events->event_groups;
  if(!groups||!groups->count||!groups->groups)return ENODATA;
  action=groups->groups[0].action;
 }
 for(unsigned i=0;i<40;i++)if(c->particles[i].life>0)--c->particles[i].life;
 int32_t magnitude=action<0?frombits(0u-(uint32_t)action):action;
 c->action=magnitude;
 int32_t decrement=frombits((uint32_t)magnitude*10u+4u);
 for(unsigned i=0;i<128;i++){
  struct ssx3_grid_crowd2d_entry *e=&c->entries[i];if(e->handle==UINT32_MAX)continue;
  e->remaining=frombits((uint32_t)e->remaining-(uint32_t)decrement);if(e->remaining>0)continue;
  float a=random_signed(c->random),b=random_signed(c->random);
  __m128 x=_mm_add_ps(_mm_loadu_ps(e->base),_mm_mul_ps(_mm_loadu_ps(e->axis1),_mm_set1_ps(b)));
  x=_mm_add_ps(x,_mm_mul_ps(_mm_loadu_ps(e->axis2),_mm_set1_ps(a)));
  struct ssx3_grid_crowd2d_particle *p=&c->particles[c->cursor];_mm_storeu_ps(p->position,x);p->life=3;c->cursor=(c->cursor+1)%40;
  e->remaining=(int32_t)(ssx3_game_random_next(c->random)%300u)+300;
 }
 return 0;
}
int ssx3_grid_crowd2d_frame(struct ssx3_grid_crowd2d *c)
{
 if(!c||!c->process||!c->process->frontend||!c->process->frontend->game_loop)return EINVAL;
 int32_t tick=frombits(atomic_load_explicit(&c->process->frontend->game_loop->game_updates,memory_order_relaxed));
 return ssx3_grid_crowd2d_frame_at(c,tick);
}
int ssx3_grid_crowd2d_draw(struct ssx3_grid_crowd2d *c,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(c&&c->snapshot_active)return EBUSY;
 if(!c||!r||!banks||!c->animation.opened||!r->globals||!r->current_draw_state)return EINVAL;
 int32_t texture;int error=ssx3_crowd2d_animation_texture(&c->animation,&texture);if(error)return error;
 struct ssx3_render_state *saved=r->current_draw_state;
 if(!ssx3_renderer_state_scope_available(r))return EBUSY;
 int pushed=0;const float extent[2]={100,100},uv0[2]={0,0},uv1[2]={1,1},color[4]={1,1,1,1};
 for(unsigned i=0;i<40;i++)if(c->particles[i].life>0){
  if(!pushed){struct ssx3_render_state *next=saved+1;*next=r->globals->default_state;r->current_draw_state=next;
   next->texture_id[0]=(int16_t)texture;next->flags|=3u;next->raster|=0x20000u;next->raster&=0xffe3ffffu;next->raster&=0xfffe7fffu;
   next->raster=(next->raster&0xffff8a7fu)|0xa00u;next->sort_mode=(next->sort_mode&0xfdffffffu)|0x1000000u;
   next->sort_mode&=0xff00001fu;next->sort_mode=(next->sort_mode&0x03ffffffu)|0x10000000u;
   next->raster=(next->raster&0xffffff9fu)|0x1cu;pushed=1;}
  struct ssx3_rotated_quad_input q={.center=c->particles[i].position,.extent=extent,.uv0=uv0,.uv1=uv1,.color=color};
  ssx3_native_produce_quad(r,banks,&q);if(ssx3_renderer_has_error(r)){error=EIO;break;}
 }
 r->current_draw_state=saved;return error;
}
int ssx3_grid_crowd2d_close(struct ssx3_grid_crowd2d *c,int priority)
{
 if(c&&c->snapshot_active)return EBUSY;
 if(!c)return EINVAL;if(!c->initialized)return 0;
 struct ssx3_renderer *r=c->renderer;
 if(r&&r->owner){struct crowd_material_call call={.crowd=c,.renderer=r};int native=0;
  if(!ssx3_renderer_source_call(r,crowd_material_admit_close_source,&call,&native))return native?native:EIO;
  if(call.error)return call.error;
 }
 for(unsigned i=0;i<128;i++)if(c->entries[i].handle!=UINT32_MAX)drop(&c->entries[i]);
 int error=ssx3_crowd2d_animation_close(&c->animation,priority);if(error)return error;
 if(c->material_owned){struct crowd_material_call call={.crowd=c,.renderer=r};int native=0;
  if(!ssx3_renderer_source_call(r,crowd_material_close_source,&call,&native))return native?native:EIO;
  if(call.error)return call.error;
 }
 int committed=0;error=ssx3_native_sound_process_release_world_resource_attempt(c->sound,&committed);
 if(committed)memset(c,0,sizeof *c);return error;
}

int ssx3_grid_crowd2d_snapshot_write(struct ssx3_grid_crowd2d *c,struct ssx3_replay_frame *f)
{
 if(!c||!c->initialized||!f)return EINVAL;
 if(c->snapshot_active)return EBUSY;
 unsigned char bytes[512];
 for(unsigned i=0;i<128;i++){
  uint32_t key=c->entries[i].handle;
  bytes[4*i]=(unsigned char)key;bytes[4*i+1]=(unsigned char)(key>>8);
  bytes[4*i+2]=(unsigned char)(key>>16);bytes[4*i+3]=(unsigned char)(key>>24);
 }
 return ssx3_replay_frame_write(f,bytes,sizeof bytes);
}
int ssx3_grid_crowd2d_snapshot_clear(struct ssx3_grid_crowd2d *c)
{
 if(!c||!c->initialized)return EINVAL;if(c->snapshot_active)return EBUSY;
 for(unsigned i=0;i<128;i++)if(c->entries[i].handle!=UINT32_MAX)drop(&c->entries[i]);
 return 0;
}
int ssx3_grid_crowd2d_snapshot_prepare(struct ssx3_grid_crowd2d_restore *r,struct ssx3_grid_crowd2d *c,
 struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool **objects,struct ssx3_replay_frame *f)
{
 if(!r||!c||!c->initialized||!c->random||!world||!world->world||world->closing||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(r->stage||c->snapshot_active)return EBUSY;
 r->crowd=c;r->world=world;r->objects=objects;r->frame=f;c->snapshot_active=1;r->stage=1;
 int e=crowd_restart(c);if(e)return r->error=e;r->stage=2;
 unsigned char bytes[512];e=ssx3_replay_frame_read(f,bytes,sizeof bytes);if(e)return r->error=e;
 for(unsigned i=0;i<128;i++){const unsigned char *p=bytes+4*i;
  r->handles[i]=(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
 r->stage=3;return 0;
}
int ssx3_grid_crowd2d_snapshot_finish(struct ssx3_grid_crowd2d_restore *r,int *completed)
{
 if(!r||!completed)return EINVAL;*completed=0;
 if(r->error)return r->error;
 if(r->stage!=3||!r->crowd||!r->crowd->snapshot_active)return EINVAL;
 struct ssx3_grid_crowd2d *c=r->crowd;
 while(r->index<128){
  uint32_t key=r->handles[r->index];
  if(key!=UINT32_MAX){
   struct ssx3_grid_object *object=ssx3_grid_replay_object(r->world,r->objects?*r->objects:NULL,key);
   if(!object)return r->error=ENODATA;
   int e=crowd_add_at(c,object,r->index);if(e)return r->error=e;
  }
  ++r->index;
 }
 c->snapshot_active=0;memset(r,0,sizeof *r);*completed=1;return 0;
}
int ssx3_grid_crowd2d_snapshot_restore(struct ssx3_grid_crowd2d_restore *r,struct ssx3_grid_crowd2d *c,
 struct ssx3_grid_world *world,struct ssx3_replay_frame *f,int *completed)
{
 if(!r||!completed)return EINVAL;*completed=0;
 if(r->stage&&(r->crowd!=c||r->world!=world||r->frame!=f))return EBUSY;
 if(!r->stage){struct ssx3_grid_dynamic_object_pool **objects=c&&c->process&&c->process->gameplay?&c->process->gameplay->dynamic_objects:NULL;
  int e=ssx3_grid_crowd2d_snapshot_prepare(r,c,world,objects,f);if(e)return e;}
 return ssx3_grid_crowd2d_snapshot_finish(r,completed);
}
int ssx3_grid_crowd2d_snapshot_abort_continue(struct ssx3_grid_crowd2d_restore *r,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!r||!r->stage||!r->crowd||!r->crowd->snapshot_active)return EINVAL;out->operation_error=r->error;
 struct ssx3_grid_crowd2d *c=r->crowd;
 for(unsigned i=0;i<128;i++)if(c->entries[i].handle!=UINT32_MAX)drop(&c->entries[i]);
 c->snapshot_active=0;memset(r,0,sizeof *r);out->completed=1;return 0;
}
int ssx3_grid_crowd2d_snapshot_abort(struct ssx3_grid_crowd2d_restore *r)
{struct ssx3_sound_cancel_outcome out={0};int error=ssx3_grid_crowd2d_snapshot_abort_continue(r,&out);return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;}
