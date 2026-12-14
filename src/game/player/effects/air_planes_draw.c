#include "player/effects/air_planes.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/commands/strip_producer.h"
#include <errno.h>
#include <string.h>
static void vertex(struct ssx3_native_strip_vertex *v,const float p[4],float u,float t,int32_t color)
{v->u=u;v->v=t;v->red=v->green=v->blue=v->alpha=color;memcpy(v->position,p,sizeof v->position);}
int ssx3_player_air_planes_draw(const struct ssx3_player_air_planes *p,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!p||!r||!banks)return EINVAL;if(p->count<=1)return 0;
 if(p->count>3||p->cursor<0)return ERANGE;
 if(!r->owner||!r->globals||!r->effect_assets||!r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;struct ssx3_render_state *s=r->current_draw_state;*s=r->globals->default_state;
 s->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[62];s->flags|=3u;s->raster&=0xffe3ffffu;s->raster&=0xfffe7fffu;s->raster=(s->raster&0xffff8a7fu)|0xa00u;
 s->sort_mode=(s->sort_mode&0xfeffffffu)|0x02000000u;s->sort_mode&=0xff00001fu;s->sort_mode=(s->sort_mode&0x03ffffffu)|0x1c000000u;s->raster=(s->raster&0xffffff9fu)|0x1cu;s->raster|=0x20000u;
 struct ssx3_native_strip_vertex v[4][8];int count[4]={0,1,0,1};vertex(&v[1][0],p->endpoints[1],0.5f,0,255);vertex(&v[3][0],p->endpoints[0],0.5f,0,255);
 for(int32_t i=0;i<p->count;i++){
  int slot=(p->cursor+i)%3;float t=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(ssx3_native_original_i32_f32(i)),ssx3_native_original_i32_f32(p->count-1)),1.0f));
  static const unsigned order[4][2]={{0,1},{1,2},{2,3},{3,0}};
  for(unsigned j=0;j<4;j++){float first=(j&1)?1.0f:0.0f;vertex(&v[j][count[j]++],p->quads[slot][order[j][0]],first,t,127);vertex(&v[j][count[j]++],p->quads[slot][order[j][1]],1.0f-first,t,127);}
 }
 for(unsigned i=0;i<4;i++){ssx3_native_produce_strip(r,banks,count[i],v[i]);if(r->native_error)break;}
 r->current_draw_state=saved;return r->native_error?r->native_error:0;
}
