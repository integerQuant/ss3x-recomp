#include "frontend/scenes/actor.h"
#include <string.h>
/* 81270. Actor storage belongs to the real embedding state; no blanket zero
 * initialization is applied to source fields that 81270 did not write. */
int ssx3_menu_actor_construct(struct ssx3_menu_actor *actor,const float identity[8])
{
 if(!actor||!identity)return 0;
 actor->scene=NULL;actor->lifetime=NULL;
 actor->backings=NULL;actor->backing_count=0;
 actor->saved_texture_count=0;
 for(unsigned i=0;i<256;i++) {
  actor->saved_textures[i].selector=-1;
  actor->saved_textures[i].name[0]=0;
 }
 actor->loading_started=0;actor->stop_phase=0;actor->stop_busy=0;
 actor->update_failed=0;
 actor->retiring_scene=NULL;actor->retiring_auxiliary=NULL;
 actor->animation=NULL;actor->auxiliary_c74=NULL;actor->auxiliary_c70=NULL;
 actor->asset_release=NULL;actor->catalog_loan=NULL;
 actor->unindexed_asset_group=actor->unindexed_asset_index=-1;
 actor->partial_texture_selector=-1;
 memset(&actor->texture_failure,0,sizeof actor->texture_failure);
 actor->asset_group=-1;actor->asset_category=-1;
 actor->draw_flags=-1;actor->draw_sort_priority=-1;
 actor->requested_asset_group=-1;actor->requested_mode=0;
 actor->draw_visible=0;actor->effects_visible=0;actor->current_mode=0;
 actor->transform_override=0;actor->equipment_changed=0;
 actor->pending_character_audio[0]=actor->pending_character_audio[1]=0;
 for(unsigned i=0;i<4;i++)actor->state_flags[i]=0;
 actor->activation_requested=0;
 /* Native presentation owns a defined default: use the authored character
  * palette until the real cheat-preview owner requests an override.81270
  * leaves its original+CBB byte unwritten; no heap residue is reproduced. */
 actor->alternate_palette=0;actor->pose_bones_resolved=0;
 memcpy(actor->current_transform,identity,sizeof actor->current_transform);
 memcpy(actor->target_transform,identity,sizeof actor->target_transform);
 return 1;
}

void ssx3_menu_actor_set_alternate_palette(struct ssx3_menu_actor *actor,uint8_t value)
{
 actor->alternate_palette=value;
}

void ssx3_menu_actor_request_active(struct ssx3_menu_actor *actor,uint8_t value)
{
 if(!value){actor->activation_requested=0;actor->effects_visible=0;return;}
 if(actor->state_flags[3]&&actor->state_flags[1]&&actor->state_flags[0]&&actor->draw_flags<0)
  actor->effects_visible=1;
 else actor->activation_requested=1;
}

void ssx3_menu_actor_request_model(struct ssx3_menu_actor *actor,int32_t group,uint8_t mode,int32_t frame)
{
 actor->requested_asset_group=group;actor->requested_mode=mode;
 /*81351 compares zero/nonzero modes, not the byte values themselves. */
 if(!actor->equipment_changed&&group==actor->asset_group&&(!mode)==(!actor->current_mode)){
  if(group>=0&&group<10&&actor->state_flags[1]&&actor->state_flags[0]){
   actor->draw_flags=-1;
   actor->effects_visible=(uint8_t)(actor->effects_visible||actor->activation_requested);
   actor->activation_requested=0;
  }
 }else if(actor->draw_flags<0){
  uint32_t bits;memcpy(&bits,&frame,sizeof bits);bits+=4u;
  memcpy(&actor->draw_flags,&bits,sizeof bits);
  actor->activation_requested=actor->effects_visible;actor->effects_visible=0;
 }
}
