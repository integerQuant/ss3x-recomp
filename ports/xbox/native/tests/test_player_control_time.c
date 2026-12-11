#include "native_player_wall_submode.h"
#include "native_player_step_time.h"
#include "native_player_process.h"
#include "native_player_owner.h"
#include "native_replay_input_history.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <string.h>
static void wall_case(struct ssx3_player *p)
{memset(p,0,sizeof *p);p->reset.value_36c=1.0f;}
int ssx3_test_player_wall_time(void)
{
 struct ssx3_player p60,p90,legacy;
 struct ssx3_player_process process={0};struct ssx3_player_step_time t60,t90;
 struct ssx3_replay_input_record packet={0x2000u|(31u<<14),0};int departed;
 if(ssx3_player_step_time_init(&t60,60)||ssx3_player_step_time_init(&t90,90))return 0;
 process.wall_balance[0]=5.0f;process.wall_balance[1]=5.0f;
 for(unsigned i=2;i<=5;i++)process.wall_balance[i]=0.3f;
 process.wall_balance[6]=0.125f;
 wall_case(&p60);legacy=p60;wall_case(&p90);
 if(ssx3_player_wall_balance(&legacy,&process,&packet,&departed)||departed)return 0;
 if(ssx3_player_wall_balance_timed(&p60,&process,&packet,&departed,&t60)||departed||memcmp(&legacy,&p60,sizeof p60))return 0;
 if(ssx3_player_wall_balance_timed(&p90,&process,&packet,&departed,&t90)||departed)return 0;
 if(p90.physics.wall_submode.duration!=t90.seconds||p60.physics.wall_submode.duration!=t60.seconds||
    p60.channels[SSX3_PLAYER_CHANNEL_7].step!=p90.channels[SSX3_PLAYER_CHANNEL_7].step||
    p60.channels[SSX3_PLAYER_ROLL_2C0].step!=p90.channels[SSX3_PLAYER_ROLL_2C0].step)return 0;
 for(unsigned i=1;i<60;i++)if(ssx3_player_wall_balance_timed(&p60,&process,&packet,&departed,&t60)||departed)return 0;
 for(unsigned i=1;i<90;i++)if(ssx3_player_wall_balance_timed(&p90,&process,&packet,&departed,&t90)||departed)return 0;
 if(fabsf(p60.physics.wall_submode.duration-1.0f)>0.00001f||fabsf(p90.physics.wall_submode.duration-1.0f)>0.00001f||
    fabsf(p60.physics.wall_submode.elapsed-0.125f)>0.00001f||fabsf(p90.physics.wall_submode.elapsed-0.125f)>0.00001f)return 0;
 legacy=p90;t90.legacy_frames=1.0f;
 if(ssx3_player_wall_balance_timed(&p90,&process,&packet,&departed,&t90)!=EINVAL||memcmp(&legacy,&p90,sizeof p90))return 0;
 return 1;
}
int ssx3_test_player_decay_time(void)
{
 struct ssx3_player_step_time t60,t90;float result,other;
 if(ssx3_player_step_time_init(&t60,60)||ssx3_player_step_time_init(&t90,90))return 0;
 const float factors[]={0x1.f5c29p-1f,0x1.f4e81cp-1f,0x1.e978d4p-1f};
 for(unsigned i=0;i<sizeof factors/sizeof factors[0];i++){
  if(ssx3_player_step_time_decay(&t60,factors[i],&result)||memcmp(&result,&factors[i],sizeof result)||
     ssx3_player_step_time_decay(&t90,factors[i],&other))return 0;
  float a=1.0f,b=1.0f;
  for(unsigned j=0;j<60;j++)a=ssx3_native_original_mul_f32(a,result);
  for(unsigned j=0;j<90;j++)b=ssx3_native_original_mul_f32(b,other);
  if(fabsf(a-b)>0.000002f)return 0;
 }
 if(ssx3_player_step_time_decay(&t90,0.0f,&result)||result!=0.0f||
    ssx3_player_step_time_decay(&t90,1.0f,&result)||result!=1.0f)return 0;
 result=42.0f;
 if(ssx3_player_step_time_decay(&t90,-1.0f,&result)!=EINVAL||result!=42.0f||
    ssx3_player_step_time_decay(&t90,NAN,&result)!=EINVAL||result!=42.0f)return 0;
 t90.seconds=t60.seconds;
 if(ssx3_player_step_time_decay(&t90,0.5f,&result)!=EINVAL||result!=42.0f)return 0;
 return 1;
}
