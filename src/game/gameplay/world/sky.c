#include "gameplay/world/sky.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "gameplay/world/world.h"
#include "services/process/game_process_context.h"
#include "gameplay/views/layout.h"
#include "services/game/game_camera.h"
#include "grid/resources/descriptor.h"
#include "grid/objects/object.h"
#include "scene/patches/model_submit.h"
#include "rendering/renderer/owner.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_native_sky {
 struct ssx3_gameplay_world *world; /* pinned only while an object is borrowed */
 struct ssx3_grid_object *object;
 int32_t category;
 int draw_error;
};

/* CC474/1D7C00. The course/grid World parent already exists here. */
int ssx3_native_gameplay_open_sky(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||g->sky)return EINVAL;
 struct ssx3_native_sky *s=calloc(1,sizeof *s);if(!s)return ENOMEM;
 s->category=-1;g->sky=s;return 0;
}

/* E00FE/1D7BF0/1D7DB0. Slot 0 of kind 3 is the actual World object;
 * the 1A680 lookup returns NULL if the category or object has not published.
 * The native loan protects the same borrowed object until reset. */
int ssx3_native_gameplay_select_sky(struct ssx3_native_gameplay_state *g,int32_t category)
{
 if(!g||!g->sky)return EINVAL;
 struct ssx3_native_sky *s=g->sky;
 if(s->category==category)return 0;
 struct ssx3_gameplay_world *w=g->world;
 struct ssx3_grid_object *next=NULL;
 if(category>=0){
  if(!w||!w->constructing||w->closing)return ENODATA;
  struct ssx3_native_grid_actor *a=&w->parent.grid;
  const struct ssx3_grid_descriptor *d=a->scheduler.descriptor;
  if(!d||!d->sections||(size_t)category>=d->section_count||category>255)return ERANGE;
  if(d->sections[category].resource_counts[3]>0){
   struct ssx3_grid_world *grid=&a->world;
   if((size_t)category>=grid->category_count||!grid->categories)return ENODATA;
   struct ssx3_world_resource_collection *c=grid->categories[category];
   if(c&&c->count[3]&&c->slots[3])next=c->slots[3][0].object;
  }
 }
 if(next){
  if(w->sky_borrowers==UINT_MAX)return EOVERFLOW;
  if(!ssx3_grid_object_query_retain(next))return EBUSY;
  ++w->sky_borrowers;
 }
 if(s->object){
  ssx3_grid_object_query_release(s->object);
  --s->world->sky_borrowers;
 }
 s->world=next?w:NULL;s->object=next;s->category=category<0?-1:category;
 return 0;
}

/* 1D7C40. The draw caller supplies its real patch world, while the selected
 * camera comes from the same GameViewMan as Source 12B740/12B700. */
int ssx3_native_gameplay_draw_sky(struct ssx3_native_gameplay_state *g,struct ssx3_patch_source_world *world)
{
 return ssx3_native_gameplay_draw_sky_camera(g,world,NULL);
}
int ssx3_native_gameplay_draw_sky_camera(struct ssx3_native_gameplay_state *g,struct ssx3_patch_source_world *world,
 const struct ssx3_native_game_camera *camera)
{
 if(!g||!g->sky)return EINVAL;
 struct ssx3_native_sky *s=g->sky;
 if(s->draw_error)return s->draw_error;
 if(!g->process||!g->process->bound)return ENODATA;
 if(g->process->sky_draw_disabled||!s->object)return 0;
 if(!world||!s->world||g->world!=s->world||!g->world->render||!g->views)return ENODATA;
 struct ssx3_native_game_view_layout *views=g->views;
 if(views->game!=g||views->closing||views->current_view>=views->camera_count||
    views->current_view>=2||!views->cameras[views->current_view])return ENODATA;
 struct ssx3_render_world *render=g->world->render;
 struct ssx3_renderer *r=render->renderer;
 if(!r||!r->owner||!r->current_draw_state||!s->object->model)return ENODATA;
 if(!ssx3_renderer_state_scope_available(r))return EBUSY;
 float transform[16];memcpy(transform,render->identity_matrix,sizeof transform);
 if(!camera)camera=views->cameras[views->current_view];
 memcpy(transform+12,camera->position,4*sizeof(float));
 struct ssx3_render_state *previous=r->current_draw_state,*state=previous+1;
 *state=*previous;r->current_draw_state=state;
 state->sort_mode&=0x03ffffffu;
 state->flags|=0x103u;
 state->raster|=0x20000u;
 state->raster=(state->raster&~0x1dff80u)|0x100000u|0x20000u|0xa00u;
 s->object->draw.lighting_subject.flags=(s->object->draw.lighting_subject.flags&~2u)|4u;
 s->object->spatial.kind=s->object->draw.lighting_subject.flags;
 struct ssx3_patch_model_asset *model=s->object->model;
 struct ssx3_patch_model_request request={.object=&s->object->draw,
  .bindings=model->bindings,.binding_count=model->binding_count,
  .transform=transform,.blend=1.0f,.flags=0x5420};
 unsigned previous_sky=r->profile_sky;
 r->profile_sky=1;
 int submitted=ssx3_renderer_submit_patch_model(r,world,&request);
 r->profile_sky=previous_sky;
 r->current_draw_state=previous;
 if(!submitted){s->draw_error=r->native_error?r->native_error:EIO;return s->draw_error;}
 return 0;
}
/* CC6D6 destroys this child before the World. Existing render-bank loans must
 * retire at their own real GPU/CPU completion; object ownership is separate. */
int ssx3_native_gameplay_close_sky(struct ssx3_native_gameplay_state *g)
{
 if(!g)return EINVAL;if(!g->sky)return 0;
 if(g->world&&g->world->cc370_owner&&!g->world->cc370_owner->closing)return EBUSY;
 struct ssx3_native_sky *s=g->sky;
 if(s->object){ssx3_grid_object_query_release(s->object);--s->world->sky_borrowers;}
 free(s);g->sky=NULL;return 0;
}
