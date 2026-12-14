#include "grid/objects/child2.h"
#include "replay/replay_frames.h"
#include "grid/class4/attachments.h"
#include "grid/class4/owner.h"
#include "grid/objects/object.h"
#include "services/process/game_process_context.h"
#include "frontend/scenes/particles.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_grid_child2 {struct ssx3_grid_child2_parameters parameters;struct ssx3_menu_particle_effect *effect;struct ssx3_render_world *render;float endpoint[4],origin[4],offset[4],velocity[4];unsigned stop,finished;};
/* 1DBF30 / 1E5220: retain the actual typed parameter allocation and track
 * owner until the containing actor retires. */
static int child2_attach(struct ssx3_grid_class4_attachments **list,struct ssx3_native_game_process_context *process,struct ssx3_render_world *render,struct ssx3_grid_object *object,const struct ssx3_grid_child2_parameters *p,int restoring)
{
 if(!list||!process||!render||!render->renderer||!object||!p||!object->model)return EINVAL;
 if(p->part<0||p->part>=object->model->model.part_count)return 0;
 struct ssx3_grid_particle_child *node=calloc(1,sizeof *node);struct ssx3_grid_child2 *child=calloc(1,sizeof *child);
 if(!node||!child){free(node);free(child);return ENOMEM;}
 child->parameters=*p;child->render=render;memcpy(child->offset,p->offset,12);child->offset[3]=1.0f;memcpy(child->velocity,p->effect.velocity,12);memset(child->parameters.effect.velocity,0,12);
 struct ssx3_particle_curve_preset v={0};const struct ssx3_particle_emitter_parameters *q=&p->effect;
 v.samples_per_track=q->count;v.additional_copies=q->copies;v.duration=q->duration;v.scale=q->scale;v.curve_lifetime=q->lifetime;
 v.radius_center=q->radius_center;v.radius_end=q->radius_end;v.radius=q->radius;v.phase_center=q->phase_center;v.phase_width=q->phase_width;
 v.texture_selector_base=q->texture_base;v.raster_mode=q->raster_mode;v.texture_frame_count=q->texture_limit;v.texture_frame_rate=q->texture_rate;
 /* 1E5220 copies velocity to the child, then zeroes it in its retained parameter block before 1CA900. */
 memset(v.initial_velocity,0,sizeof v.initial_velocity);memcpy(v.vectors.target_center,q->target_center,sizeof v.vectors.target_center);
 memcpy(v.vectors.target_variation,q->target_variation,sizeof v.vectors.target_variation);memcpy(v.vectors.motion_center,q->motion_center,sizeof v.vectors.motion_center);
 memcpy(v.vectors.motion_variation,q->motion_variation,sizeof v.vectors.motion_variation);v.vectors.motion_divisor=q->scale;
 memcpy(v.color_start_argb,q->color_start,sizeof v.color_start_argb);memcpy(v.color_end_argb,q->color_end,sizeof v.color_end_argb);
 memcpy(v.color_variation_a_argb,q->color_variation_a,sizeof v.color_variation_a_argb);memcpy(v.color_variation_b_argb,q->color_variation_b,sizeof v.color_variation_b_argb);
 if(!ssx3_menu_particle_effect_create(&child->effect)){free(child);free(node);return ENOMEM;}
 if(!ssx3_menu_particle_effect_configure(child->effect,&v,-1.0f,render->identity_matrix,render->particle_zero_37e0a0,&render->renderer->globals->default_state,&render->random)){
  child->effect->ops->destroy(&child->effect);free(child);free(node);return ENOTSUP;}
 if(!restoring){float matrix[16];int e=ssx3_grid_actor_object_part_transform(object,p->part,matrix);if(e){child->effect->ops->destroy(&child->effect);free(child);free(node);return e;}
  ssx3_native_project_vector(child->endpoint,child->offset,matrix);ssx3_native_project_vector(child->origin,child->velocity,matrix);}
 if(!*list){*list=calloc(1,sizeof **list);if(!*list){child->effect->ops->destroy(&child->effect);free(child);free(node);return ENOMEM;}}
 node->source_kind=2;node->process=process;node->object=object;node->part=p->part;node->track=child;
 ++process->attachment_count_37de30;++process->track_child_count_37de38;node->next=(*list)->particles;(*list)->particles=node;return 0;
}
int ssx3_grid_child2_attach(struct ssx3_grid_class4_attachments **list,struct ssx3_native_game_process_context *process,struct ssx3_render_world *render,struct ssx3_grid_object *object,const struct ssx3_grid_child2_parameters *p)
{return child2_attach(list,process,render,object,p,0);}
/* 1E4F80/1E5000: 1D6A50's current part, then the two projections.
 * The track update uses the original fixed 1/60, not the game tick. */
int ssx3_grid_child2_frame(struct ssx3_grid_particle_child *node)
{
 if(!node||!node->track||!node->object)return EINVAL;struct ssx3_grid_child2 *c=node->track;if(c->finished)return 0;
 float matrix[16];int e=ssx3_grid_actor_object_part_transform(node->object,node->part,matrix);if(e)return e;
 ssx3_native_project_vector(c->endpoint,c->offset,matrix);ssx3_native_project_vector(c->origin,c->velocity,matrix);
 int active=1;enum ssx3_numeric_order prior=SSX3_NUM_LESS;
 if(c->stop){if((int32_t)c->effect->active_entries<=0){c->finished=1;return 0;}active=0;}
 else prior=ssx3_native_original_compare_f32(c->effect->stream_advance_control,0.0f);
 if(!ssx3_menu_particle_effect_update(c->effect,c->endpoint,c->origin,(uint8_t)active,0x1.111112p-6f))return ENOTSUP;
 if(!c->stop&&prior!=SSX3_NUM_LESS){enum ssx3_numeric_order after=ssx3_native_original_compare_f32(c->effect->stream_advance_control,0.0f);if(after==SSX3_NUM_LESS||after==SSX3_NUM_EQUAL)c->finished=1;}
 return 0;
}
int ssx3_grid_child2_status(const struct ssx3_grid_particle_child *n,uint32_t *active,int *stop,int *finished)
{if(!n||!n->track||!active||!stop||!finished)return EINVAL;*active=n->track->effect->active_entries;*stop=(int)n->track->stop;*finished=(int)n->track->finished;return 0;}
void ssx3_grid_child2_stop(struct ssx3_grid_particle_child *node){if(node&&node->track)node->track->stop=1;}
void ssx3_grid_child2_close(struct ssx3_grid_particle_child *node)
{if(node&&node->track){struct ssx3_grid_child2 *c=node->track;if(c->effect)c->effect->ops->destroy(&c->effect);free(c);node->track=NULL;--node->process->track_child_count_37de38;}}
int ssx3_grid_child2_draw(struct ssx3_grid_particle_child *node,struct ssx3_renderer *r)
{
 if(!node||!node->track||!r)return EINVAL;if(node->track->finished)return 0;
 static const uint32_t source_modes[]={7,5,9,1,1,1,UINT32_MAX};
 struct ssx3_menu_particle_modes modes={source_modes,7};
 ssx3_menu_particle_draw_effect(node->track->effect,7,r,&r->owner->commands,&modes);
 return ssx3_renderer_has_error(r)?(r->native_error?r->native_error:EIO):0;
}

static void child2_word(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static uint32_t child2_read_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void child2_put(unsigned char *p,const void *v){uint32_t bits;memcpy(&bits,v,4);child2_word(p,bits);}
static void child2_get(const unsigned char *p,void *v){uint32_t bits=child2_read_word(p);memcpy(v,&bits,4);}
int ssx3_grid_child2_replay_write(const struct ssx3_grid_particle_child *node,struct ssx3_replay_frame *f)
{
 if(!node||node->source_kind!=2||!node->track||!node->object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 const struct ssx3_grid_child2 *c=node->track;unsigned char p[84]={0};child2_word(p,node->object->draw.lighting_subject.handle);
 child2_put(p+4,&node->part);child2_word(p+8,c->stop);child2_word(p+12,c->finished);
 for(unsigned i=0;i<4;i++){child2_put(p+20+4*i,&c->offset[i]);child2_put(p+36+4*i,&c->endpoint[i]);child2_put(p+52+4*i,&c->origin[i]);child2_put(p+68+4*i,&c->velocity[i]);}
 int e=ssx3_replay_frame_write(f,p,sizeof p);if(e||c->finished)return e;
 if(!c->effect)return ENODATA;unsigned char data[232]={0};const unsigned char *parameters=(const void *)&c->parameters.effect;
 for(unsigned i=0;i<54;i++)child2_put(data+4*i,parameters+4*i);
 child2_put(data+216,&c->effect->stream_advance_control);child2_put(data+220,&c->effect->curve.elapsed);
 data[224]=c->effect->enabled;data[225]=c->effect->tracks_active;child2_put(data+228,&c->effect->track_cursor);
 return ssx3_replay_frame_write(f,data,sizeof data);
}
int ssx3_grid_child2_replay_restore(struct ssx3_grid_particle_child **out,struct ssx3_native_game_process_context *process,struct ssx3_render_world *render,struct ssx3_grid_object *object,struct ssx3_replay_frame *f)
{
 if(!out||*out||!process||!render||!object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[84];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;if(child2_read_word(p)!=object->draw.lighting_subject.handle)return ENOTSUP;
 struct ssx3_grid_particle_child *node=NULL;struct ssx3_grid_child2 *c=NULL;uint32_t finished=child2_read_word(p+12);
 if(finished){node=calloc(1,sizeof *node);c=calloc(1,sizeof *c);if(!node||!c){free(node);free(c);return ENOMEM;}
  if(!ssx3_menu_particle_effect_create(&c->effect)){free(node);free(c);return ENOMEM;}
  node->source_kind=2;node->process=process;node->object=object;node->track=c;c->render=render;
  ++process->attachment_count_37de30;++process->track_child_count_37de38;*out=node;
 }else {
  unsigned char data[232];e=ssx3_replay_frame_read(f,data,sizeof data);if(e)return e;
  struct ssx3_grid_child2_parameters parameters={0};unsigned char *q=(void *)&parameters.effect;
  for(unsigned i=0;i<54;i++)child2_get(data+4*i,q+4*i);child2_get(p+4,&parameters.part);
  for(unsigned i=0;i<3;i++){child2_get(p+20+4*i,&parameters.offset[i]);child2_get(p+68+4*i,&parameters.effect.velocity[i]);}
  struct ssx3_grid_class4_attachments *list=NULL;e=child2_attach(&list,process,render,object,&parameters,1);if(e)return e;
  if(!list||!list->particles){free(list);return ENODATA;}node=list->particles;list->particles=NULL;free(list);*out=node;c=node->track;
  child2_get(data+216,&c->effect->stream_advance_control);child2_get(data+220,&c->effect->curve.elapsed);
  c->effect->enabled=data[224];c->effect->tracks_active=data[225];child2_get(data+228,&c->effect->track_cursor);
 }
 child2_get(p+4,&node->part);c->stop=child2_read_word(p+8);c->finished=finished;
 for(unsigned i=0;i<4;i++){child2_get(p+20+4*i,&c->offset[i]);child2_get(p+36+4*i,&c->endpoint[i]);child2_get(p+52+4*i,&c->origin[i]);child2_get(p+68+4*i,&c->velocity[i]);}
 if(!finished&&!ssx3_menu_particle_effect_update(c->effect,c->endpoint,c->origin,1,0x1.111112p-6f))return ENOTSUP;
 return 0;
}
