#include "player/physics/step_time.h"
#include "player/state/reset.h"
#include "player/manager/manager.h"
#include "gameplay/session/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <float.h>
#include <string.h>
int ssx3_test_player_step_time(void)
{
 struct ssx3_native_gameplay_state game={0};struct ssx3_player_manager manager={0},foreign={0};
 struct ssx3_player_reset_services s={0};struct ssx3_player_step_time time;
 int ok=0;float result;
 if(ssx3_native_gameplay_owner_construct(&game))return 0;
 if(ssx3_player_manager_construct(&manager,&game))goto done;
 s.players=&manager;
 if(ssx3_player_step_time_read(&s,&time)||time.rate!=60||time.seconds!=0x1.111112p-6f||time.legacy_frames!=1.0f)goto done;
 const float scales[]={1.0f,0.5f,2.0f,0.0f,-0.0f,FLT_MIN};
 for(unsigned i=0;i<sizeof scales/sizeof scales[0];i++){
  float expected=ssx3_native_original_mul_f32(scales[i],0x1.111112p-6f);
  if(ssx3_player_step_elapsed(&s,scales[i],&result)||memcmp(&result,&expected,sizeof result))goto done;
  if(ssx3_player_step_frames(&s,scales[i],&result)||memcmp(&result,&scales[i],sizeof result))goto done;
 }
 if(ssx3_player_step_time_init(&time,90)||time.seconds!=0x1.6c16c2p-7f||time.legacy_frames!=0x1.555556p-1f)goto done;
 if(ssx3_player_step_time_init(&time,144)!=ENOTSUP||time.rate||time.seconds||time.legacy_frames)goto done;
 if(ssx3_player_step_time_init(NULL,60)!=EINVAL||ssx3_player_step_time_read(NULL,&time)!=EINVAL)goto done;
 s.physics_step_sequence=1;
 if(ssx3_player_step_time_read(&s,&time)!=EINVAL)goto done;
 s.physics_step_sequence=0;s.physics_step_generation=manager.physics_generation;
 if(ssx3_player_step_time_read(&s,&time)!=EINVAL)goto done;
 s.physics_step=&foreign.state3_pose_frame;
 if(ssx3_player_step_time_read(&s,&time)!=EINVAL)goto done;
 s.physics_step=&manager.state3_pose_frame;s.physics_step_sequence=1;
 if(ssx3_player_step_time_read(&s,&time)!=EBUSY)goto done;
 uint64_t generation=manager.physics_generation;
 if(!generation||ssx3_player_manager_close(&manager))goto done;
 if(ssx3_player_step_time_read(&s,&time)!=EINVAL)goto done;
 if(ssx3_player_manager_construct(&manager,&game)||manager.physics_generation==generation)goto done;
 if(ssx3_player_step_time_read(&s,&time)!=EBUSY)goto done;
 s.physics_step=NULL;s.physics_step_sequence=s.physics_step_generation=0;
 if(ssx3_player_step_time_read(&s,&time)||time.rate!=60)goto done;
 ok=1;
done:
 if(ssx3_player_manager_close(&manager))ok=0;
 if(ssx3_native_gameplay_owner_close(&game))ok=0;
 return ok;
}
