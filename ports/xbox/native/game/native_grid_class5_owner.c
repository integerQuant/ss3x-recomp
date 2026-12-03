#include "native_grid_class5_owner.h"
#include "native_grid_script_actor_ops.h"
#include "native_grid_actor_process.h"
#include "native_grid_actor_change_queue.h"
#include "native_grid_object_quad.h"
#include "native_grid_object.h"
#include "native_grid_world.h"
#include "native_game_process_context.h"
#include "native_renderer_owner.h"
#include "native_renderer_numeric.h"
#include "native_mesh_strip_producer.h"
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
int ssx3_grid_class5_open(struct ssx3_grid_class5_actor **out,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *object,const struct ssx3_grid_class5_parameters *p)
{
 if(!out||*out||!s||!s->actors||!s->actors->changes||!s->scene||!s->process||!s->render||!s->render->renderer||!object||object->actor||!p)return EINVAL;
 /* 1E1D60's real stack has 96 packed position floats for 2*N vertices. */
 if(p->count<2||p->count>16)return ENOTSUP;struct ssx3_grid_object_quad q;int e=ssx3_grid_object_read_quad(object,0,&q);if(e)return e;
 struct ssx3_grid_class5_actor *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->lifetime.references=1;a->lifetime.owner=a;a->lifetime.destroy=destroy;
 if(!ssx3_grid_object_query_retain(object)){free(a);return EBUSY;}
 a->object=object;a->scene=s->scene;a->render=s->render;a->process=s->process;*out=a;
 e=ssx3_grid_actor_process_construct(s->actors,&a->actor,1,5);
 if(e){*out=NULL;ssx3_scene_spatial_lifetime_release(&a->lifetime);return e;}
 a->actor.kind=SSX3_GRID_ACTOR_CLASS5;a->actor.class5=a;a->actor.object=object;a->actor.lifetime=&a->lifetime;a->actor.bound=1;object->actor=&a->actor;
 if(!(object->draw.lighting_subject.flags&0x100u)){e=ssx3_grid_actor_change_enqueue(s->actors->changes,object);if(e)goto fail;}
 struct ssx3_grid_deform_parameters values;memcpy(values.value,p->value,sizeof values.value);values.count=p->count;
 e=ssx3_grid_deform_segments_open(&a->segments,&values,quad_length(&q),s->render->zero_vector);if(e)goto fail;
 e=ssx3_grid_deform_geometry_open(&a->geometry,&q,p->count);if(e)goto fail;
 size_t vertices=a->geometry.points*2;
 if(vertices>SIZE_MAX/(3*sizeof(float))){e=EOVERFLOW;goto fail;}
 a->packed_positions=malloc(vertices*3*sizeof(float));if(!a->packed_positions){e=ENOMEM;goto fail;}
 if(!ssx3_renderer_create_mesh_strip(s->render->renderer,p->count,2,&a->strip)){e=EIO;goto fail;}
 for(size_t i=0;i<vertices;i++)for(unsigned k=0;k<3;k++)a->packed_positions[3*i+k]=a->geometry.vertices[i][k];
 if(!ssx3_native_mesh_strip_update_all(a->strip,a->packed_positions,vertices*3*sizeof(float),
   &a->geometry.color[0][0],vertices*4*sizeof(float),&a->geometry.uv[0][0],vertices*2*sizeof(float))){e=EIO;goto fail;}
 a->box=object->box;a->box.minimum[3]=a->box.maximum[3]=1.0f;a->box_live=1;
 struct ssx3_scene_spatial_box expanded=a->box;
 for(unsigned k=0;k<3;k++){expanded.minimum[k]=ssx3_native_original_sub_f32(expanded.minimum[k],100.0f);expanded.maximum[k]=ssx3_native_original_add_f32(expanded.maximum[k],100.0f);}
 e=move_box(a,&expanded);if(e)goto fail;
 e=ssx3_grid_deform_geometry_seed(&a->geometry,&a->segments,a->edge20,a->edge30);if(e)goto fail;
 e=publish(a);if(e)goto fail;
 uint32_t flags=(object->draw.lighting_subject.flags&~0x22u)|0x44u;
 object->draw.lighting_subject.flags=flags;object->spatial.kind=flags;return 0;
 fail:a->failure=e;return e; /* caller retains the real partial owner for close */
}
int ssx3_grid_class5_frame(struct ssx3_grid_class5_actor *a)
{
 if(!a||!a->actor.bound)return EINVAL;if(a->retiring)return EBUSY;if(a->failure)return a->failure;
 int32_t frequency;int e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)return e;
 e=ssx3_grid_deform_segments_frame(&a->segments,frequency,a->render->zero_vector);if(!e)e=publish(a);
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
 ssx3_grid_actor_process_detach(&a->actor);ssx3_grid_actor_destroy_binding(&a->actor);*slot=NULL;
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
