#include "grid/motion/spline_instance.h"
#include "grid/objects/object.h"
#include "grid/actors/actor_binding.h"
#include "grid/class4/owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/objects/basic_owner.h"
#include "grid/motion/path.h"
#include "grid/world/world.h"
#include "replay/replay_frames.h"
#include "physics/world/object_transform.h"
#include "physics/routes/spline_nearest.h"
#include "rendering/renderer/matrix_math.h"
#include "scene/lighting/region.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
static void release_backing(struct ssx3_grid_spline_instance *s)
{
 struct ssx3_grid_actor *actor=s->actor;struct ssx3_grid_object *object=s->object;
 struct ssx3_grid_path *path=s->path;s->actor=NULL;s->class4=NULL;s->object=NULL;s->path=NULL;
 if(actor)ssx3_scene_spatial_lifetime_release(actor->lifetime);
 if(object)ssx3_grid_object_query_release(object);
 if(path){--path->dynamic_borrowers;ssx3_scene_spatial_lifetime_release(&path->lifetime);}
}
static void destroy(void *p)
{
 struct ssx3_grid_spline_instance *s=p;release_backing(s);free(s);
}
static void expand(struct ssx3_scene_spatial_box *b)
{
 const __m128 margin=_mm_set_ps(0.0f,100.0f,100.0f,100.0f);
 _mm_storeu_ps(b->minimum,_mm_sub_ps(_mm_loadu_ps(b->minimum),margin));
 _mm_storeu_ps(b->maximum,_mm_add_ps(_mm_loadu_ps(b->maximum),margin));
}
static int spline_open(struct ssx3_grid_spline_instance **out,
 struct ssx3_scene_spatial_owner *scene,struct ssx3_grid_object *object,
 struct ssx3_grid_path *path,int32_t part,const struct ssx3_scene_spatial_box *controller_box,
 const float zero[4],const struct ssx3_scene_spatial_box *saved_box)
{
 if(!out||*out||!scene||!object||!object->actor||!object->actor->lifetime||!path||!zero||!path->ready)return EINVAL;
 size_t part_count;
 if(object->actor->kind==SSX3_GRID_ACTOR_CLASS4&&object->actor->class4)part_count=object->actor->class4->part_count;
 else if(object->actor->kind==SSX3_GRID_ACTOR_BASIC&&object->actor->basic)part_count=object->actor->basic->base.part_count;
 else if(object->actor->kind==SSX3_GRID_ACTOR_CLASS0&&object->actor->class0){if(object->actor->class0->retiring)return EBUSY;
  if(!object->model||object->model->model.part_count<0)return EINVAL;part_count=(size_t)object->model->model.part_count;}
 else if(object->actor->kind==SSX3_GRID_ACTOR_CLASS14&&object->actor->class14)part_count=object->actor->class14->part_count;
 else return ENOTSUP;
 if(part < -1||(part>=0&&(size_t)part>=part_count))return ERANGE;
 if(path->dynamic_borrowers==SIZE_MAX)return EOVERFLOW;
 struct ssx3_grid_spline_instance *s=calloc(1,sizeof *s);if(!s)return ENOMEM;
 if(!ssx3_grid_object_query_retain(object)){free(s);return EBUSY;}
 if(!ssx3_scene_spatial_lifetime_retain(&path->lifetime)){ssx3_grid_object_query_release(object);free(s);return EBUSY;}
 if(!ssx3_scene_spatial_lifetime_retain(object->actor->lifetime)){
  ssx3_scene_spatial_lifetime_release(&path->lifetime);ssx3_grid_object_query_release(object);free(s);return EBUSY;
 }
 ++path->dynamic_borrowers;
 s->lifetime.references=1;s->lifetime.destroy=destroy;s->lifetime.owner=s;
 s->spatial.kind=2;s->spatial.lifetime=&s->lifetime;s->scene=scene;s->object=object;s->actor=object->actor;
 s->class4=object->actor->kind==SSX3_GRID_ACTOR_BASIC?&object->actor->basic->base:object->actor->class4;s->path=path;s->part=part;
 *out=s;
 int e=ssx3_player_object_static_part_transform(object,part,s->inverse_initial);if(e)return e;
 ssx3_native_matrix_rigid_inverse(s->inverse_initial,zero);
 if(saved_box)s->box=*saved_box;else {s->box=controller_box?*controller_box:object->box;expand(&s->box);}
 if(!ssx3_scene_spatial_insert(scene->roots,&s->spatial,2,&s->box))return ENOMEM;
 s->inserted=1;++scene->revision;
 for(size_t i=0;i<path->count;i++){
  struct ssx3_grid_path_node *n=&path->nodes[i];
  if(!n->registered)return EBUSY;
  if(!ssx3_scene_spatial_remove(scene->roots,&n->spatial,2,&n->box))return EIO;
  n->registered=0;++s->detached;++scene->revision;
 }
 return 0;
}
int ssx3_grid_spline_instance_open(struct ssx3_grid_spline_instance **out,struct ssx3_scene_spatial_owner *scene,struct ssx3_grid_object *object,struct ssx3_grid_path *path,int32_t part,const struct ssx3_scene_spatial_box *controller_box,const float zero[4])
{return spline_open(out,scene,object,path,part,controller_box,zero,NULL);}
int ssx3_grid_spline_instance_close(struct ssx3_grid_spline_instance **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_grid_spline_instance *s=*slot;s->retiring=1;
 if(s->inserted){if(!ssx3_scene_spatial_remove(s->scene->roots,&s->spatial,2,&s->box))return EIO;
  s->inserted=0;++s->scene->revision;}
 while(s->restored<s->detached){struct ssx3_grid_path_node *n=&s->path->nodes[s->restored];
  if(!ssx3_scene_spatial_insert(s->scene->roots,&n->spatial,2,&n->box))return ENOMEM;
  n->registered=1;++s->restored;++s->scene->revision;
 }
 release_backing(s);
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&s->lifetime);return 0;
}
int ssx3_grid_spline_instance_update(struct ssx3_grid_spline_instance *s,
 const struct ssx3_scene_spatial_box *controller_box)
{
 if(!s||!s->inserted||s->retiring)return EINVAL;
 struct ssx3_scene_spatial_box previous=s->box;
 if(controller_box){s->box=*controller_box;expand(&s->box);}
 int removed=0;
 if(!ssx3_scene_spatial_move(s->scene->roots,&s->spatial,2,&previous,&s->box,&removed)){
  if(removed){s->inserted=0;++s->scene->revision;}
  else s->box=previous;
  return ENOMEM;
 }
 if(memcmp(&previous,&s->box,sizeof previous))++s->scene->revision;
 return 0;
}
void ssx3_grid_spline_instance_transform(const struct ssx3_grid_spline_instance *s,
 const float current[16],float result[16])
{memcpy(result,current,16*sizeof(float));ssx3_native_matrix_multiply(result,s->inverse_initial);}

int ssx3_grid_spline_instance_nearest(struct ssx3_grid_spline_instance *s,
 const struct ssx3_render_world *world,const float center[4],
 unsigned filter,float *best,int *found,struct ssx3_player_ground_contact *contact)
{
 if(!s||!world||!center||!best||!found||!contact)return EINVAL;
 if(s->retiring)return EBUSY;if(s->admission_error)return s->admission_error;
 if(!((uint32_t)s->path->metadata_packed&filter))return 0;
 float current_part[16],transform[16];
 int e;
 if((s->actor->kind==SSX3_GRID_ACTOR_CLASS4||s->actor->kind==SSX3_GRID_ACTOR_BASIC)&&s->class4)e=ssx3_grid_class4_part_transform(s->class4,s->part,current_part);
 else if(s->actor->kind==SSX3_GRID_ACTOR_CLASS14&&s->actor->class14)e=ssx3_grid_class14_part_transform(s->actor->class14,s->part,current_part);
 else if(s->actor->kind==SSX3_GRID_ACTOR_CLASS0&&s->actor->class0)e=ssx3_grid_actor_object_part_transform(s->object,s->part,current_part);
 else return EINVAL;
 if(e)return e;
 ssx3_grid_spline_instance_transform(s,current_part,transform);
 return ssx3_player_spline_nearest_transformed(s->path,s->object,s->part,transform,
  world,center,filter,best,found,contact);
}
/* 1F46E0 kind 2: the nearby owner already retained this actual scene item. */
int ssx3_player_nearby_spline_nearest(const struct ssx3_scene_spatial_item *item,
 const struct ssx3_render_world *world,const float low[4],const float high[4],const float center[4],
 unsigned filter,float *best,int *found,struct ssx3_player_ground_contact *contact)
{
 if(!item||item->kind!=2||!low||!high)return EINVAL;
 struct ssx3_grid_spline_instance *s=(void *)((char *)item-
  offsetof(struct ssx3_grid_spline_instance,spatial));
 if(!item->lifetime||item->lifetime->owner!=s)return ENOTSUP;
 return ssx3_grid_spline_instance_nearest(s,world,center,filter,best,found,contact);
}

static void spline_word(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static uint32_t spline_read_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void spline_put(unsigned char *p,const void *v){uint32_t bits;memcpy(&bits,v,4);spline_word(p,bits);}
static void spline_get(const unsigned char *p,void *v){uint32_t bits=spline_read_word(p);memcpy(v,&bits,4);}
int ssx3_grid_spline_instance_replay_write(const struct ssx3_grid_spline_instance *s,struct ssx3_replay_frame *f)
{
 if(!s||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(s->admission_error)return s->admission_error;if(!s->inserted||s->retiring)return EBUSY;
 if(!s->object||!s->path)return EINVAL;
 unsigned char p[52]={0};for(unsigned i=0;i<4;i++){spline_put(p+4*i,&s->box.minimum[i]);spline_put(p+16+4*i,&s->box.maximum[i]);}
 spline_word(p+32,s->selector);spline_put(p+36,&s->part);spline_word(p+48,s->object->draw.lighting_subject.handle);
 return ssx3_replay_frame_write(f,p,sizeof p);
}
int ssx3_grid_spline_instance_replay_restore(struct ssx3_grid_spline_instance **out,struct ssx3_scene_spatial_owner *scene,struct ssx3_grid_object *object,struct ssx3_grid_world *world,const float zero[4],struct ssx3_replay_frame *f)
{
 if(!out||*out||!scene||!object||!world||!zero||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[52];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 if(spline_read_word(p+48)!=object->draw.lighting_subject.handle)return ENOTSUP;
 uint32_t key=spline_read_word(p+32);unsigned category=(unsigned char)key;size_t index=key>>8;
 struct ssx3_world_resource_collection *c=category==255?world->shared:category<world->category_count?world->categories[category]:NULL;
 struct ssx3_grid_path *path=c&&c->slots[8]&&index<c->count[8]?c->slots[8][index].object:NULL;if(!path)return ENODATA;
 struct ssx3_scene_spatial_box box;int32_t part;spline_get(p+36,&part);
 for(unsigned i=0;i<4;i++){spline_get(p+4*i,&box.minimum[i]);spline_get(p+16+4*i,&box.maximum[i]);}
 e=spline_open(out,scene,object,path,part,NULL,zero,&box);if(*out)(*out)->selector=key;return e;
}
