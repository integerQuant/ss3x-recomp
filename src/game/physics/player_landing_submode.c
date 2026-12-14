#include "physics/player_landing_submode.h"
#include "player/player_owner.h"
#include <errno.h>
/* 3B2C0: Physics+2D8 vbtable resolves adjusted+3C8 to Player+3C0,
 * and adjusted+274 to the Player+26C channel. */
int ssx3_player_landing_submode_enter(struct ssx3_player_landing_submode *s,struct ssx3_player *p,const float *step)
{
 if(!s||!p||!step)return EINVAL;
 s->value=0.0f;p->reset.physics_3c0=0.0f;s->index=-1;
 p->channels[SSX3_PLAYER_CHANNEL_1].target=0.0f;p->channels[SSX3_PLAYER_CHANNEL_1].step=*step;return 0;
}
/* 3B300 adjusted+2B0 is the independent Player+2A8 channel. */
int ssx3_player_landing_submode_exit(struct ssx3_player *p,const float *step)
{
 if(!p||!step)return EINVAL;
 p->channels[SSX3_PLAYER_CHANNEL_6].target=0.0f;p->channels[SSX3_PLAYER_CHANNEL_6].step=*step;return 0;
}
