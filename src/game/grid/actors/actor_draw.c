#include "grid/actors/actor_draw.h"
#include "grid/actors/draw_history.h"
#include "grid/motion/controller_draw.h"
#include "grid/actors/actor_binding.h"
#include "grid/objects/class0_owner.h"
#include "grid/objects/class15_owner.h"
#include "grid/objects/class5_owner.h"
#include "scene/mesh/strip_producer.h"
#include "physics/rails/owner.h"
#include "grid/class4/owner.h"
#include "grid/objects/basic_owner.h"
#include "grid/objects/basic_variant.h"
#include "grid/objects/class14_transform.h"
#include "physics/world/object_transform.h"
#include "grid/objects/class14_owner.h"
#include "grid/class4/attachments.h"
#include "grid/effects/uv_attachment.h"
#include "grid/effects/texture_attachment.h"
#include "grid/class4/controller.h"
#include "grid/objects/object.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "grid/world/occlusion_volume.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "scene/patches/model_submit.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int ssx3_grid_class4_controller_bounds(struct ssx3_grid_class4_controller *,const struct ssx3_scene_spatial_box **);
int ssx3_grid_class4_controller_update_pose(struct ssx3_grid_class4_controller *);
/* 1DC1F0/260 and 1DC210/230: real +4 then +8 owners. 1C0460
 * passes only the UV matrix translation to the lower patch producer. */
static int attachment_draw_inputs(struct ssx3_grid_class4_attachments *a,struct ssx3_patch_model_request *q,float uv[16])
{
 if(!a)return 0;
 if(a->uv){int e=ssx3_grid_uv_attachment_matrix(a->uv,uv);if(e)return e;q->uv_offset=uv+12;q->flags|=2u;}
 if(a->texture){size_t count=0;struct ssx3_patch_binding **bindings=ssx3_grid_texture_attachment_bindings(a->texture,&count);
  if(!bindings&&count)return ENODATA;q->bindings=bindings;q->binding_count=count;q->binding_owner=a->texture;}
 return 0;
}
static int submit_actor(struct ssx3_renderer *r,struct ssx3_patch_source_world *world,
 struct ssx3_patch_model_request *q,struct ssx3_grid_draw_history **history,const struct ssx3_grid_draw_time *time)
{
 if(history){
  const float (*sample)[16]=NULL;
  int parts=q->part_transforms!=NULL;
  const float (*live)[16]=parts?q->part_transforms:(const float (*)[16])q->transform;
  int e=ssx3_grid_draw_sample(history,time,live,parts?q->part_transform_count:1,&sample);
  if(e)return e;
  if(parts)q->part_transforms=sample;
  else q->transform=sample[0];
 }
 return ssx3_renderer_submit_patch_model(r,world,q)?0:EIO;
}
int ssx3_grid_actor_draw_common(struct ssx3_grid_actor *a,struct ssx3_renderer *r,struct ssx3_patch_source_world *world)
{return ssx3_grid_actor_draw_timed(a,r,world,NULL);}
/* 1DCA30/1E39F0; unsupported child/actor classes retain their own guards. */
int ssx3_grid_actor_draw_timed(struct ssx3_grid_actor *a,struct ssx3_renderer *r,struct ssx3_patch_source_world *world,const struct ssx3_grid_draw_time *time)
{
 if(!a||!a->bound||!a->object||!r||!world)return EINVAL;
 struct ssx3_grid_object *o=a->object;struct ssx3_grid_class4_attachments *attached=NULL;
 const struct ssx3_native_game_process_context *process=NULL;const struct ssx3_render_world *render=NULL;
 struct ssx3_grid_class4_actor *animated=NULL;struct ssx3_grid_class14_actor *rigid=NULL;struct ssx3_grid_class0_actor *common=NULL;
 if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0){common=a->class0;if(common->retiring)return EBUSY;if(common->init_failure)return common->init_failure;if(common->controller_error)return common->controller_error;if(common->update_failure)return common->update_failure;attached=common->attachments;process=common->process;render=common->render;}
 else if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4)animated=a->class4;
 else if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic)animated=&a->basic->base;
 else if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){rigid=a->class14;if(rigid->retiring)return EBUSY;attached=rigid->attachments;process=rigid->process;render=rigid->render;}
 else return ENOTSUP;
 if(animated){if(animated->update_failure)return animated->update_failure;if(animated->controller_error)return animated->controller_error;attached=animated->attachments;process=animated->process;render=animated->render;}
 if(!process||!process->gameplay||!process->gameplay->world)return ENODATA;
 struct ssx3_native_grid_actor *grid=&process->gameplay->world->parent.grid;unsigned section=(o->key>>8)&255u;int16_t group=(int16_t)(o->key>>16);
 if(section!=255){if(!grid->sections.sections||grid->sections.scheduler!=&grid->scheduler||!grid->scheduler.descriptor)return ENODATA;
  if(section>=grid->scheduler.descriptor->section_count)return ERANGE;
  if(grid->sections.sections[section].state!=6)return 0;
  if(!grid->scheduler.groups)return ENODATA;if(group<0||(size_t)group>=grid->scheduler.descriptor->group_count)return ERANGE;
  if(grid->scheduler.groups[group].state!=3)return 0;}
 float projection[16];
 if(attached){int e=0;if(attached->particles){e=ssx3_grid_particle_draw(attached,render,r);if(e){fprintf(stderr,"ACTOR_COMMON_FAILURE line=%d class=%u id=%u error=%d key=%08x object_flags=%08x attached=%d controller=%d particles=%d native=%d\n",__LINE__,a->source_class,a->source_id,e,o->key,o->draw.lighting_subject.flags,attached!=NULL,attached&&attached->controller?(int)attached->controller->kind:-1,attached&&attached->particles!=NULL,r->native_error);return e;}}
  struct ssx3_grid_class4_controller *c=attached->controller;
  if(c&&c->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2){
   if(c->pose_dirty){e=ssx3_grid_class4_controller_update_pose(c);if(e){fprintf(stderr,"ACTOR_COMMON_FAILURE line=%d class=%u id=%u error=%d key=%08x object_flags=%08x attached=%d controller=%d particles=%d native=%d\n",__LINE__,a->source_class,a->source_id,e,o->key,o->draw.lighting_subject.flags,attached!=NULL,attached&&attached->controller?(int)attached->controller->kind:-1,attached&&attached->particles!=NULL,r->native_error);return e;}}
   if(c->object_count>1){if(!render||!r->owner||r->owner->world!=render||!r->camera_matrix||!o->model)return ENODATA;
    memcpy(projection,r->first_transform,sizeof projection);ssx3_native_matrix_multiply(projection,r->camera_matrix);}
   for(size_t i=1;i<c->object_count;i++){
    if(!c->records)return ENODATA;
    int visible=ssx3_native_box_visibility(c->records[i].box.minimum,c->records[i].box.maximum,projection);if(visible==1)continue;
    if(!c->objects||!c->objects[i]||!c->objects[i]->model||(c->part_count&&!c->part_matrices))return ENODATA;
    size_t source_parts=o->model->model.part_count>0?(size_t)o->model->model.part_count:0;
    if(c->part_count!=source_parts)return ENODATA;
    const float *clone_root=c->objects[i]->draw.lighting_subject.transform;
    if(animated){const float (*snapshot)[16]=NULL;
     if(a->source_class==3){struct ssx3_grid_basic_class3 *v=(void *)a->basic;if(v->active||(v->keep_final&&v->finished))snapshot=(const float (*)[16])v->snapshot;}
     e=ssx3_grid_class4_compose_snapshot(&o->model->model,animated->motions,animated->position_2c,o->draw.scale,clone_root,c->part_matrices,c->part_count,snapshot);
    }else if(rigid)e=ssx3_grid_class14_compose(o,&rigid->motion,clone_root,c->part_matrices,c->part_count);
    else for(size_t j=0;j<c->part_count&&!e;j++)e=ssx3_player_object_part_transform_root(o,(int32_t)j,clone_root,c->part_matrices[j]);
    if(e){fprintf(stderr,"ACTOR_COMMON_FAILURE line=%d class=%u id=%u error=%d key=%08x object_flags=%08x attached=%d controller=%d particles=%d native=%d\n",__LINE__,a->source_class,a->source_id,e,o->key,o->draw.lighting_subject.flags,attached!=NULL,attached&&attached->controller?(int)attached->controller->kind:-1,attached&&attached->particles!=NULL,r->native_error);return e;}
    struct ssx3_patch_model_request q={.object=&o->draw,.bindings=o->model->bindings,.binding_count=o->model->binding_count,.transform=render->identity_matrix,.blend=a->draw_blend,.part_transforms=(const float (*)[16])c->part_matrices,.part_transform_count=c->part_count,.flags=visible?0x420u:0x400u};
    float uv[16];e=attachment_draw_inputs(attached,&q,uv);if(e){fprintf(stderr,"ACTOR_COMMON_FAILURE line=%d class=%u id=%u error=%d key=%08x object_flags=%08x attached=%d controller=%d particles=%d native=%d\n",__LINE__,a->source_class,a->source_id,e,o->key,o->draw.lighting_subject.flags,attached!=NULL,attached&&attached->controller?(int)attached->controller->kind:-1,attached&&attached->particles!=NULL,r->native_error);return e;}
    e=submit_actor(r,world,&q,&c->records[i].draw_history,time);if(e)return e;
   }
   if(c->enabled){e=ssx3_grid_controller_draw_path(c,r);if(e){fprintf(stderr,"ACTOR_COMMON_FAILURE line=%d class=%u id=%u error=%d key=%08x object_flags=%08x attached=%d controller=%d particles=%d native=%d\n",__LINE__,a->source_class,a->source_id,e,o->key,o->draw.lighting_subject.flags,attached!=NULL,attached&&attached->controller?(int)attached->controller->kind:-1,attached&&attached->particles!=NULL,r->native_error);return e;}}
  }else if(c&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ENOTSUP;
 }
 if(!(o->draw.lighting_subject.flags&4u)||(common&&common->source_suppress_draw)||(animated&&animated->source_suppress_draw)||(rigid&&rigid->source_suppress_draw))return 0;
 if(!render||!r->owner||r->owner->world!=render||!r->camera_matrix)return ENODATA;
 memcpy(projection,r->first_transform,sizeof projection);ssx3_native_matrix_multiply(projection,r->camera_matrix);
 const struct ssx3_scene_spatial_box *box=NULL;int dynamic=0,e=0;
 if(rigid){dynamic=1;e=ssx3_grid_class14_bounds(rigid,&box);}
 else if(attached&&attached->controller){dynamic=1;e=ssx3_grid_class4_controller_bounds(attached->controller,&box);}
 if(e){fprintf(stderr,"ACTOR_COMMON_FAILURE line=%d class=%u id=%u error=%d key=%08x object_flags=%08x attached=%d controller=%d particles=%d native=%d\n",__LINE__,a->source_class,a->source_id,e,o->key,o->draw.lighting_subject.flags,attached!=NULL,attached&&attached->controller?(int)attached->controller->kind:-1,attached&&attached->particles!=NULL,r->native_error);return e;}if(dynamic&&!box)return ENODATA;if(!dynamic)box=&o->box;
 int visible=ssx3_native_box_visibility(box->minimum,box->maximum,projection);if(visible==1)return 0;
 if(!dynamic){int blocked;if(!process->gameplay->occlusion)return ENODATA;e=ssx3_grid_occlusion_test(process->gameplay->occlusion,o->center_radius,&blocked);if(e){fprintf(stderr,"ACTOR_COMMON_FAILURE line=%d class=%u id=%u error=%d key=%08x object_flags=%08x attached=%d controller=%d particles=%d native=%d\n",__LINE__,a->source_class,a->source_id,e,o->key,o->draw.lighting_subject.flags,attached!=NULL,attached&&attached->controller?(int)attached->controller->kind:-1,attached&&attached->particles!=NULL,r->native_error);return e;}if(blocked)return 0;}
 if(!o->model)return ENODATA;
 float (*parts)[16]=NULL;const float (*part_matrices)[16]=NULL;size_t count=0;const float *root=NULL;
 if(animated||rigid){count=animated?animated->part_count:rigid->part_count;if(count>SIZE_MAX/sizeof *parts)return EOVERFLOW;
  if(count){parts=malloc(count*sizeof *parts);if(!parts)return ENOMEM;}
  for(size_t i=0;i<count;i++){e=animated?ssx3_grid_class4_part_transform(animated,(int32_t)i,parts[i]):ssx3_grid_class14_part_transform(rigid,(int32_t)i,parts[i]);if(e){fprintf(stderr,"ACTOR_COMMON_FAILURE line=%d class=%u id=%u error=%d key=%08x object_flags=%08x attached=%d controller=%d particles=%d native=%d\n",__LINE__,a->source_class,a->source_id,e,o->key,o->draw.lighting_subject.flags,attached!=NULL,attached&&attached->controller?(int)attached->controller->kind:-1,attached&&attached->particles!=NULL,r->native_error);free(parts);return e;}}
  root=render->identity_matrix;part_matrices=(const float (*)[16])parts;
 }else {e=ssx3_grid_class0_root(common,&root);if(e){fprintf(stderr,"ACTOR_COMMON_FAILURE line=%d class=%u id=%u error=%d key=%08x object_flags=%08x attached=%d controller=%d particles=%d native=%d\n",__LINE__,a->source_class,a->source_id,e,o->key,o->draw.lighting_subject.flags,attached!=NULL,attached&&attached->controller?(int)attached->controller->kind:-1,attached&&attached->particles!=NULL,r->native_error);free(parts);return e;}}
 struct ssx3_patch_model_request q={.object=&o->draw,.bindings=o->model->bindings,.binding_count=o->model->binding_count,.transform=root,.blend=a->draw_blend,.part_transforms=part_matrices,.part_transform_count=count,.flags=visible?0x420u:0x400u};
 float uv[16];e=attachment_draw_inputs(attached,&q,uv);if(e){fprintf(stderr,"ACTOR_COMMON_FAILURE line=%d class=%u id=%u error=%d key=%08x object_flags=%08x attached=%d controller=%d particles=%d native=%d\n",__LINE__,a->source_class,a->source_id,e,o->key,o->draw.lighting_subject.flags,attached!=NULL,attached&&attached->controller?(int)attached->controller->kind:-1,attached&&attached->particles!=NULL,r->native_error);free(parts);return e;}
 struct ssx3_grid_class4_controller *controller=attached?attached->controller:NULL;
 struct ssx3_grid_draw_history **history=controller&&controller->records&&controller->object_count?
  &controller->records[0].draw_history:controller||animated||rigid?&a->draw_history:NULL;
 int result=submit_actor(r,world,&q,history,time);free(parts);return result;
}

/* 1E2280: +78 is the drawable and 1C2370 reads the first material
 * record from the object's model table before entering 1BB5E0. */
int ssx3_grid_class5_draw(struct ssx3_grid_class5_actor *a,struct ssx3_renderer *r,
 struct ssx3_patch_source_world *world)
{
 if(!a||!a->actor.bound||!a->object||!r||!world)return EINVAL;
 if(a->retiring)return EBUSY;if(a->failure)return a->failure;
 if(!a->process||!a->process->gameplay||!a->process->gameplay->world)return ENODATA;
 struct ssx3_native_grid_actor *grid=&a->process->gameplay->world->parent.grid;
 struct ssx3_grid_object *o=a->object;unsigned section=(o->key>>8)&255u;int16_t group=(int16_t)(o->key>>16);
 if(section!=255){
  if(!grid->sections.sections||grid->sections.scheduler!=&grid->scheduler||!grid->scheduler.descriptor)return ENODATA;
  if(section>=grid->scheduler.descriptor->section_count)return ERANGE;
  if(grid->sections.sections[section].state!=6)return 0;
  if(!grid->scheduler.groups)return ENODATA;
  if(group<0||(size_t)group>=grid->scheduler.descriptor->group_count)return ERANGE;
  if(grid->scheduler.groups[group].state!=3)return 0;
 }
 if(!a->render||!r->owner||r->owner->world!=a->render||!r->camera_matrix||!r->current_draw_state)return ENODATA;
 float projection[16];memcpy(projection,r->first_transform,sizeof projection);ssx3_native_matrix_multiply(projection,r->camera_matrix);
 if(ssx3_native_box_visibility(a->box.minimum,a->box.maximum,projection)==1)return 0;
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

/* 1DD510 -> 1B3880: the owner publishes its actual two UV angles after
 * the original section/group and object box visibility gates. */
int ssx3_grid_class15_draw(struct ssx3_grid_class15_actor *a,struct ssx3_renderer *r,
 struct ssx3_patch_source_world *world)
{
 if(!a||!a->actor.bound||!a->object||!r||!world)return EINVAL;
 const struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process||!process->gameplay||!process->gameplay->world)return ENODATA;
 struct ssx3_native_grid_actor *grid=&process->gameplay->world->parent.grid;
 struct ssx3_grid_object *o=a->object;unsigned section=(o->key>>8)&255u;int16_t group=(int16_t)(o->key>>16);
 if(section!=255){
  if(!grid->sections.sections||grid->sections.scheduler!=&grid->scheduler||!grid->scheduler.descriptor)return ENODATA;
  if(section>=grid->scheduler.descriptor->section_count)return ERANGE;
  if(grid->sections.sections[section].state!=6)return 0;
  if(!grid->scheduler.groups)return ENODATA;
  if(group<0||(size_t)group>=grid->scheduler.descriptor->group_count)return ERANGE;
  if(grid->scheduler.groups[group].state!=3)return 0;
 }
 if(!a->render||!r->owner||r->owner->world!=a->render||!r->camera_matrix)return ENODATA;
 float projection[16];memcpy(projection,r->first_transform,sizeof projection);
 ssx3_native_matrix_multiply(projection,r->camera_matrix);
 if(ssx3_native_box_visibility(o->box.minimum,o->box.maximum,projection)==1)return 0;
 float uv[4];memcpy(uv,a->render->identity_matrix+12,sizeof uv);
 uv[0]=a->angle[0];uv[1]=a->angle[1];
 return ssx3_grid_object_draw(o,r,world,NULL,0,uv,2u,NULL)?0:EIO;
}

/* Independent original BSS 37DD60..37DDE0 survives GameProcess replacement. */
struct ssx3_rail_draw_globals ssx3_rail_draw_globals;
/* 1D9F10: visible rails initialize their process vectors once and modify
 * the live draw state; this Source callback emits no geometry command. */
int ssx3_player_rail_draw(struct ssx3_player_rail *rail,struct ssx3_renderer *r)
{
 if(!rail||!rail->actor.bound||!r)return EINVAL;
 if(rail->retiring)return EBUSY;if(rail->update_failure)return rail->update_failure;
 if(!r->owner||!r->owner->world||!r->camera_matrix||!r->current_draw_state)return ENODATA;
 float projection[16];memcpy(projection,r->first_transform,sizeof projection);
 ssx3_native_matrix_multiply(projection,r->camera_matrix);
 if(ssx3_native_box_visibility(rail->box.minimum,rail->box.maximum,projection)==1)return 0;
 struct ssx3_rail_draw_globals *p=&ssx3_rail_draw_globals;
 if(!(p->flags&1u)){
  static const float initial[4][4]={{0,0,0,1},
   {0x1.7e2258p-9f,0x1.4e5e0cp-6f,0x1.24924ap-3f,1},
   {0x1.7e2258p-6f,0x1.4e5e0cp-4f,0x1.24924ap-2f,1},
   {0x1.426cf8p-4f,0x1.7829ccp-3f,0x1.b6db6ep-2f,1}};
  memcpy(p->vectors,initial,3*sizeof initial[0]);
  p->flags|=1u;
  for(unsigned i=3;i<8;i++)memcpy(p->vectors[i],initial[3],sizeof initial[3]);
 }
 r->current_draw_state->texture_id[0]=-1;
 r->current_draw_state->raster=(r->current_draw_state->raster&~0x78u)|4u;
 return 0;
}
