#include "frontend/ui_engine.h"
#include <stdlib.h>
#include <limits.h>
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
int ssx3_ui_engine_load_animations(struct ssx3_ui_engine *e,const void *lui,size_t bytes)
{
 if(!e||e->lui_bytes||!lui||bytes<12)return 0;
 const unsigned char *p=lui;size_t off=u32(p+8);if(off>bytes||bytes-off<4)return 0;
 if(!ssx3_ui_animations_decode(&e->animations,p+off,bytes-off))return 0;
 e->lui_bytes=lui;e->lui_size=bytes;return 1;
}
enum ssx3_ui_engine_status ssx3_ui_engine_open_screen(struct ssx3_ui_engine *e,
 struct ssx3_ui_screen **out,struct ssx3_ui_context *context,uint32_t id,const float initial[3])
{
 if(!e||!e->lui_bytes||!context||context->engine!=e||!out||*out||!initial)return SSX3_UI_ENGINE_INVALID;
 struct ssx3_ui_screen *s=calloc(1,sizeof *s);if(!s)return SSX3_UI_ENGINE_NOMEM;
 s->asset_id=id;s->input_enabled=1;ssx3_ui_object_construct(&s->root,initial);s->context=context;s->graph.animations=&e->animations;
 enum ssx3_ui_screen_asset_status asset=ssx3_ui_screen_asset_open(&s->asset,e->lui_bytes,e->lui_size,id);
 if(asset!=SSX3_UI_SCREEN_ASSET_OK){ssx3_ui_screen_close(s);free(s);
  return asset==SSX3_UI_SCREEN_ASSET_MISSING?SSX3_UI_ENGINE_NOT_FOUND:
   asset==SSX3_UI_SCREEN_ASSET_NOMEM?SSX3_UI_ENGINE_NOMEM:SSX3_UI_ENGINE_INVALID;}
 /* Source registers the screen before constructing its children. */
 s->previous_screen=context->last_screen;
 if(context->last_screen)context->last_screen->next_screen=s;else context->first_screen=s;
 context->last_screen=s;*out=s;
 enum ssx3_ui_action_status actions=ssx3_ui_actions_decode(&s->actions,s->asset.actions,s->asset.action_bytes);
 if(actions!=SSX3_UI_ACTION_OK)return actions==SSX3_UI_ACTION_NOMEM?SSX3_UI_ENGINE_NOMEM:SSX3_UI_ENGINE_INVALID;
 enum ssx3_ui_screen_result nodes=ssx3_ui_screen_load_nodes(s,s->asset.nodes,s->asset.node_bytes,initial);
 if(nodes!=SSX3_UI_SCREEN_OK)return nodes==SSX3_UI_SCREEN_UNSUPPORTED?SSX3_UI_ENGINE_UNSUPPORTED:
  nodes==SSX3_UI_SCREEN_NOMEM?SSX3_UI_ENGINE_NOMEM:SSX3_UI_ENGINE_INVALID;
 /* All runtime users now reference native definitions and objects. */
 s->asset.nodes=s->asset.actions=NULL;s->asset.node_bytes=s->asset.action_bytes=0;
 return SSX3_UI_ENGINE_OK;
}
void ssx3_ui_context_close_screen(struct ssx3_ui_context *context,struct ssx3_ui_screen *s)
{
 /* 1A9C20 unlinks the screen only after its child/animation/event
  * owners have been destroyed; reload live links after those operations. */
 ssx3_ui_screen_close(s);
 if(s->previous_screen)s->previous_screen->next_screen=s->next_screen;else context->first_screen=s->next_screen;
 if(s->next_screen)s->next_screen->previous_screen=s->previous_screen;else context->last_screen=s->previous_screen;
 free(s);
}
void ssx3_ui_context_close_screens(struct ssx3_ui_context *context)
{
 struct ssx3_ui_screen *screen=context->first_screen;
 while(screen){struct ssx3_ui_screen *next=screen->next_screen;
  ssx3_ui_context_close_screen(context,screen);screen=next;}
}
void ssx3_ui_context_unlink(struct ssx3_ui_context *context)
{
 if(context->registered){struct ssx3_ui_engine *e=context->engine;
  if(context->previous)context->previous->next=context->next;
  else if(context->primary_registered)e->first_primary_context=context->next;
  else e->first_context=context->next;
  if(context->next)context->next->previous=context->previous;
  else if(context->primary_registered)e->last_primary_context=context->previous;
  else e->last_context=context->previous;
  context->registered=0;context->primary_registered=0;context->next=context->previous=NULL;
 }
}
static void unlink_retiring_context(struct ssx3_ui_context *context)
{
 if(!context->retirement_owned)return;
 struct ssx3_ui_engine *engine=context->engine;struct ssx3_ui_context *previous=NULL;
 struct ssx3_ui_context **slot=&engine->first_retiring_context;
 while(*slot&&*slot!=context){previous=*slot;slot=&(*slot)->retiring_next;}
 if(*slot==context){*slot=context->retiring_next;if(engine->last_retiring_context==context)engine->last_retiring_context=previous;}
 context->retiring_next=NULL;context->retirement_owned=0;
}
int ssx3_ui_context_retire(struct ssx3_ui_context *context)
{
 if(!context||!context->engine||context->retirement_deactivate_pending||context->input_pending||context->retirement_executing)return 0;
 struct ssx3_ui_context_owner *owner=context->allocation_owner;struct ssx3_ui_engine *engine=context->engine;
 if(!owner||!context->destroy_allocation||engine->retirement_depth==UINT_MAX)return 0;
 unlink_retiring_context(context);ssx3_ui_context_unlink(context);
 context->retirement_executing=1;++engine->retirement_depth;
 int consumed=context->destroy_allocation(owner,context);--engine->retirement_depth;
 if(engine->pending_primary==context)engine->pending_primary=NULL;
 if(consumed)return 1;
 context->retirement_executing=0;context->retirement_owned=1;context->retiring_next=NULL;
 if(engine->last_retiring_context)engine->last_retiring_context->retiring_next=context;else engine->first_retiring_context=context;
 engine->last_retiring_context=context;
 return 0;
}
int ssx3_ui_engine_retire_pending(struct ssx3_ui_engine *engine)
{
 if(!engine||engine->retirement_depth)return 0;
 size_t count=0;for(struct ssx3_ui_context *c=engine->first_retiring_context;c;c=c->retiring_next)++count;
 while(count&&engine->first_retiring_context){--count;ssx3_ui_context_retire(engine->first_retiring_context);}
 return engine->first_retiring_context==NULL;
}
void ssx3_ui_context_close(struct ssx3_ui_context *context)
{
 if(!context)return;
 unlink_retiring_context(context);
 ssx3_ui_context_close_screens(context);ssx3_ui_context_unlink(context);
}
void ssx3_ui_engine_release_lui(struct ssx3_ui_engine *e)
{if(e){e->lui_bytes=NULL;e->lui_size=0;}}
int ssx3_ui_engine_close_animations(struct ssx3_ui_engine *e)
{
 if(!e||e->first_context||e->first_primary_context||e->pending_primary||e->first_retiring_context||e->last_retiring_context||e->retirement_depth)return 0;ssx3_ui_animations_close(&e->animations);e->lui_bytes=NULL;e->lui_size=0;return 1;
}

/*1A8110 constructs two empty context managers and clears its six
 * providers and data owners. Native NULL ends replace embedded list roots;
 * source manager self-pointers have no remaining integer/address contract. */
void ssx3_ui_engine_construct(struct ssx3_ui_engine *engine)
{
 *engine=(struct ssx3_ui_engine){0};
}
