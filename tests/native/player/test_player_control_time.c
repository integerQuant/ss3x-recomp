#include "physics/contacts/wall_submode.h"
#include "physics/contacts/mode4_contact.h"
#include "player/physics/step_time.h"
#include "physics/ground/ground_physics_frame.h"
#include "player/state/process.h"
#include "player/state/owner.h"
#include "replay/replay_input_history.h"
#include "services/numeric/renderer_numeric.h"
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
static int ground_filter_time(const struct ssx3_player_step_time *sixty,const struct ssx3_player_step_time *ninety)
{
 int due=0;unsigned n=0;
 if(ssx3_player_ground_filter_due(sixty,1,&due)!=EINVAL||ssx3_player_ground_filter_due(ninety,0,&due)!=EINVAL||
    ssx3_player_ground_filter_due(sixty,0,&due)||!due)return 0;
 const float normal[4]={0,0,1,0},refine[4]={3,3,3,3},half[4]={0.5f,0.5f,0.5f,0.5f};
 float axis[4]={1,0,0,0},relative[4]={120,0,200,0},zero[4]={0};
 ssx3_player_ground_filter_velocity(zero,normal);
 if(zero[0]!=0.0f||zero[1]!=0.0f||zero[2]!=0.0f||zero[3]!=0.0f)return 0;
 for(uint64_t step=1;step<=90;step++){
  if(ssx3_player_ground_filter_due(ninety,step,&due))return 0;
  if(due){
   ++n;ssx3_player_ground_filter_axis(axis,normal,refine,half);
   ssx3_player_ground_filter_velocity(relative,normal);
   if(n==1&&(fabsf(axis[0]-0.89442719f)>1e-6f||fabsf(axis[2]-0.44721359f)>1e-6f||
      fabsf(relative[2]/relative[0]-4.0f/3.0f)>1e-6f))return 0;
  }
  if(n!=step*60/90)return 0;
 }
 if(fabsf(axis[2]-1.0f)>1e-6f||fabsf(relative[2])>1e-4f||fabsf(relative[0]-sqrtf(54400.0f))>0.001f)return 0;
 return !ssx3_player_ground_filter_due(ninety,UINT64_MAX,&due)&&due;
}
static int mode4_time(const struct ssx3_player_step_time *sixty,const struct ssx3_player_step_time *ninety)
{
 const float surface[4]={5,-2,7,0},normal[4]={0,0,1,0};
 const float scales[]={0,0.5f,1,2,3};
 for(unsigned k=0;k<sizeof scales/sizeof *scales;k++){
  float a[4]={8,-2,11,0},b[4];memcpy(b,a,sizeof a);
  for(unsigned i=0;i<2;i++)
   if(ssx3_player_mode4_relax_velocity(a,surface,normal,a[2]-surface[2],scales[k],sixty,0))return 0;
  for(unsigned i=1;i<=3;i++)
   if(ssx3_player_mode4_relax_velocity(b,surface,normal,b[2]-surface[2],scales[k],ninety,i))return 0;
  for(unsigned i=0;i<4;i++)if(!isfinite(a[i])||!isfinite(b[i])||fabsf(a[i]-b[i])>0.00001f)return 0;
  if(fabsf(hypotf(a[0]-5,a[2]-7)-5)>0.00001f)return 0;
  if(scales[k]==1&&fabsf((a[0]-5)/(a[2]-7)-0.1875f)>0.00001f)return 0;
 }
 for(unsigned k=0;k<2;k++){
  const struct ssx3_player_step_time *t=k?ninety:sixty;
  struct ssx3_player_mode4_contact state={0};float position[4]={2*t->legacy_frames,0,0,0};int escape;
  if(ssx3_player_mode4_progress(&state,position,t,&escape)||escape||state.value_40!=t->seconds)return 0;
  for(unsigned i=1;i<t->rate/2-1;i++)
   if(ssx3_player_mode4_progress(&state,position,t,&escape)||escape)return 0;
  for(unsigned i=0;i<2;i++)if(ssx3_player_mode4_progress(&state,position,t,&escape))return 0;
  if(!escape)return 0;
  position[0]+=k?1.5f:2.25f;
  if(ssx3_player_mode4_progress(&state,position,t,&escape)||escape||state.value_40||memcmp(position,state.position_30,sizeof position))return 0;
 }
 return 1;
}
int ssx3_test_player_decay_time(void)
{
 struct ssx3_player_step_time t60,t90;float result,other;
 if(ssx3_player_step_time_init(&t60,60)||ssx3_player_step_time_init(&t90,90))return 0;
 if(!ground_filter_time(&t60,&t90)||!mode4_time(&t60,&t90))return 0;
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
