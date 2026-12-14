#include "physics/control/control.h"
#include "player/state/owner.h"
#include "player/state/process.h"
#include "player/physics/step_time.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <string.h>
static void boost_case(struct ssx3_player *p)
{
 memset(p,0,sizeof *p);p->physics.constructed=1;p->camera_scalar_368=1.0f;
 p->effect_scalar_364=0.8f;p->effect_value_370=1;
}
int ssx3_test_player_boost_time(void)
{
 if(!ssx3_native_numeric_thread_init())return 0;
 struct ssx3_player p60,p90,one,legacy,bad;struct ssx3_player_process process={0};
 struct ssx3_player_step_time t60,t90;
 if(ssx3_player_step_time_init(&t60,60)||ssx3_player_step_time_init(&t90,90))return 0;
 process.control_boost_drain=0.3f;
 boost_case(&one);legacy=one;
 if(ssx3_player_control_boost_timed(&one,&process,1,0,&t60)||ssx3_player_control_boost(&legacy,&process,1,0))return 0;
 double drain=ssx3_native_pc24_mul_pair_extended(process.control_boost_drain,0x1.111112p-6f);
 float expected=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(drain,0.8f));
 if(memcmp(&one.effect_scalar_364,&expected,sizeof expected)||memcmp(&one.effect_scalar_364,&legacy.effect_scalar_364,sizeof expected))return 0;
 boost_case(&p60);boost_case(&p90);
 for(unsigned i=0;i<60;i++)if(ssx3_player_control_boost_timed(&p60,&process,1,0,&t60))return 0;
 for(unsigned i=0;i<90;i++)if(ssx3_player_control_boost_timed(&p90,&process,1,0,&t90))return 0;
 if(fabsf(p60.effect_scalar_364-0.5f)>0.0001f||fabsf(p90.effect_scalar_364-0.5f)>0.0001f||
    fabsf(p60.effect_scalar_364-p90.effect_scalar_364)>0.0001f)return 0;
 boost_case(&bad);struct ssx3_player before=bad;struct ssx3_player_step_time invalid=t90;invalid.seconds=t60.seconds;
 if(ssx3_player_control_boost_timed(&bad,&process,1,1,&invalid)!=EINVAL||memcmp(&bad,&before,sizeof bad))return 0;
 return 1;
}
