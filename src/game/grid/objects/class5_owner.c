#include "grid/actors/actor_timing.h"
#include "grid/objects/class5_owner.h"
#include "player/physics/step_time.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/actors/actor_process.h"
#include "grid/actors/actor_change_queue.h"
#include "grid/objects/object_quad.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "services/process/game_process_context.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "scene/mesh/strip_producer.h"
#include "replay/replay_frames.h"
#include "replay/grid_replay_object.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static float quad_length(const struct ssx3_grid_object_quad *q)
{
 float d[3];for(unsigned k=0;k<3;k++)d[k]=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_extended(q->position[1][k],q->position[0][k]));
 double sum=ssx3_native_pc24_add_registers(ssx3_native_pc24_mul_pair_extended(d[0],d[0]),ssx3_native_pc24_mul_pair_extended(d[1],d[1]));
 sum=ssx3_native_pc24_add_registers(sum,ssx3_native_pc24_mul_pair_extended(d[2],d[2]));
 float stored=ssx3_native_pc24_store_extended(sum);return ssx3_native_pc24_store_extended(ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_load_extended(stored)));
}
static void destroy(void *p)
{
 struct ssx3_grid_class5_actor *a=p;ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 if(a->object)ssx3_grid_object_query_release(a->object);
 ssx3_grid_deform_geometry_close(&a->geometry);ssx3_grid_deform_segments_close(&a->segments);free(a->packed_positions);free(a);
}
static int move_box(struct ssx3_grid_class5_actor *a,const struct ssx3_scene_spatial_box *next)
{
 if(!a->object||!a->scene||!a->box_live||a->detached)return EINVAL;
 struct ssx3_scene_spatial_box old=a->box;int removed=0;++a->scene->revision;
 if(!ssx3_scene_spatial_move(a->scene->roots,&a->object->spatial,0,&old,next,&removed)){
  if(removed){a->object->registered=0;a->detached=1;}return EIO;}
 a->box=*next;return 0;
}
static int publish(struct ssx3_grid_class5_actor *a)
{
 struct ssx3_scene_spatial_box next;
 int e=ssx3_grid_deform_geometry_update(&a->geometry,&a->segments,a->edge20,a->edge30,
  a->object->draw.lighting_subject.transform,a->render,&next,a->packed_positions);if(e)return e;
 e=move_box(a,&next);if(e)return e;
 if(!ssx3_native_mesh_strip_update_positions(a->strip,a->packed_positions,a->geometry.points*2*3*sizeof(float)))return EIO;
 return 0;
}
static int build_geometry(struct ssx3_grid_class5_actor *a,const struct ssx3_grid_object_quad *q,int32_t count)
{
 struct ssx3_grid_object *object=a->object;
 int e=ssx3_grid_deform_geometry_open(&a->geometry,q,count);if(e)return e;
 size_t vertices=a->geometry.points*2;
 if(vertices>SIZE_MAX/(3*sizeof(float)))return EOVERFLOW;
 a->packed_positions=malloc(vertices*3*sizeof(float));if(!a->packed_positions)return ENOMEM;
 if(!ssx3_renderer_create_mesh_strip(a->render->renderer,count,2,&a->strip))return EIO;
 for(size_t i=0;i<vertices;i++)for(unsigned k=0;k<3;k++)a->packed_positions[3*i+k]=a->geometry.vertices[i][k];
 if(!ssx3_native_mesh_strip_update_all(a->strip,a->packed_positions,vertices*3*sizeof(float),
   &a->geometry.color[0][0],vertices*4*sizeof(float),&a->geometry.uv[0][0],vertices*2*sizeof(float)))return EIO;
 a->box=object->box;a->box.minimum[3]=a->box.maximum[3]=1.0f;a->box_live=1;
 struct ssx3_scene_spatial_box expanded=a->box;
 for(unsigned k=0;k<3;k++){expanded.minimum[k]=ssx3_native_original_sub_f32(expanded.minimum[k],100.0f);expanded.maximum[k]=ssx3_native_original_add_f32(expanded.maximum[k],100.0f);}
 return move_box(a,&expanded);
}
int ssx3_grid_class5_open(struct ssx3_grid_class5_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_class5_parameters *p)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->scene||!s->process||!s->render||!s->render->renderer||!object||object->actor||!p)return EINVAL;
 int e=ssx3_grid_deform_geometry_count(p->count);if(e)return e;struct ssx3_grid_object_quad q;e=ssx3_grid_object_read_quad(object,0,&q);if(e)return e;
 struct ssx3_grid_class5_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 if(!ssx3_grid_object_query_retain(object)){free(a);return EBUSY;}
 a->object=object;a->scene=s->scene;a->render=s->render;a->process=s->process;*out=a;
 a->replay_tail[0]=UINT32_C(0x42c80000);a->replay_tail[1]=12;
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,5);
 if(e){*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.kind=SSX3_GRID_ACTOR_CLASS5;a->actor.class5=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;a->actor.bound=1;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto fail;}
 struct ssx3_grid_deform_parameters values;memcpy(values.value,p->value,sizeof values.value);values.count=p->count;
 e=ssx3_grid_deform_segments_open(&a->segments,&values,quad_length(&q),s->render->zero_vector);if(e)goto fail;
 e=build_geometry(a,&q,p->count);if(e)goto fail;
 e=ssx3_grid_deform_geometry_seed(&a->geometry,&a->segments,a->edge20,a->edge30);if(e)goto fail;
 e=publish(a);if(e)goto fail;
 uint32_t flags=(object->draw.lighting_subject.flags&~0x22u)|0x44u;
 object->draw.lighting_subject.flags=flags;object->spatial.kind=flags;return 0;
 fail:a->failure=e;return e; /* caller retains the real partial owner for close */
}
int ssx3_grid_class5_frame(struct ssx3_grid_class5_actor *a)
{
 if(!a||!a->actor.bound)return EINVAL;if(a->retiring)return EBUSY;if(a->failure)return a->failure;
 if(a->actor.contact_rate&&a->actor.contact_rate!=60)return EBUSY;
 int32_t frequency;int e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)return e;
 e=ssx3_grid_deform_segments_frame(&a->segments,frequency,a->render->zero_vector);if(!e){a->actor.contact_rate=0;e=publish(a);}
 if(e)a->failure=e;return e;
}
int ssx3_grid_class5_frame_time(struct ssx3_grid_class5_actor *a,const struct ssx3_player_step_time *time)
{
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 if(!a||!a->actor.bound)return EINVAL;if(a->retiring)return EBUSY;if(a->failure)return a->failure;
 if(time->rate==90&&(!a->actor.process||a->actor.process->physics_rate!=90||!a->actor.process->physics_running))return EBUSY;
 if(a->actor.contact_rate&&a->actor.contact_rate!=time->rate)return EBUSY;
 e=ssx3_grid_deform_segments_frame_time(&a->segments,time,a->render->zero_vector);if(!e){a->actor.contact_rate=0;e=publish(a);}
 if(e)a->failure=e;return e;
}
int ssx3_grid_class5_close(struct ssx3_grid_class5_actor **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_grid_class5_actor *a=*slot;int admission=ssx3_grid_actor_retire_admit(&a->actor);if(admission)return admission;a->retiring=1;
 if(a->strip&&!ssx3_renderer_defer_mesh_strip(&a->strip))return EBUSY;
 if(a->box_live){
  if(a->detached){if(!ssx3_scene_spatial_insert(a->scene->roots,&a->object->spatial,0,&a->object->box))return ENOMEM;
   a->object->registered=1;a->detached=0;++a->scene->revision;}
  else {struct ssx3_scene_spatial_box next=a->object->box;next.minimum[3]=next.maximum[3]=1.0f;int e=move_box(a,&next);if(e)return e;}
  a->box_live=0;
 }
 ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);
 struct ssx3_grid_object *object=a->object;a->object=NULL;ssx3_grid_object_query_release(object);*slot=NULL;
 ssx3_scene_spatial_lifetime_release(&a->lifetime);return 0;
}
int ssx3_grid_script_create_class5(const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_object *current,const struct ssx3_grid_class5_parameters *p)
{
 if(!s||!s->world||!p)return EINVAL;struct ssx3_grid_object *object=current;
 if(p->target!=-1){uint32_t key;memcpy(&key,&p->target,4);unsigned category=(unsigned char)key;size_t index=key>>8;
  struct ssx3_world_resource_collection *c=category==255?s->world->shared:category<s->world->category_count?s->world->categories[category]:NULL;
  object=c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;}
 if(!object)return 0;if(object->actor){struct ssx3_grid_actor *old=object->actor;
  if(old->source_class==5||old->source_class==6||old->source_class==9||old->source_class==22)return 0;
  int e=ssx3_grid_actor_retire(old);if(e)return e;}
 struct ssx3_grid_class5_actor *a=NULL;return ssx3_grid_class5_open(&a,s,object,p);
}

static uint32_t replay_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void replay_put(unsigned char *p,uint32_t word)
{p[0]=(unsigned char)word;p[1]=(unsigned char)(word>>8);p[2]=(unsigned char)(word>>16);p[3]=(unsigned char)(word>>24);}
int ssx3_grid_class5_replay_write(const struct ssx3_grid_class5_actor *a,struct ssx3_replay_frame *f)
{
 if(!a||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!a->actor.bound||a->actor.source_class!=5||a->actor.kind!=SSX3_GRID_ACTOR_CLASS5)return EINVAL;
 if(a->actor.process&&a->actor.process->physics_rate&&!ssx3_grid_timing_writing(a->actor.process,f))return EBUSY;
 if(a->failure)return a->failure;if(a->retiring)return EBUSY;
 if(!a->object||a->actor.object!=a->object||a->object->actor!=&a->actor||a->object->retired||!a->strip||!a->packed_positions||!a->segments.nodes)return ENODATA;
 int32_t count=a->segments.count;int admission=ssx3_grid_deform_geometry_count(count);if(admission)return admission;
 if((size_t)count!=a->geometry.points||!a->segments.acceleration||!a->segments.torque)return ENODATA;
 unsigned char base[16];replay_put(base,5u|((uint32_t)a->actor.source_flags<<16));replay_put(base+4,a->actor.source_id);
 replay_put(base+8,a->object->draw.lighting_subject.handle);replay_put(base+12,a->object->draw.lighting_subject.flags);
 int e=ssx3_replay_frame_write(f,base,sizeof base);if(e)return e;
 unsigned char header[36];memcpy(header,&a->segments.count,4);memcpy(header+4,a->segments.value,28);memcpy(header+32,&a->segments.spacing,4);
 e=ssx3_replay_frame_write(f,header,sizeof header);if(e)return e;
 for(int32_t i=0;i<count;i++){e=ssx3_replay_frame_write(f,&a->segments.nodes[i],80);if(e)return e;}
 unsigned char tail[48];memcpy(tail,a->edge20,16);memcpy(tail+16,a->edge30,16);
 for(unsigned i=0;i<4;i++)replay_put(tail+32+4*i,a->replay_tail[i]);
 return ssx3_replay_frame_write(f,tail,sizeof tail);
}
int ssx3_grid_class5_replay_restore(struct ssx3_grid_class5_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->world||!s->scene||!s->process||!s->render||!s->render->renderer||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||bucket!=1)return EINVAL;
 if(s->actors->physics_rate)return EBUSY;
 if(s->world->closing||s->world->world!=s->render)return EBUSY;
 unsigned char base[16];int e=ssx3_replay_frame_read(f,base,sizeof base);if(e)return e;
 uint32_t type=replay_word(base),id=replay_word(base+4),handle=replay_word(base+8),flags=replay_word(base+12);if((type&0xffffu)!=5)return EINVAL;
 struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,handle);
 if(!object||!object->model)return ENODEV;if(object->retired||(object->actor&&object->actor->object==object))return EBUSY;
 struct ssx3_grid_class5_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 if(!ssx3_grid_object_query_retain(object)){free(a);return EBUSY;}
 a->object=object;a->scene=s->scene;a->render=s->render;a->process=s->process;*out=a;
 e=ssx3_grid_actor_process_restore(s->actors,&a->actor,bucket,5,id);
 if(e){*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.kind=SSX3_GRID_ACTOR_CLASS5;a->actor.class5=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;
 a->actor.bound=1;a->actor.source_flags=(unsigned short)(type>>16);object->actor=&a->actor;
 uint32_t old=object->draw.lighting_subject.flags;object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);object->spatial.kind=object->draw.lighting_subject.flags;
 unsigned char header[36];e=ssx3_replay_frame_read(f,header,sizeof header);if(e)goto fail;
 memcpy(&a->segments.count,header,4);memcpy(a->segments.value,header+4,28);memcpy(&a->segments.spacing,header+32,4);
 e=ssx3_grid_deform_geometry_count(a->segments.count);if(e)goto fail;
 uint32_t remaining;e=ssx3_replay_frame_remaining(f,&remaining);if(e)goto fail;
 if((uint64_t)(uint32_t)a->segments.count*80u+48u>remaining){e=ENODATA;goto fail;}
 e=ssx3_grid_deform_segments_allocate(&a->segments,s->render->zero_vector);if(e)goto fail;
 for(int32_t i=0;i<a->segments.count;i++){e=ssx3_replay_frame_read(f,&a->segments.nodes[i],80);if(e)goto fail;}
 struct ssx3_grid_object_quad q;e=ssx3_grid_object_read_quad(object,0,&q);if(e)goto fail;
 e=build_geometry(a,&q,a->segments.count);if(e)goto fail;
 unsigned char tail[48];e=ssx3_replay_frame_read(f,tail,sizeof tail);if(e)goto fail;
 memcpy(a->edge20,tail,16);memcpy(a->edge30,tail+16,16);for(unsigned i=0;i<4;i++)a->replay_tail[i]=replay_word(tail+32+4*i);
 e=publish(a);if(e)goto fail;return 0;
 fail:a->failure=e;return e;
}
