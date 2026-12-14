#include "player/physics/step_time.h"
#include "player/state/reset.h"
#include "player/manager/manager.h"
#include "player/physics/step.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <math.h>
int ssx3_player_step_time_init(struct ssx3_player_step_time *out,unsigned rate)
{
 if(!out)return EINVAL;
 *out=(struct ssx3_player_step_time){0};
 if(rate==60)*out=(struct ssx3_player_step_time){60,0x1.111112p-6f,1.0f};
 else if(rate==90)*out=(struct ssx3_player_step_time){90,0x1.6c16c2p-7f,0x1.555556p-1f};
 else return ENOTSUP;
 return 0;
}
int ssx3_player_step_time_validate(const struct ssx3_player_step_time *time)
{
 if(!time)return EINVAL;
 struct ssx3_player_step_time expected;int e=ssx3_player_step_time_init(&expected,time->rate);if(e)return e;
 return time->seconds==expected.seconds&&time->legacy_frames==expected.legacy_frames?0:EINVAL;
}
int ssx3_player_step_time_decay(const struct ssx3_player_step_time *time,float factor,float *out)
{
 if(!out||!isfinite(factor)||factor<0.0f||factor>1.0f)return EINVAL;
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 *out=time->rate==60?factor:powf(factor,time->legacy_frames);return 0;
}
int ssx3_player_step_time_read(const struct ssx3_player_reset_services *s,struct ssx3_player_step_time *out)
{
 if(!s||!out)return EINVAL;
 *out=(struct ssx3_player_step_time){0};
 if(!s->physics_step){
  if(s->physics_step_sequence||s->physics_step_generation)return EINVAL;
  if(s->players&&(s->players->state3_pose_frame.stage||s->players->state3_pose_frame.executing))return EBUSY;
  return ssx3_player_step_time_init(out,60);
 }
 if(!s->players||!s->players->constructed||s->physics_step!=&s->players->state3_pose_frame)return EINVAL;
 const struct ssx3_player_step *step=s->physics_step;
 if(!step->executing||s->players->cancellations.pose.active||!s->physics_step_sequence||s->physics_step_sequence!=step->contact_sequence||
    !s->physics_step_generation||s->physics_step_generation!=s->players->physics_generation)return EBUSY;
 int e=ssx3_player_step_validate(s->players);if(e)return e;
 struct ssx3_player_step_time expected;
 e=ssx3_player_step_time_init(&expected,step->time.rate);if(e)return e;
 if(expected.seconds!=step->time.seconds||expected.legacy_frames!=step->time.legacy_frames)return EINVAL;
 *out=expected;return 0;
}
int ssx3_player_step_elapsed(const struct ssx3_player_reset_services *s,float scale,float *out)
{
 if(!out)return EINVAL;
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_read(s,&time);if(e)return e;
 *out=ssx3_native_original_mul_f32(scale,time.seconds);return 0;
}
int ssx3_player_step_frames(const struct ssx3_player_reset_services *s,float scale,float *out)
{
 if(!out)return EINVAL;
 struct ssx3_player_step_time time;int e=ssx3_player_step_time_read(s,&time);if(e)return e;
 *out=time.rate==60?scale:ssx3_native_original_mul_f32(scale,time.legacy_frames);return 0;
}
