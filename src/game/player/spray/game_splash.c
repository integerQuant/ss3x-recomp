#include "player/spray/game_splash.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "gameplay/views/layout.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/scene/camera.h"
#include "scene/spatial/view_matrix_stack.h"
#include <errno.h>
#include <string.h>
#include <stddef.h>
#include <stdlib.h>
static struct ssx3_game_effect_result no_order(struct ssx3_game_effect_node *a,const struct ssx3_game_effect_node *b)
{(void)a;(void)b;return (struct ssx3_game_effect_result){0,0,1};}
static struct ssx3_game_effect_result no_replace(struct ssx3_game_effect_node *a,struct ssx3_game_effect_node *b)
{(void)a;(void)b;return (struct ssx3_game_effect_result){0,0,1};}
static struct ssx3_game_effect_result destroy(struct ssx3_game_effect_node *node)
{
 struct ssx3_game_splash_manager *o=(struct ssx3_game_splash_manager *)((char *)node - offsetof(struct ssx3_game_splash_manager,node));
 ssx3_game_effect_node_remove(node);if(o->owner_slot&&*o->owner_slot==o)*o->owner_slot=NULL;
 free(o);return (struct ssx3_game_effect_result){0,0,1};
}
/* Original 14DFD0 destroy, CA300/CA310 false ordering predicates. */
static int draw_node(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_draw_context *c)
{
 if(c->extra&&ssx3_splash_draw_globals.script_reset)return 0;
 struct ssx3_game_splash_manager *m=(struct ssx3_game_splash_manager *)((char *)n - offsetof(struct ssx3_game_splash_manager,node));
 return ssx3_game_splash_draw(m,c->gameplay,c->renderer,c->view);
}
static int update_node(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_frame_context *c)
{
 if(!c||!c->process||!c->process->gameplay||!c->process->gameplay->world)return EINVAL;
 return ssx3_game_splash_frame_spray((struct ssx3_game_splash_manager *)n,c->process->gameplay,c->process->gameplay->world->render);
}
static int spatial_node(struct ssx3_game_effect_node *n){(void)n;return 0;}
static const struct ssx3_game_effect_ops splash_ops={destroy,no_order,no_replace,draw_node,update_node,spatial_node};
void ssx3_game_splash_reset(struct ssx3_game_splash_manager *o)
{o->active=0;o->emission_accumulator=0.0f;o->first_count=0;o->second_count=0;o->field_1028=0;}
int ssx3_game_splash_create(struct ssx3_game_splash_manager **out,struct ssx3_game_effect_buckets *buckets,int32_t view_index)
{
 if(!out||*out||!buckets)return EINVAL;
 struct ssx3_game_splash_manager *o=malloc(sizeof *o);if(!o)return ENOMEM;
 o->node=(struct ssx3_game_effect_node){&splash_ops,NULL,NULL};
 /* 1D4540 registers the real effect in bucket 2 before 14DF10 initializes it. */
 int e=ssx3_game_effect_bucket_insert(buckets,2,&o->node);if(e){free(o);return e;}
 o->owner_slot=out;o->view_index=view_index;o->first_count=o->second_count=0;
 for(unsigned i=0;i<30;i++)o->spray[i].active=0;
 for(unsigned i=0;i<30;i++)o->wave[i].active=0;
 o->update_failure=0;
 o->active=0;o->position[0]=o->position[1]=o->position[2]=0.0f;o->position[3]=1.0f;
 o->speed=o->emission_accumulator=0.0f;ssx3_game_splash_reset(o);*out=o;return 0;
}
void ssx3_game_splash_close(struct ssx3_game_splash_manager **owner)
{if(owner&&*owner){struct ssx3_game_splash_manager *o=*owner;ssx3_game_effect_node_remove(&o->node);if(o->owner_slot&&*o->owner_slot==o)*o->owner_slot=NULL;*owner=NULL;free(o);}}
int ssx3_game_splash_reset_for_view(const struct ssx3_game_splash_views *owner,const struct ssx3_game_view *view)
{
 if(!owner||!view||owner->count>2)return EINVAL;
 for(size_t i=0;i<owner->count;i++)if(owner->views[i]==view&&owner->splash[i])ssx3_game_splash_reset(owner->splash[i]);
 return 0;
}

/* 14E550's immutable initial .data and mutable original BSS byte. These
 * exist independently of any particular GameModule/view allocation. */
struct ssx3_splash_draw_globals ssx3_splash_draw_globals={1,1,0};
int ssx3_game_splash_draw(struct ssx3_game_splash_manager *o,const struct ssx3_native_gameplay_state *game,
 struct ssx3_renderer *r,struct ssx3_native_view_matrix_stack *view)
{
 if(!o||!game||!r||!view||!game->views||o->view_index<0||o->view_index>=2||game->splash.splash[o->view_index]!=o)return EINVAL;
 if(!ssx3_splash_draw_globals.enabled||!ssx3_splash_draw_globals.draw_enabled)return 0;
 if((uint32_t)o->view_index!=game->views->current_view)return 0;
 if(ssx3_splash_draw_globals.script_reset){ssx3_game_splash_reset(o);return 0;}
 if(o->first_count<0||o->first_count>30||o->second_count<0||o->second_count>30)return ENOTSUP;
 if(!game->world||!game->world->render||!r->owner||r->owner->world!=game->world->render||
    !r->globals||!r->camera||!r->current_draw_state)return ENODATA;
 if(r->camera<r->owner->cameras||r->camera>=r->owner->cameras+3||!ssx3_renderer_state_scope_available(r))return EBUSY;
 struct ssx3_camera_state *previous=r->camera;memcpy(previous+1,previous,sizeof *previous);r->camera=previous+1;r->matrix_dirty=1;
 int pushed=0,error=0;
 ssx3_renderer_set_orthographic(r,0,0,640,480,0,1,1,0);
 if(ssx3_renderer_has_error(r))error=r->native_error?r->native_error:EIO;
 if(!error){if(!ssx3_renderer_view_stack_push(r,view))error=EBUSY;else pushed=1;}
 if(!error){ssx3_renderer_view_stack_identity(r,view);
  struct ssx3_render_state *saved=r->current_draw_state,*next=saved+1;*next=*saved;r->current_draw_state=next;
  *next=r->globals->default_state;
  next->sort_mode=(next->sort_mode&~0x03ffffe0u&0x03ffffffu)|0x20000000u;
  next->raster=(next->raster&~0x1dff80u)|0x100000u|0x20000u;
  for(int32_t i=0;i<o->first_count&&!error;i++)
   error=ssx3_splash_spray_draw(&o->spray[i],r,&r->owner->commands,r->camera->viewport);
  for(int32_t i=0;i<o->second_count&&!error;i++)
   error=ssx3_splash_wave_draw(&o->wave[i],r,&r->owner->commands,r->camera->viewport);
  r->current_draw_state=saved;
 }
 if(pushed&&!ssx3_renderer_view_stack_pop(r,view)&&!error)error=EIO;
 ssx3_renderer_pop_camera(r);return error;
}
