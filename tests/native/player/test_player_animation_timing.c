#include "player/animation/assets.h"
#include "player/animation/process.h"
#include "frontend/animation/owner.h"
#include "frontend/animation/select.h"
#include "frontend/animation/update.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "player/state/transition.h"
#include "physics/control/button_animation.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <math.h>
#include <stdint.h>
#include <string.h>

struct animation_case {
 struct ssx3_menu_mesh_scene scene;
 struct ssx3_menu_animation_list lists[6];
 struct ssx3_menu_animation_owner owner;
 struct ssx3_menu_animation_node node;
 struct ssx3_menu_animation_modifier event;
};
static void animation_case_init(struct animation_case *c,struct ssx3_animation_registry *registry,unsigned id)
{
 memset(c,0,sizeof *c);c->owner.scene=&c->scene;c->owner.registry=registry;c->owner.lists=c->lists;
 c->lists[0].head=&c->node;c->lists[0].count=1;c->node.identifier=id;
 c->node.channel[0].enabled=1;c->node.channel[0].mode=1;c->node.channel[0].speed=1.0f;
 c->node.channel[0].end_time=2.0f;c->node.channel[0].weight=1.0f;c->node.transform_parameter=UINT32_C(0x3f800000);
 c->node.modifiers=&c->event;c->event.key=3;c->event.value=0.02f;
}
static int trick_fades(struct ssx3_animation_registry *registry,unsigned rate,const float identity[8])
{
 struct ssx3_menu_mesh_scene scene={0};
 struct ssx3_menu_animation_owner *owner=NULL;
 struct ssx3_animation_process process={0};struct ssx3_menu_animation_catalog catalog={0};
 struct ssx3_game_random random={0};struct ssx3_player player={0};
 ssx3_animation_process_initialize(&process,registry);
 process.selector[0]=0;
 if(!ssx3_menu_animation_owner_create(&owner,&scene,identity))return 0;
 int ok=0;uint32_t result;
 if(!ssx3_animation_process_apply(&process,owner,72,0,0,-1,identity,&result)||
    !ssx3_animation_process_apply(&process,owner,86,0,0,-1,identity,&result)||
    !ssx3_animation_has_trick_motion(&process,owner)||
    ssx3_menu_animation_list_fade(owner,1,0.33f)||
    !ssx3_animation_process_apply(&process,owner,0x11f,0,0,-1,identity,&result)||
    !ssx3_animation_process_apply(&process,owner,0x131,0,0,-1,identity,&result))goto done;
 float delta=1.0f/rate;
 for(unsigned i=1;i<=rate/2;i++){
  if(ssx3_player_animation_update_timed(owner,&process,&catalog,&random,0,0,1.0f,delta,identity,&player))goto done;
  const struct ssx3_menu_animation_node *overlay=owner->lists[1].head,*base=owner->lists[2].head;
  float time=i*delta;
  if(!base||base->identifier!=0x131||ssx3_animation_has_trick_motion(&process,owner)!=(time<0.23f))goto done;
  if(time<0.33f){
   if(!overlay||fabsf(overlay->gain-(1-time/0.33f))>0.00001f)goto done;
  }else if(overlay)goto done;
  if(time<0.23f){
   const struct ssx3_menu_animation_node *neutral=base->next;
   if(!neutral||neutral->identifier!=0x11f||!neutral->next||neutral->next->identifier!=72||
      fabsf(base->gain-time/0.23f)>0.00001f||fabsf(neutral->next->gain+base->gain-1)>0.00001f)goto done;
  }else if(base->next||base->gain!=1.0f)goto done;
 }
 ok=1;
done:
 ssx3_menu_animation_owner_destroy(&owner);ssx3_menu_mesh_scene_close(&scene);return ok;
}
static int punch_contact(struct ssx3_animation_registry *registry,unsigned side)
{
 struct ssx3_animation_process process={0};
 ssx3_animation_process_initialize(&process,registry);
 struct ssx3_menu_animation_catalog catalog={0};
 struct ssx3_game_random random={0};
 struct ssx3_render_world world={0};
 struct ssx3_player_reset_services s={.animations=&process,.catalog=&catalog,.random=&random,.render_world=&world};
 struct ssx3_menu_animation_node base={.gain=0.5f,.target_gain=0.5f},arm={.event_active=1};
 struct ssx3_menu_animation_list lists[6]={{.head=&base,.count=1},{.head=&arm,.count=1}};
 struct ssx3_menu_animation_owner owner={.lists=lists,.current={0x147u-side,0x144u-side}};
 struct ssx3_player p={.load_state=7,.effect_intensity_3b0=0.5f};
 p.load_prefix.animation.animation=&owner;p.physics.constructed=1;p.reset.value_36c=1;
 int active,selected;
 for(int air=1;air>=0;air--){
  p.physics.mode=air;
  if(ssx3_player_physics_change_submode(&p,&s,air?4:0)||arm.transform_parameter||
     owner.current[0]!=0x147u-side||base.transition_removes)return 0;
  float charge=p.effect_intensity_3b0;
  if(ssx3_player_update_button_animation_outcome(&p,&s,!side,side,&active,&selected)||
     !active||selected||p.effect_intensity_3b0<=charge||base.target_gain!=p.effect_intensity_3b0)return 0;
 }
 if(ssx3_player_update_button_animation(&p,&s,0,0,&active))return 0;
 return arm.transform_parameter==0x3f800000u&&base.transition_removes&&base.target_gain==0;
}
int ssx3_test_player_animation_timing(void)
{
 struct ssx3_animation_registry registry={0};
 struct ssx3_animation_clip clip={.name_id=1,.segments_per_group=1,.frame_count=31,.frames_per_segment=2};
 struct ssx3_animation_bank bank={.clips=&clip,.clip_count=1};
 struct ssx3_animation_process process={0};struct ssx3_menu_animation_catalog catalog={0};
 struct ssx3_game_random random={0};struct ssx3_player player={0};
 struct animation_case legacy,timed,high,absolute;
 const float identity[8]={0,0,0,1,0,0,0,1};int ok=0;
 if(!ssx3_native_numeric_thread_init()||ssx3_animation_registry_open(&registry))return 0;
 registry.bank[0]=&bank;process.registry=&registry;process.metadata[2].update_kind=11;
 animation_case_init(&legacy,&registry,1);animation_case_init(&timed,&registry,1);
 animation_case_init(&high,&registry,1);animation_case_init(&absolute,&registry,2);
 if(ssx3_player_animation_update(&legacy.owner,&process,&catalog,&random,0,0,1.0f,identity,&player))goto done;
 if(ssx3_player_animation_update_timed(&timed.owner,&process,&catalog,&random,0,0,1.0f,0x1.111112p-6f,identity,&player))goto done;
 if(memcmp(&legacy.node.channel,&timed.node.channel,sizeof legacy.node.channel)||legacy.node.event_active!=timed.node.event_active)goto done;
 if(ssx3_player_animation_update_timed(&high.owner,&process,&catalog,&random,0,0,1.0f,0x1.6c16c2p-7f,identity,&player))goto done;
 if(high.node.event_active||high.node.channel[0].time>=0.02f)goto done;
 if(ssx3_player_animation_update_timed(&high.owner,&process,&catalog,&random,0,0,1.0f,0x1.6c16c2p-7f,identity,&player))goto done;
 if(!(high.node.event_new&(UINT64_C(1)<<3))||high.node.channel[0].time<=0.02f)goto done;
 if(ssx3_player_animation_update_timed(&high.owner,&process,&catalog,&random,0,0,1.0f,0x1.6c16c2p-7f,identity,&player))goto done;
 if(high.node.event_new&(UINT64_C(1)<<3))goto done;
 if(ssx3_player_animation_update_timed(&absolute.owner,&process,&catalog,&random,0,0,0.5f,0x1.6c16c2p-7f,identity,&player))goto done;
 if(absolute.node.channel[0].time!=1.0f||absolute.node.channel[1].time!=0x1.6c16c2p-7f)goto done;
 ok=trick_fades(&registry,60,identity)&&trick_fades(&registry,90,identity)&&
    punch_contact(&registry,0)&&punch_contact(&registry,1);
done:
 ssx3_menu_mesh_scene_close(&legacy.scene);ssx3_menu_mesh_scene_close(&timed.scene);
 ssx3_menu_mesh_scene_close(&high.scene);ssx3_menu_mesh_scene_close(&absolute.scene);
 registry.bank[0]=NULL;if(ssx3_animation_registry_close(&registry))ok=0;
 return ok;
}
