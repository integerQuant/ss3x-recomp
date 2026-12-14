#include "player/effects/effect_process.h"
#include "player/effects/effect_surface.h"
#include "player/effects/effect_course.h"
#include "player/state/owner.h"
#include "physics/contacts/contact_physics.h"
#include "grid/actors/actor.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
static float clamp_tenth(float value)
{
 if(ssx3_native_original_compare_f32(value,0)==SSX3_NUM_LESS)return 0;
 if(ssx3_native_original_compare_f32(value,0.1f)==SSX3_NUM_GREATER)return 0.1f;
 return value;
}
/* 30240: resolve the real Source-owned kind-1 collection, never an address. */
static int patch_lookup(const struct ssx3_native_grid_actor *actor,uint32_t key,
 const struct ssx3_renderer_grid_patch **out)
{
 *out=NULL;unsigned category=key&255u;size_t index=key>>8;
 if(!actor->world.categories||category>=actor->world.category_count)return ENOTSUP;
 const struct ssx3_world_resource_collection *collection=actor->world.categories[category];
 if(!collection)return 0;
 if(index>=collection->count[1]||!collection->slots[1])return ENOTSUP;
 *out=collection->slots[1][index].object;return 0;
}
static int patch_active(const struct ssx3_native_grid_actor *actor,const struct ssx3_renderer_grid_patch *patch,int *active)
{
 *active=0;if(!patch||patch->surface_index<0)return 0;
 size_t section=patch->surface_category,group=(uint16_t)patch->surface_index;
 if(!actor->sections.sections||section>=actor->descriptor.section_count||
  !actor->scheduler.groups||group>=actor->descriptor.group_count)return ENOTSUP;
 *active=actor->sections.sections[section].state==6&&actor->scheduler.groups[group].state==3;
 return 0;
}
int ssx3_player_effect_update(struct ssx3_player_effect_process *p,struct ssx3_player *player,
 struct ssx3_renderer *renderer,const struct ssx3_native_grid_actor *actor,
 const struct ssx3_player_effect_course *course,int *native_error)
{
 if(!p||!p->constructed||!p->world||!player||!renderer||!actor||!native_error||
  player->selection_index<0||player->selection_index>=8)return EINVAL;
 *native_error=0;
 unsigned index=(unsigned)player->selection_index;
 uint32_t bits=0xc7c34f80u;float automatic;memcpy(&automatic,&bits,4);
 struct ssx3_player_effect_process_record *r=&p->records[index];
 for(unsigned j=0;j<9;j++) {
  int e=ssx3_player_effect_setting_update(r->settings[j],player->surface_contact_position[0],
   player->surface_contact_position[1],automatic);if(e)return e;
 }
 if(index>=6)return 0;
 int32_t course_section=-1;
 if(p->course_auto && index==0) {
  int e=ssx3_player_effect_course_section(course,&course_section);if(e)return e;
  if(course_section<0 || !actor->sections.sections ||
   (size_t)course_section>=actor->descriptor.section_count)return ENOTSUP;
 }
 if(p->course_auto && index==0 && actor->sections.sections[course_section].state==6 &&
    (uint32_t)course_section!=p->selected_section) {
  p->selected_section=(uint32_t)course_section;p->world->current_layer=(uint32_t)course_section;
 }
 double blend=ssx3_native_pc24_sub_extended(1,p->blend_rate);
 blend=ssx3_native_pc24_mul_extended(blend,r->blend);
 blend=ssx3_native_pc24_add_memory_extended(blend,player->surface_blend?p->blend_rate:0);
 r->blend=ssx3_native_pc24_store_extended(blend);
 const struct ssx3_renderer_grid_patch *patch=NULL;
 if(player->surface_patch_key!=-1) {
  uint32_t key=(uint32_t)player->surface_patch_key;
  int e=patch_lookup(actor,key,&patch);if(e)return e;
  if(index==0){p->selected_section=key&255u;p->world->current_layer=key&255u;}
 }
 int32_t mode=ssx3_player_physics_mode(&player->physics);
 if(mode==1) {
  if(!player->contact_physics)return ENOTSUP;
  const struct ssx3_player_contact_physics *contact=player->contact_physics;
  float color[4],ambient[4];memcpy(color,p->mode_color,sizeof color);memcpy(ambient,p->mode_ambient,sizeof ambient);
  float amount=0.02f;
  if((contact->state==1||contact->state==3)&&contact->contact_selector!=-1) {
   float diff=ssx3_native_original_sub_f32(contact->depth,contact->depth_reference);
   float half=ssx3_native_original_mul_f32(contact->depth,0.5f);
   float maximum=ssx3_native_original_compare_f32(half,p->contact_depth_minimum)==SSX3_NUM_GREATER?half:p->contact_depth_minimum;
   float threshold=ssx3_native_original_compare_f32(contact->depth,maximum)==SSX3_NUM_LESS?contact->depth:maximum;
   float remaining=ssx3_native_original_sub_f32(contact->depth,threshold);
   if(ssx3_native_original_compare_f32(diff,threshold)==SSX3_NUM_GREATER) {
    float adjusted=ssx3_native_original_sub_f32(diff,threshold);
    amount=clamp_tenth(ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(remaining,adjusted),remaining));
   } else {
    const struct ssx3_renderer_grid_patch *contact_patch;
    int e=patch_lookup(actor,(uint32_t)contact->contact_selector,&contact_patch);if(e)return e;
    e=ssx3_player_effect_surface(renderer,actor,contact_patch,contact->contact_coordinates[0],
      contact->contact_coordinates[1],p->surface_tint,color,ambient);if(e)return e;
    if(ssx3_native_original_compare_f32(threshold,0)==SSX3_NUM_GREATER)
     amount=clamp_tenth(ssx3_native_pc24_div_store(ssx3_native_pc24_sub_extended(threshold,diff),threshold));
    else amount=1;
   }
  }
  ssx3_player_effect_blend_color(r,color,ambient,amount);p->transition_pending=1;
 } else {
  int active,e=patch_active(actor,patch,&active);if(e)return e;
  if(active) {
   if(mode==4)p->transition_pending=1;
   else {
    float color[4],ambient[4];
    e=ssx3_player_effect_surface(renderer,actor,patch,player->surface_patch_coordinates[0],
      player->surface_patch_coordinates[1],p->surface_tint,color,ambient);if(e)return e;
    ssx3_player_effect_smooth_color(p,index,color,ambient,p->transition_pending);p->transition_pending=0;
   }
  } else {
   const float white[4]={0,1,1,1};
   ssx3_player_effect_smooth_color(p,index,white,p->mode_ambient,0);p->transition_pending=1;
  }
 }
 return ssx3_player_effect_update_lighting(p,index,native_error);
}
