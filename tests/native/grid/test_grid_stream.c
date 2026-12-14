#define _POSIX_C_SOURCE 200809L
#include "services/process/game_process_context.h"
#include "gameplay/world/world.h"
#include "grid/world/course_progress.h"
#include "services/process/game_scheduler.h"
#include "rendering/startup/process.h"
#include "scene/settings/setting_actor.h"
#include "scene/lighting/region.h"
#include "player/loading/resources.h"
#include "services/game/game_services.h"
#include "services/modes/game_mode_selection.h"
#include "rendering/commands/command_banks.h"
#include "services/startup/startup_archives.h"
#include "player/effects/effects.h"
#include "player/spray/game_splash.h"
#include <float.h>
#include <math.h>
#include "player/state/owner.h"
#include "physics/control/human.h"
#include "physics/control/input.h"
#include "physics/control/start_input.h"
#include "player/state/process.h"
#include "player/state/service_scale.h"
#include "services/game/game_services_data.h"
#include "physics/world/surface_properties.h"
#include "replay/replay_owner.h"
#include "frontend/ui/input.h"
#include "player/state/focus.h"
#include "gameplay/metrics/metrics.h"
#include "gameplay/metrics/scores.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int ssx3_test_script_scope(void);
int ssx3_test_player_world(struct ssx3_gameplay_world *,const void *,size_t,const void *,size_t);

static double monotonic_seconds(void)
{struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))abort();return t.tv_sec+t.tv_nsec/1e9;}
static int file_job(struct ssx3_native_file_channel *files,struct ssx3_native_file_request *q)
{
 int e=0;if(!ssx3_native_file_submit(files,q))return EIO;
 if(!ssx3_native_file_wait(files,q,&e)||!ssx3_native_file_retire(files,q))abort();
 return q->result.status==SSX3_NATIVE_FILE_OK?0:(q->result.native_error?q->result.native_error:EIO);
}
/* The asynchronous file service needs the real Source callback pump while
 * its worker is pending. Reuse its normal actor wait; never fabricate a tick
 * or request completion, and bound only the fixture's wall-clock duration. */
static int pump_files(struct ssx3_native_file_channel *files,double deadline)
{
 if(monotonic_seconds()>=deadline)return ETIMEDOUT;
 int e=0;return ssx3_native_file_pump_actor(files,&e)?0:(e?e:EIO);
}
static int32_t game_tick(const struct ssx3_native_game_scheduler *scheduler)
{uint32_t value=ssx3_native_game_scheduler_elapsed_ticks(scheduler);int32_t tick;memcpy(&tick,&value,4);return tick;}

static int check_player_special_events(void)
{
 struct ssx3_player_special_mode s={0};struct ssx3_player_special_process p;
 ssx3_player_special_process_initialize(&p);int e;
 /*Simultaneous tap/commit/reset follows tap priority. A held edge is
  * discarded until an actual no-edge update clears debounce. */
 s.flags=0x80;
 for(int i=0;i<3;i++)ssx3_player_special_event(&s,i);
 e=ssx3_player_special_consume_events(&s,&p);if(e)return e;
 if(s.taps!=1||s.flags!=0x81||s.index||s.state)return EIO;
 ssx3_player_special_event(&s,0);e=ssx3_player_special_consume_events(&s,&p);if(e)return e;
 if(s.taps!=1||s.flags!=0x81)return EIO;
 e=ssx3_player_special_consume_events(&s,&p);if(e)return e;
 if(s.flags!=0x80)return EIO;
 s.taps=255;ssx3_player_special_event(&s,0);
 e=ssx3_player_special_consume_events(&s,&p);if(e||s.taps||s.flags!=0x81)return EIO;
 e=ssx3_player_special_consume_events(&s,&p);if(e)return e;
 ssx3_player_special_event(&s,1);e=ssx3_player_special_consume_events(&s,&p);
 if(e||s.state!=-1||s.index||s.flags!=0x81)return EIO;
 /*A consecutive reset edge is also declined; rearmed reset clears ALL four
  * source bytes, including the otherwise preserved high flag bit. */
 ssx3_player_special_event(&s,2);e=ssx3_player_special_consume_events(&s,&p);if(e||s.state!=-1)return EIO;
 e=ssx3_player_special_consume_events(&s,&p);if(e)return e;
 ssx3_player_special_event(&s,2);e=ssx3_player_special_consume_events(&s,&p);
 if(e||s.state||s.index||s.taps||s.flags)return EIO;
 s.state=1;ssx3_player_special_event(&s,2);e=ssx3_player_special_consume_events(&s,&p);
 if(e||s.flags!=3||p.cooldown)return EIO;
 e=ssx3_player_special_consume_events(&s,&p);if(e)return e;
 ssx3_player_special_event(&s,1);ssx3_player_special_event(&s,2);
 e=ssx3_player_special_consume_events(&s,&p);if(e||s.flags!=3||p.cooldown!=8)return EIO;
 e=ssx3_player_special_consume_events(&s,&p);if(e)return e;
 /*0x70 is NOT the cooldown command0x60; the tap bit prevents equality. */
 for(int i=0;i<3;i++)ssx3_player_special_event(&s,i);
 e=ssx3_player_special_consume_events(&s,&p);if(e||s.flags!=1||p.cooldown!=8)return EIO;
 ssx3_player_special_reset(&s);s.index=-1;ssx3_player_special_event(&s,1);
 if(ssx3_player_special_consume_events(&s,&p)!=ERANGE||s.flags!=1||s.index!=-1)return EIO;
 ssx3_player_special_reset(&s);s.index=9;ssx3_player_special_event(&s,1);
 if(ssx3_player_special_consume_events(&s,&p)!=ERANGE||s.flags!=1||s.index!=9)return EIO;
 /*118D0's source class gate precedes cooldown, event consumption and even
  * service acquisition. This is a numeric class input, not a fake AI owner. */
 struct ssx3_player *base=calloc(1,sizeof *base);if(!base)return ENOMEM;
 p.cooldown=3;int native=0;struct ssx3_player_special_mode before=s;
 e=ssx3_player_special_update(&s,&p,base,NULL,NULL,NULL,NULL,NULL,&native);free(base);
 if(e||native||p.cooldown!=3||memcmp(&before,&s,sizeof s))return EIO;
 return 0;
}
static float speed_response(float row,float previous,float keep,int penalty)
{
 float target=ssx3_native_original_mul_f32(row,0x1.bc71c8p+4f);
 if(penalty)target=ssx3_native_original_mul_f32(target,0.98f);
 double x=ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(1.0f,keep),target);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(x,
  ssx3_native_pc24_mul_pair_extended(keep,previous)));
}
static int check_player_speed_limit(void)
{
 struct ssx3_character_process *c=calloc(1,sizeof *c);
 struct ssx3_game_services_data *d=calloc(1,sizeof *d);
 struct ssx3_player *p=calloc(1,sizeof *p);
 if(!c||!d||!p){free(c);free(d);free(p);return ENOMEM;}
 struct ssx3_player_process t;ssx3_player_process_construct(&t);memset(t.speed_table,0,sizeof t.speed_table);
 struct ssx3_surface_properties rows[SSX3_SURFACE_PROPERTY_COUNT]={0};
 struct ssx3_surface_properties_cache surfaces={.rows=rows};
 int e=0;double ratio=0;
 #define SPEED_CHECK(condition) do {if(!(condition)){fprintf(stderr,"Speed numeric line=%d value=%g ratio=%g\n",__LINE__,p->speed_limit_350,ratio);e=EIO;goto done;}} while(0)
 #define SPEED_RUN() SPEED_CHECK(!ssx3_player_control_speed_limit(p,&t,c,d,&surfaces))
 c->active_selections[0]=3;
 c->selections[3].identity=0;c->selections[3].flags=1;c->selections[3].character=2;
 d->current_selections[3].character=7; /*NOT the57130 character source. */
 c->value_defaults[2].values[0]=55;c->value_defaults[2].limits[0]=11;
 d->current_values[1][2][0]=59;
 SPEED_CHECK(!ssx3_player_service_speed(c,d,0,0,&ratio)&&ratio==1.0);
 SPEED_CHECK(!ssx3_player_service_speed(c,d,0,7,&ratio)&&ratio==ssx3_native_pc24_divide_memory(7.0,11.0f));
 c->selections[3].identity=-1;d->current_values[2][2][0]=(uint8_t)-9;
 SPEED_CHECK(!ssx3_player_service_speed(c,d,0,-999,&ratio)&&ratio==ssx3_native_pc24_divide_memory(-1.0,11.0f));
 d->current_values[2][2][0]=128;
 SPEED_CHECK(!ssx3_player_service_speed(c,d,0,0,&ratio)&&ratio==ssx3_native_pc24_divide_memory(-25.0,11.0f));
 c->value_defaults[2].limits[0]=(uint8_t)-5;
 SPEED_CHECK(!ssx3_player_service_speed(c,d,0,0,&ratio)&&ratio==5.0);
 c->value_defaults[2].limits[0]=0;d->current_values[2][2][0]=5;
 SPEED_CHECK(!ssx3_player_service_speed(c,d,0,0,&ratio)&&isinf(ratio)&&ratio>0);
 d->current_values[2][2][0]=0;
 SPEED_CHECK(!ssx3_player_service_speed(c,d,0,0,&ratio)&&isnan(ratio));
 d->current_selections[3].flags=4;c->selections[3].character=-1;
 SPEED_CHECK(!ssx3_player_service_speed(c,d,0,0,&ratio)&&ratio==0.5);
 /*Independent current-snapshot bit4 short-circuits both stat and limit. */
 p->channels[SSX3_PLAYER_CAMERA_290].current=0.5f;rows[0].parameter04=0.25f;
 p->camera_scalar_368=0.25f;p->reset.value_600=97;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==0&&p->reset.value_600==0);
 /*36520 is an EXPLICIT component constructor input here, not an executed
  * enclosing game caller. Its coefficients are shared mutable process data. */
 ssx3_player_speed_table_initialize(&t);
 static const float first[3][4][2]={{{70,75},{75,80},{80,85},{90,95}},
  {{79,84},{84,89},{89,94},{99,104}},{{90,95},{95,100},{100,105},{110,115}}};
 for(unsigned i=0;i<2;i++)for(unsigned j=0;j<3;j++)for(unsigned k=0;k<4;k++)for(unsigned l=0;l<2;l++)
  SPEED_CHECK(t.speed_table[i][j][k][l]==first[j][k][l]+5.0f*(float)i);
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==speed_response(91.75f,0,0.9f,0));
 p->speed_limit_350=0;rows[0].parameter04=-0.25f;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==speed_response(86.75f,0,0.9f,0));
 p->speed_limit_350=5000;rows[0].parameter04=0.25f;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==speed_response(91.75f,5000,0.97f,0));
 p->camera_scalar_368=0;p->current_stance=1;p->speed_limit_350=0;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==speed_response(86.75f,0,0.9f,1));
 p->spawn_stance=1;p->speed_limit_350=0;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==speed_response(86.75f,0,0.9f,0));
 /*57130's retained result passes through +1/-1, which is observably NOT
  * a removable algebraic identity at PC24. All table corners are constant. */
 c->selections[3].character=2;c->value_defaults[2].limits[0]=127;d->current_selections[3].flags=0;
 p->speed_stat_override_adc=1;p->speed_limit_350=0;
 for(unsigned i=0;i<2;i++)for(unsigned j=0;j<3;j++)for(unsigned k=0;k<4;k++)for(unsigned l=0;l<2;l++)
  t.speed_table[i][j][k][l]=i?128.0f:0.0f;
 SPEED_CHECK(!ssx3_player_service_speed(c,d,0,1,&ratio));
 float quantized=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(
  ssx3_native_pc24_add_memory_extended(ratio,1.0f),1.0f));
 SPEED_CHECK(quantized!=(float)ratio);
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==speed_response(quantized*128.0f,0,0.9f,0)&&
  p->speed_limit_350!=speed_response((float)ratio*128.0f,0,0.9f,0));
 d->current_selections[3].flags=4;p->speed_stat_override_adc=0;
 /*Make tiers observable independently of interpolation, including NaN's
  * original tier3 choice and exact threshold neighbors. */
 for(unsigned i=0;i<2;i++)for(unsigned j=0;j<3;j++)for(unsigned k=0;k<4;k++)for(unsigned l=0;l<2;l++)
  t.speed_table[i][j][k][l]=10.0f+(float)k;
 const float boosts[8]={nextafterf(0.1f,0),0.1f,nextafterf(0.4f,0),0.4f,nextafterf(0.8f,0),0.8f,NAN,-0.0f};
 const unsigned tiers[8]={0,1,1,2,2,3,3,0};
 for(unsigned i=0;i<8;i++){
  p->camera_scalar_368=boosts[i];p->speed_limit_350=0;
  SPEED_RUN();SPEED_CHECK(p->speed_limit_350==speed_response(10.0f+(float)tiers[i],0,0.9f,0));
 }
 p->camera_scalar_368=NAN;p->speed_limit_350=0;p->spawn_stance=0;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==speed_response(13.0f,0,0.9f,1));
 p->spawn_stance=1;p->camera_scalar_368=-0.0f;
 /*Mode1's forced value retains600; other nonzero modes ignore the ground
  * surface and lean, but clear600. This is not a fabricated mode transition. */
 p->physics.mode=1;p->surface_material_index=-1;p->reset.value_600=97;
 p->channels[SSX3_PLAYER_CAMERA_290].current=NAN;p->speed_limit_350=NAN;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==0x1.a0aaacp+11f&&p->reset.value_600==97);
 p->physics.mode=3;p->speed_limit_350=0;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==speed_response(10.0f,0,0.9f,0)&&!p->reset.value_600);
 /*Super mode sets a FLOOR, not a cap; unordered chooses378 too. */
 p->effect_mode_360=11;p->effect_scalar_378=4000;p->camera_scalar_368=1;p->speed_limit_350=0;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==4000);
 p->speed_limit_350=5000;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==speed_response(13.0f,5000,0.97f,0)&&p->speed_limit_350>4000);
 p->speed_limit_350=NAN;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==4000);
 p->effect_scalar_378=NAN;
 SPEED_RUN();SPEED_CHECK(isnan(p->speed_limit_350));
 p->effect_mode_360=0;p->camera_scalar_368=0;p->physics.mode=0;p->surface_material_index=0;
 p->channels[SSX3_PLAYER_CAMERA_290].current=2;rows[0].parameter04=-2;p->speed_limit_350=0;
 memset(t.speed_table,0,sizeof t.speed_table);t.speed_table[0][0][0][0]=8;
 SPEED_RUN();SPEED_CHECK(p->speed_limit_350==speed_response(-8.0f,0,0.97f,0));
 /*Native admission errors cannot clear600 or publish a partial speed. */
 p->surface_material_index=19;p->speed_limit_350=17;p->reset.value_600=97;
 SPEED_CHECK(ssx3_player_control_speed_limit(p,&t,c,d,&surfaces)==ERANGE&&p->speed_limit_350==17&&p->reset.value_600==97);
 p->surface_material_index=0;d->current_selections[3].flags=0;c->selections[3].character=-1;
 SPEED_CHECK(ssx3_player_control_speed_limit(p,&t,c,d,&surfaces)==ERANGE&&p->speed_limit_350==17&&p->reset.value_600==97);
 done:
 #undef SPEED_RUN
 #undef SPEED_CHECK
 free(c);free(d);free(p);return e;
}
static int check_player_control_channels(void)
{
 struct ssx3_player *p=calloc(1,sizeof *p);if(!p)return ENOMEM;
 struct ssx3_player_process t;ssx3_player_process_construct(&t);
 struct ssx3_player_channel *b=&p->channels[SSX3_PLAYER_BEND_284],*c=&p->channels[SSX3_PLAYER_CAMERA_290];
 int e=0;b->current=0.25f;c->target=23.0f;c->step=24.0f;
 ssx3_player_control_pose_channels(p,&t,1.0f,0.0f);
 if(b->target!=0.0f||fabsf(b->step-0.04166241f)>0.000001f||c->target!=23.0f||c->step!=24.0f){e=EIO;goto done;}
 b->current=0;b->target=23;b->step=24;c->current=0.2f;
 ssx3_player_control_pose_channels(p,&t,0.0f,1.0f);
 if(c->target!=0||fabsf(c->step-0.10000182f)>0.000001f||b->target!=23||b->step!=24){e=EIO;goto done;}
 c->current=0;p->channels[SSX3_PLAYER_BEND_260].current=-0.5f;
 p->velocity[0]=p->surface_tangent[0]=1.0f;
 ssx3_player_control_pose_channels(p,&t,0.0f,0.5f);
 if(b->target!=-0.5f||fabsf(b->step-0.02083120f)>0.000001f||c->target!=0){e=EIO;goto done;}
 p->velocity[0]=-1.0f;
 ssx3_player_control_pose_channels(p,&t,0.0f,0.5f);
 if(b->target!=0.0f||!signbit(b->target)){e=EIO;goto done;}
 p->velocity[0]=1.0f;b->current=-0.2f;p->channels[SSX3_PLAYER_BEND_260].current=0.0f;
 ssx3_player_control_pose_channels(p,&t,0.0f,-0.5f);
 if(b->target!=0.5f){e=EIO;goto done;}
 b->current=NAN;
 ssx3_player_control_pose_channels(p,&t,1.0f,0.0f);
 if(b->target!=0||!isfinite(b->step)){e=EIO;goto done;}
 b->current=0;c->current=NAN;
 ssx3_player_control_pose_channels(p,&t,1.0f,0.0f);
  if(c->target!=1||!isnan(c->step)){e=EIO;goto done;}
  ssx3_player_channels_reset(p->channels);
  struct ssx3_player_channel *steer=&p->channels[SSX3_PLAYER_BEND_260],*roll=&p->channels[SSX3_PLAYER_CHANNEL_5];
  /*2C7C0 uses an SSE four-lane speed, PC24 division, stored difference,
   * authored clamps and the material multiplier AFTER clamping. */
  memset(p->velocity,0,sizeof p->velocity);
  ssx3_player_control_steer_channel(p,&t,1.0f);
  if(steer->target!=0||steer->step!=ssx3_native_original_mul_f32(0.1f,0x1.111112p-6f)){e=EIO;goto done;}
  p->velocity[3]=1000.0f; /*The W lane must not be discarded. */
  ssx3_player_control_steer_channel(p,&t,-1.0f);
  if(steer->target!=-1||steer->step!=ssx3_native_original_mul_f32(t.control_steer_rate,0x1.111112p-6f)){e=EIO;goto done;}
  t.control_steer_rate=100.0f;t.control_steer_limit=2.0f;t.control_steer_surface=0.25f;
  for(int material=0;material<15;material++){
   p->surface_material_index=material;ssx3_player_control_steer_channel(p,&t,1.0f);
   float rate=material==2||material==3||material==13?0.5f:2.0f;
   if(steer->target!=1||steer->step!=ssx3_native_original_mul_f32(rate,0x1.111112p-6f)){e=EIO;goto done;}
  }
  p->velocity[3]=NAN;p->surface_material_index=0;
  ssx3_player_control_steer_channel(p,&t,0.5f);
  if(steer->target!=0.5f||!isfinite(steer->step)){e=EIO;goto done;}
  ssx3_player_control_steer_channel(p,&t,NAN);
  if(!isnan(steer->target)||!isnan(steer->step)){e=EIO;goto done;}
  roll->current=1.0f;ssx3_player_control_channel_29c(p,&t,1.0f);
  if(roll->target!=1||roll->step!=ssx3_native_original_mul_f32(0.1f,0x1.111112p-6f)){e=EIO;goto done;}
  ssx3_player_control_channel_29c(p,&t,-1.0f);
  if(roll->target!=-1||roll->step!=ssx3_native_original_mul_f32(8.0f,0x1.111112p-6f)){e=EIO;goto done;}
  ssx3_player_control_channel_29c(p,&t,NAN);
  if(!isnan(roll->target)||!isnan(roll->step)){e=EIO;goto done;}
  ssx3_player_special_event(&p->physics.effects.special,-1);
  ssx3_player_special_event(&p->physics.effects.special,3);
  if(p->physics.effects.special.flags){e=EIO;goto done;}
  for(int i=0;i<3;i++)ssx3_player_special_event(&p->physics.effects.special,i);
  if(p->physics.effects.special.flags!=0x70)e=EIO;
   done:free(p);if(!e)e=check_player_special_events();return e?e:check_player_speed_limit();
}
int ssx3_test_player_input_codec(void)
{
 /* Explicit numeric binding inputs, decoded/evaluated by the actual native
  * action service. These are codec tests, not authored gameplay input. */
 float values[SSX3_GAME_ACTION_COUNT]={0};
 values[0]=0.5f;values[1]=-0.5f;values[2]=1;values[3]=-1;values[4]=0.25f;values[5]=1;
 values[7]=-0.25f;values[8]=0.75f;values[9]=-0.75f;values[10]=4;values[11]=-4;
 values[12]=1;values[13]=0.125f;values[14]=-0.125f;values[15]=0.999f;values[16]=-1;
 values[18]=1;values[19]=-1;values[21]=1;values[22]=-1;values[23]=-0.999f;
 values[24]=0.2f;values[26]=-0.2f;values[29]=values[30]=values[33]=values[34]=values[46]=1;
 uint32_t words[3*SSX3_GAME_ACTION_COUNT],offsets[SSX3_GAME_ACTION_COUNT];
 for(unsigned i=0;i<SSX3_GAME_ACTION_COUNT;i++){
  offsets[i]=3*i;words[3*i]=0;memcpy(&words[3*i+1],&values[i],4);words[3*i+2]=32;
 }
 struct ssx3_native_action_map map={0};
 if(!ssx3_native_action_decode(&map,words,sizeof words/sizeof *words,offsets))return EIO;
 struct ssx3_native_game_controls controls={0};
 struct ssx3_native_ui_controller input={.actions=&map,.controls=&controls};
 static const struct ssx3_replay_input_record expected[13]={
  {0xc4f59000,0x85f},{0x223eb000,0x1e1},{0x052bb000,0x8b9},{0x0447b000,0},
  {0x0f025000,0x31},{0x3d02d000,0xc4f1e},{0x0003a000,0},{0x4404d000,0x843},
  {0x3000,0},{0,0},{0xf000,0},{0x19000,0},{0x11013000,0}};
 int e=0;struct ssx3_replay_input_record packet;
 const struct ssx3_action_instruction *last4=map.actions[0x1e],*last15=map.actions[0x22];
 /* These later actions must not be read after a genuine earlier match. */
 map.actions[0x1e]=map.actions[0x22]=NULL;
 for(unsigned mode=0;mode<13;mode++){
  e=ssx3_player_input_encode(&input,(int32_t)mode,&packet);
  if(e||memcmp(&packet,&expected[mode],sizeof packet)){fprintf(stderr,"Player input packet submode=%u error=%d got=%08x/%08x\n",mode,e,packet.first,packet.second);e=EIO;goto done;}
 }
 map.actions[0x1e]=last4;map.actions[0x22]=last15;
 map.instructions[2*0x1d].immediate=map.instructions[2*0x1e].immediate=0;
 map.instructions[2*0x21].immediate=map.instructions[2*0x22].immediate=0;
 e=ssx3_player_input_encode(&input,7,&packet);
 if(e||packet.first!=(expected[7].first^((0xffu^2u)<<17))){e=EIO;goto done;}
 e=ssx3_player_input_encode(&input,4,&packet);
 if(e||packet.first!=(expected[4].first^((0xffu^2u)<<16))){e=EIO;goto done;}
 static const float direction[]={-0.5001f,-0.5f,0.5f,0.5001f,NAN};
 static const unsigned codes[]={3,0,0,1,0};
 for(unsigned i=0;i<sizeof codes/sizeof *codes;i++){
  map.instructions[2*3].immediate=direction[i];e=ssx3_player_input_encode(&input,5,&packet);
  if(e||((packet.second>>18)&3u)!=codes[i]){e=EIO;goto done;}
 }
 static const float axis[]={-0.5f,-0.999f,-4,4,1,0};
 static const unsigned quantized[]={49,34,4,60,31,0};
 for(unsigned i=0;i<sizeof quantized/sizeof *quantized;i++){
  map.instructions[0].immediate=axis[i];e=ssx3_player_input_encode(&input,10,&packet);
  if(e||packet.first!=quantized[i]<<12||packet.second){e=EIO;goto done;}
 }
 map.actions[0x2e]=NULL;
 if(ssx3_player_input_encode(&input,0,&packet)!=EIO||packet.first||packet.second){e=EIO;goto done;}
 if(ssx3_player_input_encode(NULL,0,&packet)!=ENODATA||
    ssx3_player_input_encode(NULL,14,&packet)||packet.first||packet.second||
    ssx3_player_input_encode(NULL,-1,&packet)||packet.first||packet.second)e=EIO;
  done:ssx3_native_action_close(&map);return e;
}
static int check_player_input_packets(void)
{int e=ssx3_test_player_input_codec();return e?e:check_player_control_channels();}
static int check_input_runs(struct ssx3_native_replay *replay,struct ssx3_replay_input_channel *a,
 struct ssx3_replay_input_channel *b)
{
 struct ssx3_replay_input_record first={0x12345000,0xabcdef01},second={0x6789a000,0x11223344},out;
 int e=0,found=0;
 for(unsigned i=0;i<5;i++){e=ssx3_replay_input_record(a,replay,i<2?&first:&second);if(e)return e;}
 e=ssx3_replay_input_record(b,replay,&second);if(e)return e;
 if(a->count!=2||a->records[0].first!=(first.first|2)||a->records[1].first!=(second.first|3)||b->count!=1)return EIO;
 e=ssx3_replay_input_seek(a,1,&found);if(e||!found||a->cursor||a->remaining!=1)return EIO;
 e=ssx3_replay_input_read(a,&out,&found);if(e||!found||out.first!=(first.first|2)||out.second!=first.second||a->cursor!=1||a->remaining)return EIO;
 e=ssx3_replay_input_seek(a,2,&found);if(e||!found||a->cursor!=1||a->remaining!=3)return EIO;
 e=ssx3_replay_input_seek(a,5,&found);if(e||found||a->cursor!=1||a->remaining!=3)return EIO;
 for(unsigned i=0;i<3;i++){
  e=ssx3_replay_input_read(a,&out,&found);if(e||!found||out.first!=(second.first|3)||out.second!=second.second)return EIO;
 }
 e=ssx3_replay_input_read(a,&out,&found);if(e||found||out.first||out.second||a->cursor!=2||a->remaining)return EIO;
 e=ssx3_replay_input_truncate(a,2);if(e||a->count!=2||a->records[1].first!=(second.first|4)||a->cursor!=2)return EIO;
 if(ssx3_replay_input_truncate(a,6)!=ERANGE||a->count!=2)return EIO;
 e=ssx3_replay_input_truncate(a,1);if(e||a->count!=1||a->records[0].first!=(first.first|2))return EIO;
 ssx3_replay_input_channel_reset(a);
 if(a->count||a->cursor||a->remaining||a->records[0].first!=(first.first|2))return EIO;
 for(unsigned i=0;i<4096;i++){e=ssx3_replay_input_record(a,replay,&first);if(e)return e;}
 if(a->count!=2||a->records[0].first!=(first.first|4095)||a->records[1].first!=(first.first|1))return EIO;
 /* EFD40 really wraps4096 to a zero run here; EFDA0 still returns that
  * zero-count packet once. Do not repair this original arithmetic/behavior. */
 e=ssx3_replay_input_truncate(a,0);if(e||a->count!=1||a->records[0].first!=first.first)return EIO;
 e=ssx3_replay_input_read(a,&out,&found);if(e||!found||memcmp(&out,&first,sizeof out)||a->cursor!=1||a->remaining!=-1)return EIO;
 ssx3_replay_input_channel_reset(a);
 for(unsigned i=0;i<4096;i++){
  struct ssx3_replay_input_record p={(i+1)<<12,i};e=ssx3_replay_input_record(a,replay,&p);if(e)return e;
 }
 struct ssx3_replay_input_record last=a->records[4095],same={last.first&0xfffff000u,last.second};
 e=ssx3_replay_input_record(a,replay,&same);
 if(e||replay->input_capacity_stop||a->count!=4096||a->records[4095].first!=(same.first|2))return EIO;
 last=a->records[4095];e=ssx3_replay_input_record(a,replay,&first);
 if(e||!replay->input_capacity_stop||replay->input_stop_delay!=180||a->count!=4096||
    memcmp(&last,&a->records[4095],sizeof last)||b->count!=1||b->records[0].first!=(second.first|1))return EIO;
 return 0;
}
/* Real EE390/EFF20/EEBF0 ownership, without publishing a PlayerManager. */
static int check_human_input_history(void)
{
 int packet_error=check_player_input_packets();if(packet_error)return packet_error;
 struct ssx3_native_replay replay={0};
 int error=ssx3_native_replay_construct(&replay);if(error)return error;
 struct ssx3_replay_input_history *history=&replay.input;
 struct ssx3_player_human *humans=calloc(2,sizeof *humans);
 if(!humans)return ENOMEM;
 error=ssx3_player_human_acquire_replay_input(&humans[0],history);
 if(!error)error=ssx3_player_human_acquire_replay_input(&humans[1],history);
 if(!error&&(!humans[0].replay_input||!humans[1].replay_input||
    humans[0].replay_input==humans[1].replay_input||
     ssx3_native_replay_close(&replay)!=EBUSY))error=EIO;
 struct ssx3_replay_input_channel *declined=NULL;
 if(!error&&(ssx3_replay_input_history_acquire(history,&declined)||declined))error=EIO;
 if(!error){
  error=check_input_runs(&replay,humans[0].replay_input,humans[1].replay_input);
 }
 if(!error)error=ssx3_player_human_release_replay_input(&humans[0]);
 if(!error)error=ssx3_player_human_acquire_replay_input(&humans[0],history);
 struct ssx3_replay_input_channel foreign={0},*foreign_pointer=&foreign;
 ssx3_replay_input_history_release(history,&foreign_pointer);
 if(!error&&foreign_pointer!=&foreign)error=EIO;
 int closed=ssx3_player_human_release_replay_input(&humans[0]);
 if(!closed)closed=ssx3_player_human_release_replay_input(&humans[1]);
 if(closed){fprintf(stderr,"grid fixture retained Human input history: %d\n",closed);abort();}
 if(!error&&ssx3_native_replay_close(&replay))error=EIO;
 if(!error)puts("PLAYER_INPUT_CODEC_PASS thirteen_submode_encodings actual_action_evaluator signed_six_bit_wrap first_match_priority strict_half_thresholds two_channels run4095_split seek_exhaustion original_truncate_zero_run capacity_stop180 reset_retirement_reuse no_Replay_timeline_acceptance");
 free(humans);return error;
}

/* Actual resource phases over the already-loaded World and shared renderer.
 * This does not substitute for the still-unadmitted Player class constructor,
 * script callbacks, input or ready publication. Embedded effect lifecycle
 * phases run below against the same actual render/setting owners. */
int ssx3_test_player_scene_owner(struct ssx3_player *,struct ssx3_game_services_owner *,
 struct ssx3_native_file_channel *,struct ssx3_command_banks *,const struct ssx3_game_mode_selection *,const int *);
static int check_player_resources(struct ssx3_gameplay_world *gameplay,
 struct ssx3_scene_setting_world *settings,struct ssx3_game_services_owner *services,
 struct ssx3_native_file_channel *files,struct ssx3_command_banks *banks,
 const struct ssx3_game_mode_selection *mode,const int *priority)
{
 int script_error=ssx3_test_script_scope();if(script_error)return script_error;
 int input_error=check_human_input_history();if(input_error)return input_error;
 struct ssx3_render_world *render=gameplay->render;
 struct ssx3_player_effect_process *effects=&render->player_effects;
 struct ssx3_scene_setting_link *old_queries=settings->queries;
 size_t old_owners=gameplay->spatial.query_owners;
 unsigned old_collections=render->menu_particles.collection_count;
 int error=ssx3_player_effect_process_construct(effects,settings);
 if(error)return error;
 struct ssx3_game_effect_buckets buckets={0};
 struct ssx3_game_splash_views splash={0};
 error=ssx3_game_effect_buckets_open(&buckets,5);
 if(error){ssx3_player_effect_process_close(effects);return error;}
 for(unsigned cycle=0;cycle<2&&!error;cycle++){
  struct ssx3_player *player=calloc(1,sizeof *player);
  struct ssx3_player_focus_list focus={0};
  ssx3_player_focus_list_construct(&focus);
  if(!player){error=ENOMEM;break;}
  error=ssx3_player_resources_construct(player,render,&gameplay->spatial);
  if(!error)error=ssx3_player_effects_construct(player,render->renderer,&render->player_effects_tuning);
  if(!error&&(player->physics.effects.construction_stage!=11||
     player->physics.effects.board_wake.tracks!=4||
     player->physics.effects.air.limit!=18||player->physics.effects.boost.ribbon_limit!=18))error=EIO;
  if(!error&&(gameplay->spatial.query_owners!=old_owners+1||
     render->menu_particles.collection_count!=old_collections+1))error=EIO;
  /* These are genuine construction arguments for the bound metrics/focus
   * phase, not a fabricated PlayerManager readiness result. */
  player->selection_index=0;player->local_human_index=0;
  if(!error)error=ssx3_player_effects_reset(player,render->renderer,
    &render->player_effects_tuning,settings,&splash);
  if(!error&&(player->physics.effects.board_wake.tracks!=5||
     player->physics.effects.air.limit!=25||player->physics.effects.boost.ribbon_limit!=20))error=EIO;
  /* Actual Splash construction/register/reset/remove, after the first
   * reset's genuinely empty owner slots. This is not GameModule readiness. */
  if(!error)error=ssx3_game_splash_create(&splash.splash[0],&buckets,0);
  if(!error){
   splash.splash[0]->active=1;splash.splash[0]->emission_accumulator=3.0f;
   splash.splash[0]->first_count=2;splash.splash[0]->second_count=1;
   error=ssx3_player_effects_reset(player,render->renderer,
    &render->player_effects_tuning,settings,&splash);
   if(!error&&(splash.splash[0]->active||splash.splash[0]->first_count||
      splash.splash[0]->second_count||splash.splash[0]->emission_accumulator!=0.0f))error=EIO;
  }
  if(!error){
   ssx3_player_channels_reset(player->channels);
   player->channels[0]=(struct ssx3_player_channel){0.0f,0.25f,1.0f};
   player->channels[1]=(struct ssx3_player_channel){INFINITY,FLT_MAX,FLT_MAX};
   player->channels[2]=(struct ssx3_player_channel){0.0f,-0.5f,1.0f};
   ssx3_player_channels_update(player->channels);
   if(player->channels[0].current!=0.25f||!isinf(player->channels[1].current)||
      player->channels[2].current!=-0.5f||player->channels[9].current!=1.0f)error=EIO;
  }
  if(!error)error=ssx3_player_prepare_metrics(player);
  if(!error&&(!player->metrics->hud||player->metrics->player!=player))error=EIO;
  if(!error){
   struct ssx3_rider_metrics *m=player->metrics;
   m->trick.score=1.0f;m->chain_bonus=13;m->trick.chain_score=0.5f;
   m->trick.bonus_score=7;player->effect_scalar_364=0.5f;
   float penalty;error=ssx3_rider_metrics_course_reset(m,1,&penalty);
   if(!error&&(penalty!=-0.35f||m->statistics.wipeout_cost!=10000||
      m->statistics.statistic_24!=1||m->statistics.wipeouts!=0||m->hud[35].kind!=37||m->hud[35].value!=10000||
      m->hud[36].kind!=39||m->hud[36].value!=13||
      m->hud[37].kind!=40||m->hud[37].value!=5007||
      m->trick.score!=0.0f||m->chain_bonus||m->chain_deadline!=-1.0f))error=EIO;
  }
  if(!error)error=ssx3_player_prepare_focus(player,&focus);
  if(!error){
   ssx3_player_publish_focus(player);
   struct ssx3_scene_spatial_box box={0};
   error=ssx3_player_nearby_refresh(&player->nearby,&box);
  }
  if(!error)for(unsigned j=0;j<9;j++){
   uint32_t bits=UINT32_C(0xc7c34f80);float automatic;memcpy(&automatic,&bits,4);
   error=ssx3_player_effect_setting_update(effects->records[0].settings[j],
    player->motion.position[0],player->motion.position[1],automatic);
   if(error)break;
  }
  if(!error){
   ssx3_scene_setting_world_invalidate_queries(settings);
   for(struct ssx3_scene_setting_link *link=settings->queries;link;link=link->next){
    uint32_t bits;memcpy(&bits,link->elapsed,sizeof bits);
    if(bits!=UINT32_C(0xc7c34f80)){error=EIO;break;}
   }
  }
   if(!error)error=ssx3_test_player_scene_owner(player,services,files,banks,mode,priority);
  ssx3_game_splash_close(&splash.splash[0]);
  int closed=ssx3_player_effects_close(player);
  if(closed||player->physics.effects.construction_stage){
   fprintf(stderr,"grid fixture retained Player effects: %d\n",closed);abort();
  }
  for(unsigned attempt=0;attempt<5000;attempt++){
   closed=ssx3_player_resources_close(player,&focus);
   if(closed!=EBUSY)break;
   int pump=0;if(!ssx3_native_file_pump_actor(files,&pump)){closed=pump?pump:EIO;break;}
   struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){closed=errno;break;}
  }
  if(player->resources_started){
   fprintf(stderr,"grid fixture retained Player resources: %d scene=%p shadow=%p attached=%p\n",closed,
    (void *)player->scene_load.scene,(void *)player->shadow.renderer,(void *)player->attached_effects.collection);abort();
  }
  if(!error&&closed)error=closed;
  if(!error&&(focus.count||player->metrics||player->focus_box||
     gameplay->spatial.query_owners!=old_owners||
     render->menu_particles.collection_count!=old_collections))error=EIO;
  free(player);
 }
 int buckets_closed=ssx3_game_effect_buckets_close(&buckets);
 if(!error&&buckets_closed)error=buckets_closed;
 ssx3_player_effect_process_close(effects);
 if(!error&&(settings->queries!=old_queries||effects->world||effects->constructed))error=EIO;
 return error;
}
static int unload(struct ssx3_game_world_parent *parent,struct ssx3_native_file_channel *files,double deadline)
{
 struct ssx3_native_grid_actor *actor=&parent->grid;
 for(;;){int e=ssx3_game_world_parent_unload(parent);if(e!=EAGAIN&&e!=EBUSY)return e;
  if(actor->world.close_error)return actor->world.close_error;
  e=pump_files(files,deadline);if(e)return e;}
}

/* Use the actual category6/group22 record under the same world and resource
 * collection used by STRM. Reuse retains the native geometry without resetting
 * progress; final-use retirement clears the real process publication. */
static int course_record(struct ssx3_native_grid_actor *actor,struct ssx3_course_progress *owner,
 const void *bytes,size_t size)
{
 struct ssx3_grid_world *world=&actor->world;
 struct ssx3_grid_world_load load={0};
 int category=0,group=0,error=0;
 if(owner->geometry||world->categories[6]||world->groups[22].entries)return EBUSY;
 if(actor->descriptor.sections[6].group_index!=22||
    actor->descriptor.sections[6].resource_counts[21]!=1)return EINVAL;
 if(!ssx3_grid_world_bind_course_progress(world,owner))return EINVAL;
 if(!ssx3_grid_world_open_category(world,6,actor->descriptor.sections[6].resource_counts))return ENOMEM;
 category=1;
 if(!ssx3_grid_world_open_group(world,22,actor->descriptor.groups[22].records)){error=ENOMEM;goto done;}
 group=1;
 for(unsigned cycle=0;cycle<2;cycle++){
  if(!ssx3_grid_world_load(world,&load,22,21,6,bytes,size,0)){error=EIO;goto done;}
  const struct ssx3_course_geometry *g=owner->geometry;
  if(!g||g!=world->categories[6]->slots[21][0].object||g->segment_count!=306||
     g->marker_count!=2||g->total_distance!=314023.75f||!owner->reset_pending){error=EIO;goto done;}
  for(unsigned i=0;i<6;i++)if(owner->rows[i].dirty!=1||owner->rows[i].distance!=0.0f||
      owner->rows[i].segment||owner->rows[i].display_active){error=EIO;goto done;}
  /* Explicit row input for the component reuse question, not a Player update. */
  owner->rows[0].dirty=0;owner->rows[0].distance=123.25f;
  if(!ssx3_grid_world_load(world,&load,22,21,6,bytes,size,0)||owner->geometry!=g||
     owner->rows[0].dirty||owner->rows[0].distance!=123.25f||
     world->categories[6]->slots[21][0].references!=2){error=EIO;goto done;}
  if(!ssx3_grid_world_retire_group(world,22)){error=EIO;goto done;}group=0;
  if(owner->geometry||world->categories[6]->slots[21][0].object){error=EIO;goto done;}
  if(!cycle){
   if(!ssx3_grid_world_open_group(world,22,actor->descriptor.groups[22].records)){error=ENOMEM;goto done;}group=1;
   if(ssx3_grid_world_load(world,&load,22,21,6,bytes,16,0)||load.course.native_error!=EINVAL){error=EIO;goto done;}
   if(!ssx3_grid_world_load_close(world,&load)||world->groups[22].pending||world->groups[22].count){error=EIO;goto done;}
  }
 }
done:
 if(!ssx3_grid_world_load_close(world,&load)||
    (group&&!ssx3_grid_world_retire_group(world,22))||
    (category&&!ssx3_grid_world_close_category(world,6))){fputs("course fixture retained real owner\n",stderr);abort();}
 if(!error)puts("COURSE_RECORD_PASS actual_BAM_group22_record6017_native_geometry slot_publication reuse dirty_rows truncated_admission_unwind last_use_retirement reopen");
 return error;
}

/* A real BIGF mount, descriptor read and original CBXS/CEND stream. The
 * partial category request is canceled before its first large record has
 * completed, never accepted as a loaded group. Shared group3 then executes
 * all 34 actual texture records through the reused stream and native Vulkan. */
int ssx3_test_grid_stream(struct ssx3_renderer_process *process,
 struct ssx3_native_file_channel *files,struct ssx3_native_game_scheduler *scheduler,
 const void *patch,size_t patch_size,const void *mesh,size_t mesh_size,
 struct ssx3_course_progress *progress,const void *course,size_t course_size,
 struct ssx3_game_services_owner *services,struct ssx3_command_banks *banks,
 const struct ssx3_game_mode_selection *mode)
{
 if(!process||!process->world||!files||!scheduler)return EINVAL;
 struct ssx3_native_file_provider *provider=NULL;
 struct ssx3_gameplay_world gameplay={0};
 struct ssx3_game_world_parent *parent=&gameplay.parent;
 struct ssx3_scene_spatial_owner *spatial=&gameplay.spatial;
 struct ssx3_native_grid_actor *actor=&parent->grid;
 struct ssx3_scene_setting_world setting_world={0};
 struct ssx3_native_startup_archives player_archives={0};
 int error=0;const char *stage="BIGF mount";
 double deadline=monotonic_seconds()+20.0;
  const int priority=100;
  struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=priority,
  .input.mount={"data\\worlds\\bam.big",""}};
 error=file_job(files,&q);if(error)return error;provider=q.result.provider;
 if(!provider)return EIO;
 const uint32_t counts[3]={0,2,53},sizes[3]={0x4000,0x8000,0x20000};
 uint32_t frequency=ssx3_native_game_scheduler_frequency(scheduler);
 if(!frequency||frequency>INT32_MAX){error=EINVAL;goto done;}
 stage="real actor construction";
  error=ssx3_gameplay_world_construct(&gameplay,process->world,files,priority,counts,sizes,&setting_world);
 if(error)goto done;
 error=ssx3_native_grid_actor_bind_stream_clock(actor,ssx3_native_game_process_current());if(error)goto done;
 struct ssx3_native_strm *stream=actor->construction_stream;
 unsigned char *scratch=actor->construction_scratch;
 stage="real descriptor load";
 error=ssx3_gameplay_world_load(&gameplay,NULL,0,"data/worlds/bam",(int32_t)frequency);
 if(error)goto done;
 if(actor->descriptor.section_count!=49||actor->descriptor.sections[1].group_index!=2||
    actor->descriptor.groups[3].records!=34||actor->descriptor.shared_counts[9]!=788||
    actor->sections.views[0].position[3]!=1.0f||!actor->sections.views[0].dirty){error=EIO;goto done;}
 if(parent->metadata.count!=49||parent->settings.count!=49||actor->world.spatial_owner!=spatial){error=EIO;goto done;}
 stage="native world collision ownership";
 error=ssx3_test_player_world(&gameplay,patch,patch_size,mesh,mesh_size);if(error)goto done;
 stage="actual course record ownership";
 error=course_record(actor,progress,course,course_size);if(error)goto done;
 stage="Player resource and live setting-query lifecycle";
 /* The prior FE component's scoped archives have retired. Production
  * startup retains these real process owners across Player loading. */
 if(!ssx3_native_startup_archives_open(&player_archives,files)){
  error=player_archives.native_error?player_archives.native_error:EIO;goto done;
 }
  error=check_player_resources(&gameplay,&setting_world,services,files,banks,mode,&priority);if(error)goto done;
 stage="partial category stream";
 error=ssx3_grid_sections_request(&actor->sections,1,1.0f);if(error)goto done;
 while(!actor->world.record_read){
  error=ssx3_gameplay_world_tick(&gameplay,game_tick(scheduler),0);if(error)goto done;
  if(actor->world.record_read)break;
  error=pump_files(files,deadline);if(error)goto done;
 }
 if(actor->world.record_kind!=24||!actor->world.record_admitted||
    actor->world.record_read>=actor->world.record_size||actor->world.groups[2].count||
    !actor->world.groups[2].pending||actor->sections.sections[1].state!=2||
    actor->capacity.pools[2].available!=counts[2]-1){error=EIO;goto done;}
 stage="actual unload and stream retention";
 error=unload(parent,files,deadline);if(error)goto done;
 if(actor->world.world||actor->capacity.opened||actor->construction_stream!=stream||
    actor->construction_scratch!=scratch||process->world->grid_scene||process->world->scene_spatial!=spatial||spatial->query_owners!=8){error=EIO;goto done;}
 stage="real actor reload";
 error=ssx3_gameplay_world_load(&gameplay,NULL,0,"data/worlds/bam",(int32_t)frequency);
 if(error)goto done;
 if(parent->metadata.count!=49||parent->settings.count!=49||actor->world.spatial_owner!=spatial){error=EIO;goto done;}
 if(actor->world.stream!=stream||actor->world.stream_scratch!=scratch){error=EIO;goto done;}
 struct ssx3_renderer *r=&process->renderer->renderer;
 uint32_t static_before=r->textures.static_count;
 stage="real shared group request";
 error=ssx3_grid_scheduler_request(&actor->scheduler,3,1.0f,game_tick(scheduler));if(error)goto done;
 error=ssx3_grid_scheduler_pin(&actor->scheduler,3,1);if(error)goto done;
 while(actor->scheduler.groups[3].state!=3){
  error=ssx3_gameplay_world_tick(&gameplay,game_tick(scheduler),0);if(error)goto done;
  if(actor->scheduler.groups[3].state==3)break;
  error=pump_files(files,deadline);if(error)goto done;
 }
 if(actor->world.stream_request||actor->world.records_remaining||actor->world.groups[3].count!=34||
    actor->world.groups[3].pending||r->textures.static_count!=static_before+34){error=EIO;goto done;}
 stage="implicit source reload and retirement";
 for(;;){error=ssx3_gameplay_world_load(&gameplay,NULL,0,"data/worlds/bam",(int32_t)frequency);
  if(error!=EAGAIN&&error!=EBUSY)break;error=pump_files(files,deadline);if(error)break;}
 if(error)goto done;
 if(r->textures.static_count!=static_before||actor->world.stream!=stream||
    actor->world.spatial_owner!=spatial||parent->metadata.count!=49||parent->settings.count!=49){error=EIO;goto done;}
 stage="shared texture retirement and close";
 error=unload(parent,files,deadline);if(error)goto done;
 if(r->textures.static_count!=static_before||actor->construction_stream!=stream||
    actor->construction_scratch!=scratch||spatial->query_owners!=8||
    ssx3_grid_spatial_owner_close(spatial)||!actor->process){error=EIO;goto done;}
done:
 if(error)fprintf(stderr,"grid stream fixture: stage=%s error=%d native=%d records=%u read=%zu/%zu\n",
  stage,error,actor->world.stream_error,actor->world.records_remaining,actor->world.record_read,actor->world.record_size);
 if(gameplay.constructing){
  for(;;){int e=ssx3_gameplay_world_close(&gameplay);
   if(!e)break;
   if(e!=EAGAIN&&e!=EBUSY){if(!error)error=e;}
   if(!gameplay.constructing)break;
   if(pump_files(files,deadline)){fprintf(stderr,"grid stream fixture retained actor\n");abort();}
  }
 }
 if(process->world->scene_spatial){fprintf(stderr,"grid stream fixture retained spatial publication\n");abort();}
 if(player_archives.channel){
  int data=ssx3_native_startup_archives_close_data(&player_archives);
  int audio=ssx3_native_startup_archives_close_audio(&player_archives);
  if(!data||!audio){fprintf(stderr,"grid fixture retained Player archive provider\n");abort();}
 }
 if(provider){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={provider}};
  int e=file_job(files,&q);if(e){fprintf(stderr,"grid stream fixture retained BIGF provider: %d\n",e);abort();}}
 return error;
}
