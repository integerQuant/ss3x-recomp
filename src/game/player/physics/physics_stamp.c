#include "player/physics/physics_stamp.h"
#include <errno.h>
int ssx3_native_physics_stamp_validate(const struct ssx3_native_physics_stamp *time)
{
 if(!time||!time->owner||!time->epoch||!time->step)return EINVAL;
 return time->rate==60||time->rate==90?0:ENOTSUP;
}
