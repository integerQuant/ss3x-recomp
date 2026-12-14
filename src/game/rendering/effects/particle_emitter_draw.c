#include "rendering/effects/particle_emitter_draw.h"
#include "scene/particles/curve.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "player/presentation/animated_points_producer.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
int ssx3_particle_emitter_draw(struct ssx3_particle_emitter *e,const struct ssx3_render_world *render,struct ssx3_renderer *r)
{
 if(!e||!r||!render)return EINVAL;
 if(!r->owner||r->owner->world!=render||!r->camera_matrix)return ENODATA;
 static const uint32_t raster_modes[7]={7,5,9,1,1,1,UINT32_MAX};
 struct ssx3_particle_curve *c=&e->curve;
  if(e->finished)return 0;
  float matrix[16];memcpy(matrix,r->first_transform,sizeof matrix);ssx3_native_matrix_multiply(matrix,r->camera_matrix);
  if(ssx3_native_box_visibility(e->bounds.minimum,e->bounds.maximum,matrix)==1)return 0;
  if(!e->enabled)return 0;
  if(e->raster_mode<0||e->raster_mode>=7||!r->effect_assets)return ENOTSUP;
  uint32_t bits=(uint32_t)e->texture_base+ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(e->texture_frame));
  int32_t texture;memcpy(&texture,&bits,4);if(texture<0||texture>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
  if(!r->animated_points_pools[0]||!r->animated_points_cursor||!ssx3_renderer_state_scope_available(r))return ENODATA;
  struct ssx3_render_state *state=r->current_draw_state;state[1]=state[0];r->current_draw_state=state+1;
  struct ssx3_render_state *current=r->current_draw_state;
  current->sort_mode=(current->sort_mode&0x03ffffffu)|0x1c000000u;
  current->raster|=0x20000u;current->raster&=~0x1d8000u;
  current->raster=(current->raster&~0x7f80u)|(20u<<7);
  current->raster=(current->raster&~0x7cu)|((raster_modes[e->raster_mode]<<2)&0x7cu);
  current->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[texture];
  struct ssx3_animated_points_input input={0};
  memcpy(&input.count_word,&c->particle_count,4);input.frame_index=c->additional_copies;
  input.phase_initial=c->elapsed;input.phase_step=c->time_step;
  input.size_input[0]=c->radius;input.size_input[1]=c->phase_step;input.size_input[2]=c->radius_origin;
  input.size_input[3]=c->phase_origin;input.size_input[4]=c->radius_delta;
  input.progress_rate=c->copy_fraction;input.time_step=c->scaled_lifetime;input.first_word=c->random_cursor;
  memcpy(input.destination,c->scaled_vector,16);memcpy(input.target[0],c->target_origin,16);
  memcpy(input.target[1],c->target_variation[0],16);memcpy(input.target[2],c->target_variation[1],16);
  memcpy(input.target[3],c->target_time_slope,16);memcpy(input.motion[0],c->motion_origin,16);
  for(unsigned i=0;i<3;i++)memcpy(input.motion[i+1],c->motion_variation[i],16);
  memcpy(input.color[0],c->color_origin,16);memcpy(input.color[1],c->color_variation_a,16);
  memcpy(input.color[2],c->color_variation_b,16);memcpy(input.color[3],c->color_slope,16);
  ssx3_native_produce_animated_points(r,&r->owner->commands,&input);r->current_draw_state=state;
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 return 0;
}
