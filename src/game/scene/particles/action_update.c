#include "scene/particles/action_update.h"
#include "scene/particles/actions.h"
#include "scene/particles/allocation.h"
#include "frontend/scenes/particles.h"
#include "frontend/scenes/actor.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "frontend/ui/engine.h"
#include <string.h>

/* 13F810/13F6F0: match the two meaningful game identifiers first; a full
 * 15-slot list returns source slot zero without inventing an allocation. */
static int select_action(struct ssx3_menu_particle_actions *owner,int32_t preset,
 int32_t attachment,struct ssx3_render_world *world,unsigned *index)
{
 for(unsigned i=0;i<15;i++) {
  struct ssx3_menu_particle_action *a=&owner->slot[i];
  if(a->effect_index!=-1&&a->first==attachment&&a->second==preset){*index=i;return 1;}
 }
 unsigned i=0;while(i<15&&owner->slot[i].effect_index!=-1)++i;
 if(i==15){*index=0;return 1;}
 int32_t effect=-1;
 if(preset<0||!ssx3_menu_particles_create_effect(owner->collection,(unsigned)preset,attachment,
   world->identity_matrix,world->zero_vector,&world->globals.default_state,&world->random,&effect))return 0;
 owner->slot[i].effect_index=effect;owner->slot[i].first=attachment;owner->slot[i].second=preset;
 *index=i;return 1;
}
int ssx3_menu_particle_actions_update(struct ssx3_menu_particle_actions *owner,
 const struct ssx3_particle_action_game_data *data,struct ssx3_render_world *world)
{
 if(!owner)return 0;
 if(!owner->enabled)return 1;
 if(!data||!world||!owner->actor||!owner->collection)return 0;
 int32_t mode=owner->actor->asset_group;
 if(mode<0||mode>=10||(size_t)mode>=data->mode_count||!data->modes||
    !data->ui||!data->equipment)return 0;
 /* 1AAEE0 walks the real primary list to the active context, then reads its
  * signed +44 category at this source point. The actor pins that list. */
 const struct ssx3_ui_context *context=data->ui->first_primary_context;
 while(context&&!(context->state_flags&0x20u))context=context->next;
 if(!context)return 0;
 int32_t category=context->equipment_category;
 if(category<0||(size_t)category>=data->category_count||
    (size_t)category>(SIZE_MAX-(size_t)mode)/10u)return 0;
 size_t equipment_slot=(size_t)category*10u+(size_t)mode;
 if(equipment_slot>=data->equipment_count)return 0;
 const struct ssx3_particle_action_span *span=&data->modes[mode];
 if(span->count&&!span->records)return 0;
 const struct ssx3_particle_equipment *equipment=
  &data->equipment[equipment_slot];
 if(!equipment->index||!equipment->entries)return 0;
 /* Actor admission pins the live metadata and equipment arrays through the
  * operation; establish every active record's native index once here. */
 for(size_t i=0;i<span->count;i++) {
  const struct ssx3_particle_action_record *record=&span->records[i];
  if(record->preset==-1)continue;
  if(record->equipment_id<0||(size_t)record->equipment_id>=equipment->index_count)return 0;
  int16_t mapped=equipment->index[record->equipment_id];
  if(mapped<0||(size_t)mapped>=equipment->entry_count)return 0;
 }
 unsigned char seen[15]={0};
 for(size_t i=0;i<span->count;i++) {
  const struct ssx3_particle_action_record *record=&span->records[i];
  if(record->preset==-1)continue;
  if(mode<10) {
   int16_t mapped=equipment->index[record->equipment_id];
   if(!(equipment->entries[mapped].attributes&0x10u))continue;
  }
  for(unsigned a=0;a<2;a++) {
   int32_t attachment=record->attachments[a];
   if(attachment==-1)continue;
   int32_t preset=record->preset;
   if(preset>=50) {
    unsigned slot;
    if(!select_action(owner,preset-50,attachment,world,&slot))return 0;
    seen[slot]=1;preset-=49;
   }
   unsigned slot;
   if(!select_action(owner,preset,attachment,world,&slot))return 0;
   seen[slot]=1;
  }
 }
 for(unsigned i=0;i<15;i++)if(owner->slot[i].effect_index!=-1&&!seen[i]) {
  int32_t index=owner->slot[i].effect_index;
  if(index<0||index>=10)return 0;
  struct ssx3_menu_particle_effect **effect=&owner->collection->effect[index];
  if(*effect&&(!(*effect)->ops||!(*effect)->ops->destroy||
     !(*effect)->ops->destroy(effect)||*effect))return 0;
  owner->slot[i].effect_index=-1;
 }
 owner->enabled=0;return 1;
}
