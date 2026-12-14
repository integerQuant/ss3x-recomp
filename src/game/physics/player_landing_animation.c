#include "physics/player_landing_animation.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "rendering/renderer_owner.h"
#include "player/animation/initial_animation.h"
#include <errno.h>
int ssx3_player_landing_animation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,int previous)
{
 if(!p||!s)return EINVAL;
 if(!s->render_world||!s->animations||!s->catalog||!s->random)return ENODATA;
 uint32_t kind=p->reset.value_390,selection;
 if(kind==4)selection=previous?0x45u:0x14u;
 else if(kind==3)selection=previous?0x46u:0x13u;
 else selection=previous?0x44u:0x12u;
 int e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,
  s->random,p->load_prefix.character_mask,selection,s->render_world->identity_transform);
 if(e)p->physics.input_failure=e;return e;
}
