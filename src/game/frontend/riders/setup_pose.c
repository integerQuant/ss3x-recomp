#include "frontend/animation/owner.h"
#include "frontend/riders/setup_pose.h"
#include "frontend/riders/character_select.h"
#include "frontend/startup/owner.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "player/animation/runtime.h"
#include "services/game/game_music.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>

int ssx3_fe_setup_update_pose(struct ssx3_native_first_state *frontend,unsigned player,
 struct ssx3_fe_setup_pose *pose,int *error)
{
 if(!error)return 0;*error=0;
 if(!frontend||!frontend->process||!pose||player>=2){*error=EINVAL;return 0;}
 struct ssx3_menu_actor *actor=&frontend->actors[player];
 if(actor->asset_group<0||actor->asset_group>=10||!actor->state_flags[1]||
    !actor->state_flags[0]||!pose->visible)return 1;
 struct ssx3_renderer *renderer=frontend->process->renderer;
 if(!renderer||!renderer->owner||!renderer->owner->world){*error=EINVAL;return 0;}
 struct ssx3_render_world *world=renderer->owner->world;
 static const float x[3]={1,0,0},y[3]={0,1,0},z[3]={0,0,1};
 float transform[8]={136,-250,-82,1,0,0,0,1};
 const float radians=ssx3_native_original_mul_f32(100.0f,0x1.1df46ap-6f);
 if(!ssx3_fe_character_rotate_quaternion(transform+4,x,0)||
    !ssx3_fe_character_rotate_quaternion(transform+4,y,0)||
    !ssx3_fe_character_rotate_quaternion(transform+4,z,radians)){*error=ERANGE;return 0;}
 memcpy(actor->current_transform,transform,sizeof transform);
 if(!ssx3_menu_actor_update_pose(actor,renderer)){*error=EIO;return 0;}
 memcpy(actor->target_transform,transform,sizeof transform);
 actor->target_transform[0]=0;actor->target_transform[1]=10000;actor->target_transform[2]=0;actor->target_transform[3]=1;
 if(!ssx3_menu_actor_update_pose(actor,renderer)){*error=EIO;return 0;}
 if(pose->initial_animation){
  if(actor->animation){struct ssx3_animation_runtime *runtime=frontend->process->animation;
   if(!runtime||!runtime->selection||!runtime->mapping){*error=EINVAL;return 0;}
   ssx3_menu_animation_owner_reset(actor->animation,world->identity_transform);
   if(ssx3_menu_animation_select(&runtime->selection->catalog,0x1b3u,actor->animation_mask,
       &world->random,&actor->selected_animation)!=SSX3_MENU_ANIMATION_SELECTED){*error=EIO;return 0;}
   if(actor->selected_animation!=0x207u){uint32_t result;
    if(!ssx3_animation_process_apply(runtime->mapping,actor->animation,0x1b3u,actor->selected_animation,
       0,-1.0f,world->identity_transform,&result)){*error=EIO;return 0;}}
  }
  actor->transform_override=0;pose->initial_animation=0;pose->audio_pending=1;
 }
 if(pose->audio_pending){
  /* 89C18 invokes81100 after the real animation/reset stores. */
  int native=ssx3_menu_actor_consume_character_audio(actor,frontend->process->audio?frontend->process->audio->owner:NULL);
  pose->audio_pending=native&&(actor->pending_character_audio[0]||actor->pending_character_audio[1]);
  if(native){*error=native;return 0;}
 }
 ssx3_menu_actor_request_active(actor,1);return 1;
}
