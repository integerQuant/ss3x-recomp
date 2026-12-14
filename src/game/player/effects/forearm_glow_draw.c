#include "player/effects/forearm_glow.h"
#include "rendering/geometry/rotated_quad.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
int ssx3_player_forearm_glow_draw(const struct ssx3_player_forearm_glow *g,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!g||!r||!banks)return EINVAL;if(!g->active)return 0;
 if(!r->owner||!r->globals||!r->effect_assets||!r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;
 struct ssx3_render_state *s=r->current_draw_state;*s=r->globals->default_state;
 s->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[24];s->flags|=3u;
 s->raster&=0xffe3ffffu;s->raster&=0xfffe7fffu;s->raster=(s->raster&0xffff8a7fu)|0xa00u;
 s->sort_mode=(s->sort_mode&0xfeffffffu)|0x02000000u;s->sort_mode&=0xff00001fu;
 s->sort_mode=(s->sort_mode&0x03ffffffu)|0x1c000000u;s->raster=(s->raster&0xffffff9fu)|0x1cu;s->raster|=0x20000u;
 const float uv0[2]={0,0},uv1[2]={1,1};
 for(unsigned i=0;i<4;i++){
  float extent[2]={g->size[i],g->size[i]};
  struct ssx3_rotated_quad_input q={.center=g->position[i],.extent=extent,.uv0=uv0,.uv1=uv1,.color=g->color[i]};
  ssx3_native_produce_quad(r,banks,&q);if(r->native_error)break;
 }
 r->current_draw_state=saved;return r->native_error?EIO:0;
}
