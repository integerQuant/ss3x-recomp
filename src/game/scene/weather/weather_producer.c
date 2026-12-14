#include "scene/weather/weather_producer.h"
#include "rendering/renderer/owner.h"
#include <stdlib.h>

static void execute(struct ssx3_command *command,struct ssx3_renderer *r)
{
 struct ssx3_weather_command *c=(void *)command;
 if(c->owned&&c->cancelled)return;
 if(!c->owned||c->executed||!c->weather||!c->weather->pending_commands||!r->owner||
    !r->owner->world||c->weather!=&r->owner->world->weather){ssx3_renderer_native_fail(r);return;}
 c->executing=1;
 if(!r->native_error)ssx3_native_weather_render(r,c->weather);
 else ssx3_native_weather_clear(c->weather);
 c->executed=1;c->executing=0;--c->weather->pending_commands;
}
static void retire(struct ssx3_command *command)
{
 struct ssx3_weather_command *c=(void *)command;
 if(!c->executed&&!c->cancelled&&c->weather&&c->weather->pending_commands){
  if(!--c->weather->pending_commands)ssx3_native_weather_clear(c->weather);
 }
 c->weather=NULL;c->owned=c->executed=c->cancelled=c->executing=0;
}
const struct ssx3_command_ops ssx3_weather_command_ops={execute};
int ssx3_renderer_weather_pools_open(struct ssx3_renderer *r)
{
 if(r->weather_pools[0]||r->weather_pools[1])return 0;
 struct ssx3_weather_command *p=calloc(4,sizeof *p);if(!p)return 0;
 for(unsigned i=0;i<4;i++)p[i].base.ops=&ssx3_weather_command_ops;
 r->weather_pools[0]=p;r->weather_pools[1]=p+2;return 1;
}
int ssx3_renderer_weather_pools_close(struct ssx3_renderer *r)
{
 if(r->weather_pools[0])for(unsigned i=0;i<4;i++)if(r->weather_pools[0][i].owned)return 0;
 free(r->weather_pools[0]);r->weather_pools[0]=r->weather_pools[1]=NULL;r->weather_cursor=NULL;
 return 1;
}
int ssx3_renderer_weather_cancel(struct ssx3_renderer *r)
{
 if(!r||!r->owner||!r->owner->world)return 0;
 if(r->weather_pools[0])for(unsigned i=0;i<4;i++)if(r->weather_pools[0][i].executing)return 0;
 struct ssx3_native_weather *w=&r->owner->world->weather;
 if(r->weather_pools[0])for(unsigned i=0;i<4;i++){
  struct ssx3_weather_command *c=&r->weather_pools[0][i];
  if(c->owned&&!c->executed&&!c->cancelled&&c->weather==w){
   if(!w->pending_commands)return 0;
   c->cancelled=1;--w->pending_commands;
  }
 }
 if(w->pending_commands)return 0;
 ssx3_native_weather_clear(w);return 1;
}
void ssx3_native_produce_weather(struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 /* 1CEB50 copies the state before advancing its shared command cursor, and
  * copies texture selector 0 into selector 3 for the point-sprite material. */
 if(!r)return;
 if(!banks){ssx3_renderer_native_fail(r);return;}
 if(r->native_error)return;
 if(!r->current_draw_state||!r->owner||!r->owner->world||!r->weather_pools[0]||!r->weather_cursor||
    r->weather_cursor<r->weather_pools[0]||r->weather_cursor>=r->weather_pools[0]+4||r->weather_cursor->owned){ssx3_renderer_native_fail(r);return;}
 struct ssx3_render_state state=*r->current_draw_state;
 state.texture_id[3]=state.texture_id[0];
 struct ssx3_weather_command *command=r->weather_cursor++;
 struct ssx3_command_record *record=ssx3_command_bank_reserve(r,banks,&state);
 if(!record){ssx3_renderer_native_fail(r);return;}
 command->weather=&r->owner->world->weather;
 if(command->weather->pending_commands==UINT32_MAX){command->weather=NULL;ssx3_renderer_native_fail(r);return;}
 ++command->weather->pending_commands;
 command->owned=1;command->executed=command->cancelled=command->executing=0;
 if(!ssx3_command_record_attach_owned(record,&command->base,retire)){
  retire(&command->base);ssx3_renderer_native_fail(r);
 }
}
