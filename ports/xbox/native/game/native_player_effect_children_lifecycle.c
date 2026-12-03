#include "native_player_effects.h"
#include "native_player_owner.h"
#include "native_menu_particles.h"
#include "native_renderer_internal.h"
#include "native_renderer_owner.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static float from_bits(uint32_t bits){float f;memcpy(&f,&bits,4);return f;}

/* Source child lifecycle: spark-update/native_player_spark.c. */
void ssx3_player_spark_tuning_initialize(struct ssx3_player_spark_tuning *t)
{
 memset(t,0,sizeof *t);t->velocity_scale=1.2f;t->forward_scale=0.25f;
 for(unsigned i=0;i<4;i++)t->sparkle_color[i]=1;
 t->sparkle_uv1[0]=t->sparkle_uv1[1]=1;
 struct ssx3_particle_curve_preset *v=&t->preset;
 v->samples_per_track=1;v->additional_copies=0;v->duration=-1;v->scale=1;
 v->radius_center=6;v->radius_end=6;v->radius=6;v->phase_center=4;
 v->vectors.motion_center[2]=600;v->vectors.motion_variation[0][0]=200;
 v->vectors.motion_variation[1][1]=200;v->vectors.motion_variation[2][2]=100;
 v->initial_velocity[2]=-800;v->vectors.motion_divisor=1;
 for(unsigned i=0;i<4;i++)v->color_start_argb[i]=1;
 v->color_end_argb[1]=from_bits(0x3e5cc63fu);
 v->color_end_argb[2]=from_bits(0x3e3851ecu);
 v->color_end_argb[3]=from_bits(0x3e0c49bau);
 v->texture_selector_base=14;v->raster_mode=1;v->texture_frame_count=8;v->texture_frame_rate=27;
}
int ssx3_player_spark_reset(struct ssx3_player_spark *s,struct ssx3_renderer *r)
{
 if(!s||!r||!r->owner||!r->owner->world||!r->globals||!r->effect_assets)return EINVAL;
 memcpy(s->orientation,r->owner->world->homogeneous_origin,sizeof s->orientation);
 memset(s->flags,0,sizeof s->flags);
 s->state[0]=s->state[1]=r->globals->default_state;
 for(unsigned i=0;i<2;i++) {
  struct ssx3_render_state *state=&s->state[i];
  state->raster=((state->raster|0x20000u)&0xffe3ffffu)&0xfffe7fffu;
  if(i==0)state->raster&=0xffff807fu;
  else state->raster=(state->raster&0xffff84ffu)|0x480u;
  state->sort_mode=((state->sort_mode&0xfeffffffu)|0x02000000u);
  state->sort_mode=(state->sort_mode&0x03ffffffu)|0x1c000000u;
  state->raster=(state->raster&0xffffff9fu)|0x1cu;
  state->texture_id[0]=(int16_t)(uint16_t)r->effect_assets->selectors[22];
 }
 s->state[1].flags|=3;return 0;
}
int ssx3_player_spark_construct(struct ssx3_player_spark *s,const struct ssx3_player_spark_tuning *t,struct ssx3_renderer *r)
{
 if(!s||!t||!r||!r->owner||!r->owner->world||!r->globals||!r->effect_assets||
    s->emitter||s->emitter_data||s->board_spark)return EINVAL;
 struct ssx3_render_world *world=r->owner->world;
 s->enabled=1;
 for(unsigned i=0;i<2;i++){
  s->state[i].flags=s->state[i].raster=s->state[i].sort_mode=0;
  for(unsigned j=0;j<4;j++)s->state[i].texture_id[j]=-1;
 }
 int e=ssx3_game_derived_particle_create(&s->emitter);if(e)return e;
 s->emitter_data=malloc(sizeof *s->emitter_data);if(!s->emitter_data)return ENOMEM;
 /* 1C89D0 advances target_origin before 13A220 has necessarily set the
  * curve vectors. Keep unobserved native backing defined until that write. */
 s->board_spark=calloc(1,sizeof *s->board_spark);if(!s->board_spark)return ENOMEM;
 s->board_spark->random_cursor=ssx3_game_random_next(&world->random)&0x7fffu;
 const float launch[4]={0,0,-3000,0};
 ssx3_particle_curve_initialize(s->board_spark,30,8,from_bits(0x3ecccccd),from_bits(0x3c449ba6),launch,1.5f,world->zero_vector);
 ssx3_particle_curve_set_radius(s->board_spark,7.5f,0,7.5f);
 ssx3_particle_curve_set_phase(s->board_spark,from_bits(0x3dcccccdu),from_bits(0x3e46a7f0u));
 memcpy(s->board_spark->target_time_slope,world->zero_vector,4*sizeof(float));
 s->board_spark->elapsed=ssx3_native_original_mul_f32(0.0f,s->board_spark->scale); /* 13AEC1 -> 1C8970(0) */
 *s->emitter_data=t->preset;s->emitter_data->vectors.motion_divisor=s->emitter_data->scale;
 float selector;memcpy(&selector,&s->emitter->base->curve.random_cursor,4);
 if(!ssx3_menu_particle_effect_configure(s->emitter->base,s->emitter_data,selector,
  world->identity_matrix,world->zero_vector,&r->globals->default_state,&world->random))return EIO;
 s->enabled=0;return ssx3_player_spark_reset(s,r);
}
int ssx3_player_spark_close(struct ssx3_player_spark *s)
{
 if(!s)return EINVAL;
 if(s->emitter){int e=ssx3_game_derived_particle_destroy(&s->emitter);if(e)return e;}
 free(s->emitter_data);s->emitter_data=NULL;free(s->board_spark);s->board_spark=NULL;return 0;
}

/* Source child lifecycle: boost/native_player_speed_boost.c. */
void ssx3_player_speed_boost_tuning_initialize(struct ssx3_player_speed_boost_tuning *t)
{
 *t=(struct ssx3_player_speed_boost_tuning){.board_length=75,.board_width=17.5f,
  .amount_low=400,.amount_high=200,.length_high=800,.length_low=400,.width_high=15,.width_low=6,
  .velocity_low=10,.velocity_high=100,.phase_rate={0.002f,0.005f,0.01f,0.01f},
  .ribbon_update=1,.ribbon_draw=1};
}
void ssx3_player_speed_boost_reset(struct ssx3_player_speed_boost *b,const struct ssx3_player *player)
{
 b->previous_cross[0]=1;b->previous_cross[1]=b->previous_cross[2]=0;b->previous_cross[3]=1;
 b->opacity=b->width=b->phase=b->total_distance=0;b->texture=57;
 b->edge_count=b->edge_cursor=b->ribbon_cursor=b->ribbon_count=0;
 b->previous_mode_one=0;b->ribbon_limit=player->local_human_index>=0?20:18;
}
int ssx3_player_speed_boost_construct(struct ssx3_player_speed_boost *b,const struct ssx3_player *player)
{
 if(!b||!player)return EINVAL;
 b->length=0; /* 139C0: enclosing 0x80000000 allocation zero-fills. */
 memset(b->ribbon_written,0,sizeof b->ribbon_written);
 b->ribbon=malloc(20*sizeof *b->ribbon);
 if(!b->ribbon)return ENOMEM;
 ssx3_player_speed_boost_reset(b,player);return 0;
}
void ssx3_player_speed_boost_close(struct ssx3_player_speed_boost *b)
{if(b){free(b->ribbon);b->ribbon=NULL;}}

/* Source child lifecycle: effect150/native_player_air_planes.c. */
void ssx3_player_air_planes_reset(struct ssx3_player_air_planes *p)
{p->count=0;p->cursor=0;}

/* Source child lifecycle: native_player_air_streamer.c. */
void ssx3_player_air_tuning_initialize(struct ssx3_player_air_tuning *t)
{uint32_t bits=0x3c23d70au;memcpy(&t->speed_scale,&bits,4);t->shade=0.5f;t->draw_option=0;t->force_37a18c=0;}
int ssx3_player_air_reset(struct ssx3_player_air_streamer *air,const struct ssx3_player *player)
{
 if(!air||!air->trail||!player)return EINVAL;
 air->cursor=air->count=0;air->phase=0;
 air->limit=player->local_human_index<0?18:25;return 0;
}
int ssx3_player_air_construct(struct ssx3_player_air_streamer *air,const struct ssx3_player *player)
{
 if(!air||air->trail||!player)return EINVAL;
 air->trail=malloc(25*sizeof *air->trail);if(!air->trail)return ENOMEM;
 return ssx3_player_air_reset(air,player);
}
void ssx3_player_air_close(struct ssx3_player_air_streamer *air)
{if(air){free(air->trail);air->trail=NULL;}}

/* Source child lifecycle: anger/native_player_anger.c. */
int ssx3_player_anger_construct(struct ssx3_player_anger *anger)
{
 if(!anger||anger->views)return EINVAL;
 anger->views=calloc(2,sizeof *anger->views);
 return anger->views?0:ENOMEM;
}
int ssx3_player_anger_reset(struct ssx3_player_anger *anger)
{if(!anger||!anger->views)return EINVAL;memset(anger->views,0,2*sizeof *anger->views);return 0;}
void ssx3_player_anger_close(struct ssx3_player_anger *anger)
{if(anger){free(anger->views);anger->views=NULL;}}
void ssx3_player_anger_tuning_initialize(struct ssx3_player_anger_tuning *t)
{
#include "native_player_anger_colors.inc"
}

/* Source child lifecycle: pulse/native_player_color_pulse.c. */
void ssx3_player_color_pulse_tuning_initialize(struct ssx3_player_color_pulse_tuning *t)
{ t->angular_rate=0x1.921fb6p+2f; }
void ssx3_player_color_pulse_reset(struct ssx3_player_color_pulse *p)
{
 const float first[4]={0.5f,1.0f,0.0f,0.0f};
 const float second[4]={0.7f,1.0f,0.7f,0.7f};
 p->phase=0;memcpy(p->first,first,sizeof first);memcpy(p->second,second,sizeof second);
 memcpy(p->current,first,sizeof first);
}

/* Source child lifecycle: remaining/native_player_forearm_glow.c. */
void ssx3_player_forearm_glow_tuning_initialize(struct ssx3_player_forearm_glow_tuning *t)
{ *t=(struct ssx3_player_forearm_glow_tuning){3.0f,15.0f,30.0f,0.9f,8.0f}; }
void ssx3_player_forearm_glow_reset(struct ssx3_player_forearm_glow *g){g->active=0;}
