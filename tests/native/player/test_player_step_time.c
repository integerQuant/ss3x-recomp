#include "physics/board/board_frame.h"
#include "player/state/owner.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "player/physics/step_time.h"
#include <math.h>
#include <string.h>
#include <xmmintrin.h>

static void board_numeric_init(struct ssx3_player *p,struct ssx3_render_world *world)
{
 memset(p,0,sizeof *p);memset(world,0,sizeof *world);p->pose_override=1;
 p->pose_override_transform[7]=1.0f;p->physics.board.impulse[0]=100.0f;
 p->physics.board.angular_impulse[2]=0.2f;
 for(unsigned i=0;i<4;i++){world->normalization_refinement[i]=3.0f;world->normalization_half[i]=0.5f;}
}
static int board_numeric_run(unsigned rate,struct ssx3_player *p,struct ssx3_render_world *world)
{
 struct ssx3_player_step_time time;if(ssx3_player_step_time_init(&time,rate))return 0;
 board_numeric_init(p,world);
 for(unsigned i=0;i<rate;i++)if(ssx3_player_board_override_advance(p,world,1000.0f,time.seconds))return 0;
 return 1;
}
int ssx3_test_player_board_time(void)
{
 struct ssx3_player one,sixty,ninety,limited;struct ssx3_render_world world;
 if(!ssx3_native_numeric_thread_init())return 0;
 board_numeric_init(&one,&world);
 if(ssx3_player_board_override_advance(&one,&world,1000.0f,0x1.111112p-6f))return 0;
 float expected_position=ssx3_native_original_mul_f32(100.0f,0x1.111112p-6f);
 float expected_horizontal=ssx3_native_original_add_f32(100.0f,ssx3_native_original_mul_f32(-20.0f,0x1.111112p-6f));
 float expected_vertical=ssx3_native_original_mul_f32(-1800.0f,0x1.111112p-6f);
 if(memcmp(&one.pose_override_transform[0],&expected_position,sizeof(float))||
    memcmp(&one.physics.board.impulse[0],&expected_horizontal,sizeof(float))||
    memcmp(&one.physics.board.impulse[2],&expected_vertical,sizeof(float)))return 0;
 if(!board_numeric_run(60,&sixty,&world)||!board_numeric_run(90,&ninety,&world))return 0;
 const double analytic_position=500.0*(1.0-exp(-0.2));
 const double analytic_velocity=100.0*exp(-0.2);
 if(fabs(sixty.pose_override_transform[0]-analytic_position)>0.3||
    fabs(ninety.pose_override_transform[0]-analytic_position)>0.3||
    fabs(sixty.physics.board.impulse[0]-analytic_velocity)>0.1||
    fabs(ninety.physics.board.impulse[0]-analytic_velocity)>0.1)return 0;
 if(fabs(sixty.pose_override_transform[2]+885.0)>0.1||
    fabs(ninety.pose_override_transform[2]+890.0)>0.1||
    fabs(sixty.physics.board.impulse[2]+1800.0)>0.1||
    fabs(ninety.physics.board.impulse[2]+1800.0)>0.1)return 0;
 double expected_angular=0.2*exp(-0.5);
 if(fabs(sixty.physics.board.angular_impulse[2]-expected_angular)>0.001||
    fabs(ninety.physics.board.angular_impulse[2]-expected_angular)>0.001)return 0;
 for(unsigned k=0;k<2;k++){
  const struct ssx3_player *p=k?&ninety:&sixty;double length=0;
  for(unsigned i=4;i<8;i++)length+=(double)p->pose_override_transform[i]*p->pose_override_transform[i];
  if(fabs(length-1.0)>0.0001||p->pose_override_transform[6]<=0.0f)return 0;
 }
 board_numeric_init(&limited,&world);limited.physics.board.impulse[0]=200.0f;
 if(ssx3_player_board_override_advance(&limited,&world,1.0f,0x1.111112p-6f))return 0;
 double speed=hypot(limited.physics.board.impulse[0],limited.physics.board.impulse[2]);
 if(fabs(speed-(double)0x1.bc71c8p+4f)>0.001)return 0;
 return 1;
}
