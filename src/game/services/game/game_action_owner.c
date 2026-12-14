#include "services/game/game_action_owner.h"
#include <errno.h>
#include "platform/common/frame_profile.h"

int ssx3_native_game_actions_load(struct ssx3_native_game_action_owner *owner,
 struct ssx3_native_file_channel *channel,const int32_t *priority)
{
 if(!owner||!channel||!priority||owner->binding[0].channel||owner->binding[1].channel)return 0;
 if(!ssx3_native_action_binding_open(&owner->binding[0],channel,priority,"data/config/input.map",1))return 0;
 if(!ssx3_native_action_binding_open(&owner->binding[1],channel,priority,"data/config/input2.map",0))return 0;
 return 1;
}
int ssx3_native_game_actions_attach(struct ssx3_native_game_action_owner *owner,
  struct ssx3_native_process_input *input)
{
 if(!owner||!input||owner->attached||!owner->binding[0].map.instructions||!owner->binding[1].map.instructions)return 0;
 const struct ssx3_native_game_controls *controls[4];
 const struct ssx3_native_controller *devices[4];
 for(unsigned i=0;i<4;i++){
  controls[i]=ssx3_native_process_input_controls(input,i);
  devices[i]=ssx3_native_process_input_controller(input,i);
  if(!controls[i]||!devices[i])return 0;
 }
 for(unsigned i=0;i<4;i++){
  owner->controllers[i].controls=controls[i];
  owner->controllers[i].device=devices[i];
  owner->controllers[i].actions=&owner->binding[0].map;
  owner->controllers[i].source=input;owner->controllers[i].source_port=i;
  owner->controller_slots[i]=&owner->controllers[i];
 }
  owner->input=input;owner->attached=1;
 return 1;
}
int ssx3_native_game_actions_close(struct ssx3_native_game_action_owner *owner)
{
  if(!owner)return 0;
  if(owner->player_borrowers)return 0;
 if(!ssx3_native_action_binding_close(&owner->binding[0]))return 0;
 if(!ssx3_native_action_binding_close(&owner->binding[1]))return 0;
 for(unsigned i=0;i<4;i++){
  owner->controller_slots[i]=NULL;owner->controllers[i].controls=NULL;owner->controllers[i].device=NULL;owner->controllers[i].actions=NULL;owner->controllers[i].source=NULL;owner->controllers[i].source_port=0;
 }
  owner->input=NULL;owner->attached=0;return 1;
}
int ssx3_native_game_actions_acquire_player(struct ssx3_native_game_action_owner *o,
 unsigned port,unsigned scheme,struct ssx3_native_ui_controller **out)
{
 if(!o||!out||*out||port>=4||scheme>=2)return EINVAL;
 if(!o->attached||!o->input||!o->binding[scheme].map.instructions||o->player_borrowers==UINT32_MAX)return ENODATA;
 int e=ssx3_native_process_input_acquire_player(o->input);if(e)return e;
 ++o->player_borrowers;o->controllers[port].actions=&o->binding[scheme].map;
 if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_CONTROLS port=%u scheme=%s method=%s tweak=%s\n",
  port,scheme?"Pro":"Default",scheme?"X":"LT",scheme?"LT":"X");
 *out=&o->controllers[port];return 0;
}
int ssx3_native_game_actions_release_player(struct ssx3_native_game_action_owner *o)
{return ssx3_native_game_actions_release_controller(o);}
int ssx3_native_game_actions_acquire_controller(struct ssx3_native_game_action_owner *o,unsigned port,
 struct ssx3_native_ui_controller **out)
{
 if(!o||!out||*out||port>=4)return EINVAL;
 if(!o->attached||!o->input||o->player_borrowers==UINT32_MAX)return ENODATA;
 int e=ssx3_native_process_input_acquire_player(o->input);if(e)return e;
 ++o->player_borrowers;*out=&o->controllers[port];return 0;
}
int ssx3_native_game_actions_release_controller(struct ssx3_native_game_action_owner *o)
{
 if(!o||!o->input||!o->player_borrowers)return EINVAL;
 int e=ssx3_native_process_input_release_player(o->input);if(e)return e;
 --o->player_borrowers;return 0;
}
