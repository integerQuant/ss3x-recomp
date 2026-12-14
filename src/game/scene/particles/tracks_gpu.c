#include "frontend/scenes/particles.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "player/presentation/animated_variant_pool.h"
#include "rendering/commands/command_banks.h"
#include "frontend/scenes/game_derived_particle.h"
#include <stdint.h>
#include <string.h>
static struct ssx3_animated_points_variant_command *reserve(struct ssx3_renderer *r)
{
 struct ssx3_animated_points_variant_command *base=r->animated_points_variant_pools[0];
 struct ssx3_animated_points_variant_command *p=r->animated_points_variant_cursor;
 if(!base||!p||p<base||p>=base+512){ssx3_renderer_native_fail(r);return NULL;}
 r->animated_points_variant_cursor=p+1;return p;
}
static uint32_t source_count(int32_t particles,int32_t segment_count,int32_t track_count)
{
 uint32_t product=(uint32_t)particles*(uint32_t)segment_count;int32_t signed_product;
 memcpy(&signed_product,&product,sizeof product);
 int32_t count=signed_product/track_count;
 if(count>=0x4000)count=0x4000;
 return (uint32_t)count;
}
/* The original 1C33A0 paired-track branch queues one command and clones it
 * for each subsequent block. The command owns its actual 195-vector backing;
 * unmodified values are copied, never reset or synthesized. */
static void produce_tracks(struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 struct ssx3_menu_particle_effect *effect,const struct ssx3_game_derived_particle *derived)
{
 const struct ssx3_particle_curve *curve=&effect->curve;
 if(!curve->particle_count)return;
 int32_t count=effect->track_count;
 if(count<=0||!effect->first_track||!effect->second_track||
    (size_t)count>effect->track_capacity||!r->current_draw_state||(derived&&!derived->extra_track)) {
  ssx3_renderer_native_fail(r);return;
 }
 struct ssx3_animated_points_variant_command *cmd=reserve(r);
 if(!cmd||!cmd->tracks){ssx3_renderer_native_fail(r);return;}
 cmd->track_variant=derived?1:0;
 int32_t block_size=derived?42:64;
 struct ssx3_render_state state=*r->current_draw_state;
 state.texture_id[3]=state.texture_id[0];
 if(!ssx3_command_bank_submit(r,banks,&cmd->base,&state)) {ssx3_renderer_native_fail(r);return;}
 cmd->first_word=curve->random_cursor;
 cmd->effect.color_scale[2]=curve->copy_fraction;
 float copies=ssx3_native_original_i32_f32(curve->additional_copies);
 cmd->effect.color_scale[3]=ssx3_native_original_sub_product(1.0f,copies,curve->copy_fraction);
 cmd->effect.time_control[3]=curve->scaled_lifetime;
 cmd->effect.color_scale[0]=1.0f;
 for(unsigned i=0;i<4;i++) {
  float color=ssx3_native_original_div_f32(curve->color_origin[i],127.5f);
  if(i<3)cmd->color_origin[i]=color;else cmd->color_alpha_scale=color;
  for(unsigned j=0;j<3;j++) {
   const float *variation=j==0?curve->color_variation_a:j==1?curve->color_variation_b:curve->color_slope;
   cmd->effect.color_basis[j][i]=ssx3_native_original_div_f32(variation[i],127.5f);
   const float *target=j<2?curve->target_variation[j]:curve->target_time_slope;
   cmd->effect.target_basis[j][i]=target[i];
   cmd->effect.motion_basis[j][i]=curve->motion_variation[j][i];
  }
  cmd->effect.destination[i]=curve->scaled_vector[i];
  cmd->target_origin[i]=curve->target_origin[i];
  cmd->motion_origin[i]=curve->motion_origin[i];
 }
 cmd->effect.lifetime_gate[0]=curve->phase_origin;
 uint32_t next_bits=(uint32_t)curve->additional_copies+1u;int32_t next;
 memcpy(&next,&next_bits,sizeof next);
 cmd->effect.color_scale[1]=ssx3_native_original_i32_f32(next);
 cmd->effect.size_envelope[0]=ssx3_native_original_mul_f32(r->globals->effect_size_scale,curve->radius_origin);
 cmd->effect.size_envelope[1]=ssx3_native_original_mul_f32(r->globals->effect_size_scale,curve->radius);
 cmd->effect.size_envelope[2]=ssx3_native_original_mul_f32(r->globals->effect_size_scale,curve->radius_delta);
 cmd->effect.lifetime_gate[1]=curve->phase_step;
 cmd->effect.time_control[0]=0.0f;
 cmd->effect.time_control[1]=curve->time_step;
 cmd->effect.motion_curve[2]=0.0f;
 float count_float=ssx3_native_original_i32_f32(count);
 float particles_float=ssx3_native_original_i32_f32(curve->particle_count);
 cmd->effect.motion_curve[3]=ssx3_native_original_div_f32(count_float,particles_float);
 int32_t index=0,local=0;
 while(index<count) {
  if(local==block_size) {
   uint32_t source_bits=(uint32_t)effect->track_cursor+(uint32_t)index+1u;
   int32_t source;memcpy(&source,&source_bits,sizeof source);
   int32_t slot=source%count;
   if(slot<0){ssx3_renderer_native_fail(r);return;}
   if(derived){
    memcpy(cmd->tracks->three_tracks[0][42],effect->first_track[slot],16);
    memcpy(cmd->tracks->three_tracks[1][42],effect->second_track[slot],16);
    memcpy(cmd->tracks->three_tracks[2][42],derived->extra_track[slot],16);
    cmd->tracks->three_tracks[0][42][3]=ssx3_native_original_i32_f32(42);
   }else{
    memcpy(cmd->tracks->two_tracks[0][64],effect->first_track[slot],16);
    memcpy(cmd->tracks->two_tracks[1][64],effect->second_track[slot],16);
    cmd->tracks->two_tracks[0][64][3]=ssx3_native_original_i32_f32(64);
   }
   cmd->point_count=source_count(curve->particle_count,block_size,count);
   struct ssx3_animated_points_variant_command *next_cmd=reserve(r);
   if(!next_cmd||!next_cmd->tracks){ssx3_renderer_native_fail(r);return;}
   cmd->next=&next_cmd->base;
   ssx3_native_animated_variant_clone(next_cmd,cmd);
   next_cmd->first_word=(cmd->first_word+cmd->point_count*9u)&0x7fffu;
   cmd=next_cmd;cmd->next=NULL;
   float block;uint32_t bits=derived?0x3f333333u:0x3f888889u;memcpy(&block,&bits,sizeof block);
   cmd->effect.time_control[0]=ssx3_native_original_add_f32(cmd->effect.time_control[0],block);
   local=0;
  }
  uint32_t source_bits=(uint32_t)effect->track_cursor+(uint32_t)index+1u;
  int32_t source;memcpy(&source,&source_bits,sizeof source);
  int32_t slot=source%count;
  if(slot<0){ssx3_renderer_native_fail(r);return;}
  if(derived){
   memcpy(cmd->tracks->three_tracks[0][local],effect->first_track[slot],16);
   cmd->tracks->three_tracks[0][local][3]=ssx3_native_original_i32_f32(local);
   memcpy(cmd->tracks->three_tracks[1][local],effect->second_track[slot],16);
   memcpy(cmd->tracks->three_tracks[2][local],derived->extra_track[slot],16);
  }else{
   memcpy(cmd->tracks->two_tracks[0][local],effect->first_track[slot],16);
   cmd->tracks->two_tracks[0][local][3]=ssx3_native_original_i32_f32(local);
   memcpy(cmd->tracks->two_tracks[1][local],effect->second_track[slot],16);
  }
  ++index;++local;
 }
 if(derived){for(unsigned i=0;i<3;i++)memcpy(cmd->tracks->three_tracks[i][local],cmd->tracks->three_tracks[i][local-1],16);}
 else{
  memcpy(cmd->tracks->two_tracks[0][local],cmd->tracks->two_tracks[0][local-1],16);
  memcpy(cmd->tracks->two_tracks[1][local],cmd->tracks->two_tracks[1][local-1],16);
  memcpy(cmd->tracks->values[130+local],cmd->tracks->values[129+local],16);
 }
 cmd->point_count=source_count(curve->particle_count,local,count);
 cmd->next=NULL;
 r->glyph_draw_count+=(uint32_t)count*(uint32_t)next*2u;
}
void ssx3_renderer_produce_animated_tracks_gpu(struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,struct ssx3_menu_particle_effect *effect)
{produce_tracks(r,banks,effect,NULL);}
void ssx3_renderer_produce_animated_color_tracks_gpu(struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,struct ssx3_game_derived_particle *effect)
{if(!r||!banks||!effect||!effect->base||!r->globals){if(r)ssx3_renderer_native_fail(r);return;}
 if(!r->globals->animated_tracks_disabled)produce_tracks(r,banks,effect->base,effect);}
