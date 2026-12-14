#include "player/effects/effects.h"
#include "player/state/owner.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "scene/settings/setting_world.h"
#include "player/spray/game_splash.h"
#include <errno.h>
#include <string.h>
void ssx3_player_effects_process_initialize(struct ssx3_player_effects_process *p)
{
 p->wake_velocity_scale=-1500;
 /* The original data image owns these mutable process floats.  Pointer
  * inputs are borrowed at the real 13EB20 call, not copied into tuning. */
 static const uint32_t wake_bits[16]={0x3c23d70a,0x3f4ccccd,0x3f000000,0x3e800000,
  0x40000000,0x3e800000,0x402ccccd,0x41a00000,0x3eb33333,0x3f0a3d71,
  0x420c0000,0x42200000,0x40900000,0x3d4ccccd,0x3e800000,0x40000000};
 float *wake_values[]={&p->wake.scroll_e4,&p->wake.intensity_e8,&p->wake.intensity_ec,
  &p->wake.intensity_limit_f0,&p->wake.intensity_scale_f4,&p->wake.carve_threshold_f8,
  &p->wake.carve_scale_fc,&p->wake.carve_speed_1800,&p->wake.carve_limit_1804,
  &p->wake.spray_threshold_1808,&p->wake.spray_scale_180c,&p->wake.spray_speed_1810,
  &p->wake.spray_limit_1814,&p->wake.age_scale_1818,&p->wake.noise_scale_181c,&p->wake.phase_rate_1820};
 for(unsigned i=0;i<16;i++)memcpy(wake_values[i],&wake_bits[i],sizeof(float));
 p->wake.zero_vector=p->wake.initial_offset=p->wake.effect_color=NULL;p->wake.noise=NULL;
 ssx3_player_board_trail_tuning_initialize(&p->trail);
 ssx3_player_spark_tuning_initialize(&p->spark);
 ssx3_player_speed_boost_tuning_initialize(&p->boost);
 ssx3_player_air_tuning_initialize(&p->air);
 ssx3_player_anger_tuning_initialize(&p->anger);
 ssx3_player_color_pulse_tuning_initialize(&p->pulse);
 ssx3_player_spray_tuning_initialize(&p->spray);
 ssx3_player_forearm_glow_tuning_initialize(&p->glow);
 ssx3_player_special_process_initialize(&p->special);
 ssx3_player_distance_tuning_initialize(&p->distance);
 ssx3_splash_tuning_initialize(&p->splash);
}
int ssx3_player_effects_construct(struct ssx3_player *p,struct ssx3_renderer *r,
 const struct ssx3_player_effects_process *process)
{
 if(!p||!r||!r->owner||!r->owner->world||!process)return EINVAL;
 struct ssx3_player_effects *e=&p->physics.effects;
 if(e->construction_stage)return EBUSY;
 /* 139C0 supplies fresh 0x80000000 zero-filled Player backing. After
  * a complete native retirement, reuse establishes the same fresh child state. */
 memset(e,0,sizeof *e);
 struct ssx3_render_world *w=r->owner->world;int error;
 e->construction_stage=1;
 error=ssx3_player_board_wake_open(&e->board_wake,p->local_human_index,process->wake_velocity_scale,w->zero_vector);if(error)return error;
 e->construction_stage=2;error=ssx3_player_spark_construct(&e->spark,&process->spark,r);if(error)return error;
 e->construction_stage=3;error=ssx3_player_board_trail_open(&e->board_trail,&process->trail.uv,w->homogeneous_origin,w->zero_vector);if(error)return error;
 e->construction_stage=4;error=ssx3_player_speed_boost_construct(&e->boost,p);if(error)return error;
 e->construction_stage=5;ssx3_player_air_planes_reset(&e->planes);
 e->construction_stage=6;error=ssx3_player_air_construct(&e->air,p);if(error)return error;
 e->construction_stage=7;error=ssx3_player_anger_construct(&e->anger);if(error)return error;
 e->construction_stage=8;ssx3_player_color_pulse_reset(&e->pulse);
 e->construction_stage=9;error=ssx3_player_spray_construct(&e->spray,&process->spray,r,p);if(error)return error;
 e->construction_stage=10;ssx3_player_forearm_glow_reset(&e->glow);
 e->construction_stage=11;ssx3_player_special_reset(&e->special);
 return 0;
}
int ssx3_player_effects_reset(struct ssx3_player *p,struct ssx3_renderer *r,
 const struct ssx3_player_effects_process *process,struct ssx3_scene_setting_world *settings,
 const struct ssx3_game_splash_views *splash)
{
 if(!p||!r||!r->owner||!r->owner->world||!process)return EINVAL;
 struct ssx3_player_effects *e=&p->physics.effects;if(e->construction_stage!=11)return ENOTSUP;
 struct ssx3_render_world *w=r->owner->world;int error;
 error=ssx3_player_board_wake_reset(&e->board_wake,p->local_human_index,process->wake_velocity_scale,w->zero_vector);if(error)return error;
 error=ssx3_player_spark_reset(&e->spark,r);if(error)return error;
 error=ssx3_player_board_trail_reset(&e->board_trail,&process->trail.uv,w->homogeneous_origin,w->zero_vector);if(error)return error;
 ssx3_player_speed_boost_reset(&e->boost,p);
 ssx3_player_air_planes_reset(&e->planes);
 error=ssx3_player_air_reset(&e->air,p);if(error)return error;
 error=ssx3_player_anger_reset(&e->anger);if(error)return error;
 ssx3_player_color_pulse_reset(&e->pulse);
 error=ssx3_player_spray_reset(&e->spray,&process->spray,r,p);if(error)return error;
 ssx3_player_forearm_glow_reset(&e->glow);
 /* 13FA50 is an actual empty method; special state is not reset here. */
 if(!settings)return ENOTSUP;
 ssx3_scene_setting_world_invalidate_queries(settings);
 int32_t index=p->local_human_index;if(index<0)return 0;
 if(!splash)return ENOTSUP;if(index>=2)return ERANGE;
 if(splash->splash[index])ssx3_game_splash_reset(splash->splash[index]);
 return 0;
}
int ssx3_player_effects_close(struct ssx3_player *p)
{
 if(!p)return EINVAL;struct ssx3_player_effects *e=&p->physics.effects;
 while(e->construction_stage){
  switch(e->construction_stage){
  case 11:case 10:case 8:case 5:break;
  case 9:{int error=ssx3_player_spray_close(&e->spray);if(error)return error;break;}
  case 7:ssx3_player_anger_close(&e->anger);break;
  case 6:ssx3_player_air_close(&e->air);break;
  case 4:ssx3_player_speed_boost_close(&e->boost);break;
  case 3:ssx3_player_board_trail_close(&e->board_trail);break;
  case 2:{int error=ssx3_player_spark_close(&e->spark);if(error)return error;break;}
  case 1:ssx3_player_board_wake_close(&e->board_wake);break;
  default:return EINVAL;
  }
  --e->construction_stage;
 }
 return 0;
}
