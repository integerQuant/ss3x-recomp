#include "native_weather_producer.h"
#include "native_renderer_owner.h"
#include <stdlib.h>

static void execute(struct ssx3_command *command,struct ssx3_renderer *r)
{
 (void)command;
 if(!r->native_error)ssx3_native_weather_render(r,&r->owner->world->weather);
}
const struct ssx3_command_ops ssx3_weather_command_ops={execute};
/* 1C6139 constructs four original commands, two per selected bank. Their
 * ignored payload has no remaining runtime consumer or native storage. */
int ssx3_renderer_weather_pools_open(struct ssx3_renderer *r)
{
 if(r->weather_pools[0]||r->weather_pools[1])return 0;
 struct ssx3_weather_command *p=malloc(4*sizeof *p);if(!p)return 0;
 for(unsigned i=0;i<4;i++)p[i].base.ops=&ssx3_weather_command_ops;
 r->weather_pools[0]=p;r->weather_pools[1]=p+2;return 1;
}
void ssx3_renderer_weather_pools_close(struct ssx3_renderer *r)
{
 free(r->weather_pools[0]);r->weather_pools[0]=r->weather_pools[1]=NULL;r->weather_cursor=NULL;
}
void ssx3_native_produce_weather(struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 /* 1CEB50 copies the state before advancing its shared command cursor, and
  * copies texture selector 0 into selector 3 for the point-sprite material. */
 struct ssx3_render_state state=*r->current_draw_state;
 state.texture_id[3]=state.texture_id[0];
 if(r->weather_cursor>=r->weather_pools[0]+4){ssx3_renderer_native_fail(r);return;}
 struct ssx3_weather_command *command=r->weather_cursor++;
 if(!ssx3_command_bank_submit(r,banks,&command->base,&state))ssx3_renderer_native_fail(r);
}
