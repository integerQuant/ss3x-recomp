#include "player/presentation/particle_presentation.h"
#include "player/effects/spark.h"
#include "frontend/scenes/game_derived_particle.h"
#include "frontend/scenes/particles.h"
#include "rendering/geometry/rotated_quad.h"
#include "player/presentation/animated_points_producer.h"
#include <string.h>
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include <errno.h>
int ssx3_player_spark_draw(struct ssx3_player_spark *spark,const struct ssx3_player_spark_tuning *tuning,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_menu_particle_modes *modes)
{
 if(!spark||!tuning||!r||!banks||!spark->emitter||!spark->emitter->base)return EINVAL;
 if(spark->emitter->base->active_entries>0){int e=ssx3_game_derived_particle_draw(spark->emitter,7,r,banks,modes);if(e)return e;}
 return ssx3_player_spark_geometry(spark,tuning,r,banks);
}
int ssx3_player_spark_geometry(const struct ssx3_player_spark *spark,const struct ssx3_player_spark_tuning *tuning,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!spark||!tuning||!r||!banks)return EINVAL;
 if(spark->flags[0]){
  if(!spark->board_spark||!r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
  struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;*r->current_draw_state=spark->state[0];
  int e=ssx3_player_spark_curve_draw(spark->board_spark,r,banks);r->current_draw_state=saved;if(e)return e;
 }
 if(!spark->flags[1])return 0;
 if(!r->current_draw_state||!ssx3_renderer_state_scope_available(r))return ENODATA;
 struct ssx3_render_state *saved=r->current_draw_state;saved[1]=saved[0];r->current_draw_state=saved+1;*r->current_draw_state=spark->state[1];
 for(unsigned i=0;i<3;i++){
  float extent[2]={spark->spark_size[i],spark->spark_size[i]};
  struct ssx3_rotated_quad_input q={.center=spark->spark_position[i],.extent=extent,.uv0=tuning->sparkle_uv0,.uv1=tuning->sparkle_uv1,.color=tuning->sparkle_color};
  ssx3_native_produce_quad(r,banks,&q);if(r->native_error)break;
 }
 r->current_draw_state=saved;return r->native_error?EIO:0;
}

int ssx3_player_spark_curve_draw(const struct ssx3_particle_curve *c,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 if(!c||!r||!banks)return EINVAL;
 if(!r->animated_points_pools[0]||!r->animated_points_cursor)return ENODATA;
 struct ssx3_animated_points_input input={0};memcpy(&input.count_word,&c->particle_count,4);input.frame_index=c->additional_copies;
 input.phase_initial=c->elapsed;input.phase_step=c->time_step;input.size_input[0]=c->radius;input.size_input[1]=c->phase_step;input.size_input[2]=c->radius_origin;input.size_input[3]=c->phase_origin;input.size_input[4]=c->radius_delta;
 input.progress_rate=c->copy_fraction;input.time_step=c->scaled_lifetime;input.first_word=c->random_cursor;
 memcpy(input.destination,c->scaled_vector,16);memcpy(input.target[0],c->target_origin,16);memcpy(input.target[1],c->target_variation[0],16);memcpy(input.target[2],c->target_variation[1],16);memcpy(input.target[3],c->target_time_slope,16);
 memcpy(input.motion[0],c->motion_origin,16);for(unsigned i=0;i<3;i++)memcpy(input.motion[i+1],c->motion_variation[i],16);
 memcpy(input.color[0],c->color_origin,16);memcpy(input.color[1],c->color_variation_a,16);memcpy(input.color[2],c->color_variation_b,16);memcpy(input.color[3],c->color_slope,16);
 ssx3_native_produce_animated_points(r,banks,&input);return r->native_error?r->native_error:0;
}
