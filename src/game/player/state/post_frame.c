#include "player/state/post_frame.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "player/effects/attached_effects.h"
#include "scene/particles/update.h"
#include "frontend/scenes/particles.h"
#include "frontend/equipment/bolt_catalog.h"
#include "frontend/equipment/bolt_equipment.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "rendering/renderer/owner.h"
#include <errno.h>

/* 13F810: an existing matching slot is retained; a full table returns zero.
 * 13F6F0's actual allocation publishes its resulting slot (including -1). */
static int select_effect(struct ssx3_player_bolt_on *o,int preset,int attachment,
 struct ssx3_render_world *world,unsigned *out)
{
 for(unsigned i=0;i<15;i++)if(o->entries[i].slot!=-1&&
    o->entries[i].attachment==attachment&&o->entries[i].preset==preset){*out=i;return 0;}
 int32_t index=-1;
 int e=ssx3_player_bolt_on_add(o,preset,attachment,world->identity_matrix,world->zero_vector,
  &world->globals.default_state,&world->random,&index);
 if(e)return e;
 if(index<0||index>=15)return ERANGE;*out=(unsigned)index;return 0;
}
/* Player arm of13F850, distinct from the FE actor/UI-context arm. 4CD20
 * borrows the selected saved profile;1F790/1F760 read the current kind1
 * snapshot independently. These arrays are never substituted for each other. */
static int update_bolt_on(struct ssx3_player *p,const struct ssx3_player_reset_services *s,struct ssx3_render_world *world)
{
 struct ssx3_player_bolt_on *o=&p->bolt_on;
 if(!o->enabled)return 0;
 if(o->player!=p||o->attached!=&p->attached_effects||!o->attached->collection||
    !s->characters||!s->service_data||!s->service_data->owner||!s->render_world)return ENODATA;
 const struct ssx3_character_process *c=s->characters;
 if(p->selection_index<0||p->selection_index>=6||!c->catalog||!c->catalog->loaded)return ENODATA;
 unsigned selection=(unsigned)p->selection_index,mapped=c->active_selections[selection];
 if(mapped>=6)return ERANGE;
 int32_t category=-1;
 if(!ssx3_character_selected_category(c,selection,&category)||category<0||category>=3)return ERANGE;
 int saved_character=c->selections[mapped].character;
 if(saved_character<0||saved_character>=10)return ERANGE;
 const struct ssx3_bolt_equipment *equipment=&c->profiles[category][saved_character].equipment;
 if(!equipment->admitted||equipment->catalog!=c->catalog)return ENODATA;
 int present=0,e=ssx3_game_services_kind_access(s->service_data->owner,1,&present);
 if(e)return e;if(!present)return ENODATA;
 /*51DA0 maps again at its Source call; no callback mutates the mapping
  * between that getter's admission and this native direct read. */
 mapped=c->active_selections[selection];if(mapped>=6)return ERANGE;
 int mode=s->service_data->current_selections[mapped].variant;
 if(mode<10){
  e=ssx3_game_services_kind_access(s->service_data->owner,1,&present);
  if(e)return e;if(!present)return ENODATA;
  mapped=c->active_selections[selection];if(mapped>=6)return ERANGE;
  mode=s->service_data->current_selections[mapped].character;
 }
 if(mode<0||mode>=SSX3_BOLT_MODES)return ERANGE;
 const struct ssx3_particle_action_span *span=&c->catalog->action_modes[mode];
 if(span->count&&!span->records)return ENODATA;
 unsigned char seen[15]={0};
 for(size_t i=0;i<span->count;i++){
  const struct ssx3_particle_action_record *r=&span->records[i];
  if(r->preset==-1)continue;
  /* For alternate variants, Source computes the equipment pointer but
   * never dereferences it. Only the mode<10 arm consumes attributes. */
  if(mode<10){
   if(r->equipment_id<0||!equipment->reverse||(size_t)r->equipment_id>=equipment->reverse_count)return ERANGE;
   int index=equipment->reverse[r->equipment_id];if(index<0||(size_t)index>=equipment->count)return ENODATA;
   if(!(equipment->entries[index].attributes&0x10u))continue;
  }
  for(unsigned j=0;j<2;j++){
   int attachment=r->attachments[j];if(attachment==-1)continue;
   int preset=r->preset;unsigned index=0;
   if(preset>=50){
    e=select_effect(o,preset-50,attachment,world,&index);if(e)return e;
    seen[index]=1;preset-=49;
   }
   e=select_effect(o,preset,attachment,world,&index);if(e)return e;seen[index]=1;
  }
 }
 for(unsigned i=0;i<15;i++)if(o->entries[i].slot!=-1&&!seen[i]){
  int32_t slot=o->entries[i].slot;
  if(slot<0||slot>=10)return ERANGE;
  if(!ssx3_particle_collection_remove(o->attached->collection,(unsigned)slot))return EBUSY;
  o->entries[i].slot=-1;
 }
 o->enabled=0;return 0;
}
int ssx3_player_post_frame(struct ssx3_player *p,const struct ssx3_player_reset_services *s,unsigned *phase)
{
 if(!p||!s||!phase)return EINVAL;
 if(p->load_state!=7||p->reset.failure)return p->reset.failure?p->reset.failure:EBUSY;
 if(*phase>1)return EINVAL;
 struct ssx3_render_world *world=s->renderer&&s->renderer->owner?s->renderer->owner->world:NULL;
 if(!world||world!=s->render_world)return ENODATA;
 if(*phase==0){
  if(!s->render_world||p->attached_effects.player!=p||!p->attached_effects.collection)return ENODATA;
  if(!ssx3_player_particles_update(p->attached_effects.collection,world,&world->particle_inputs))return EIO;
  *phase=1;
 }
 int e=update_bolt_on(p,s,world);if(e)return e;
 *phase=0;return 0;
}
