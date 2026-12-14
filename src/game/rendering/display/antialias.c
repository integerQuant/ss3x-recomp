#include "rendering/display/antialias.h"
#include "rendering/commands/command_banks.h"
#include "rendering/renderer/internal.h"
#include "rendering/startup/graphics_owner.h"
#include "platform/common/video_quality.h"
#include <stdlib.h>
#include <string.h>
struct antialias_command {
 struct ssx3_command base;
 unsigned mode,count;
 int32_t viewport[2][4];
};
static void antialias_execute(struct ssx3_command *base,struct ssx3_renderer *r)
{
 struct antialias_command *c=(void *)base;struct ssx3_graphics *g=r->graphics;
 if(!g||!r->default_color_target||!ssx3_renderer_set_targets(r,r->default_color_target,r->default_depth_target))goto failed;
 if(g->target_samples>1)return;
 for(unsigned i=0;i<c->count;i++){
  int64_t x0=c->viewport[i][0],y0=c->viewport[i][1];
  int64_t x1=x0+c->viewport[i][2],y1=y0+c->viewport[i][3];
  if(x0<0)x0=0;if(x0>640)x0=640;if(y0<0)y0=0;if(y0>480)y0=480;
  if(x1<0)x1=0;if(x1>640)x1=640;if(y1<0)y1=0;if(y1>480)y1=480;
  if(x1<=x0||y1<=y0)continue;
  uint32_t rect[4];rect[0]=(uint32_t)((uint64_t)x0*g->target_width/640u);rect[1]=(uint32_t)((uint64_t)y0*g->target_height/480u);
  rect[2]=(uint32_t)((uint64_t)x1*g->target_width/640u)-rect[0];rect[3]=(uint32_t)((uint64_t)y1*g->target_height/480u)-rect[1];
  if(!rect[2]||!rect[3])continue;
  if(!ssx3_graphics_antialias(g,c->mode,i,rect))goto failed;
 }
 return;
failed:
 ssx3_renderer_native_fail(r);
}
static void antialias_destroy(struct ssx3_command *base){free(base);}
static const struct ssx3_command_ops antialias_ops={antialias_execute};
int ssx3_renderer_antialias_queue(struct ssx3_renderer *r,struct ssx3_command_banks *b,unsigned quality,unsigned count,const int32_t viewport[2][4])
{
 if(quality!=SSX3_HOST_AA_FXAA&&quality!=SSX3_HOST_AA_SMAA)return 1;
 if(!r||!b||!r->globals||!viewport||count>2)return 0;
 if(!count)return 1;
 struct antialias_command *c=calloc(1,sizeof *c);if(!c)return 0;
 c->base.ops=&antialias_ops;c->mode=quality==SSX3_HOST_AA_FXAA?1u:2u;c->count=count;
 memcpy(c->viewport,viewport,sizeof c->viewport);
 struct ssx3_render_state state=r->globals->default_state;
 state.sort_mode=(state.sort_mode&0x03ffffffu)|(32u<<26);
 for(unsigned i=0;i<4;i++)state.texture_id[i]=-1;
 enum ssx3_render_layer layer=r->command_layer;r->command_layer=SSX3_RENDER_LAYER_POSTPROCESS;
 struct ssx3_command_record *record=ssx3_command_bank_reserve(r,b,&state);r->command_layer=layer;
 if(!record||!ssx3_command_record_attach_owned(record,&c->base,antialias_destroy)){free(c);ssx3_renderer_native_fail(r);return 0;}
 return 1;
}
