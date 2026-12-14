#include "services/modes/mode_trophy.h"
#include "gameplay/awards/apply.h"
#include "gameplay/awards/results.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services.h"
#include "services/numeric/game_random.h"
#include <errno.h>
int ssx3_rider_award_reconcile_all(struct ssx3_rider_award_services *,int32_t,int32_t);
static int kind_access(struct ssx3_rider_award_services *s,unsigned k){int present;return ssx3_game_services_kind_access(s->services,k,&present);}
static struct ssx3_menu_asset_identifier *entry(struct ssx3_bolt_equipment *equipment,int id)
{
 if(id<0||(size_t)id>=equipment->reverse_count||!equipment->reverse)return NULL;
 int index=equipment->reverse[id];if(index<0||(size_t)index>=equipment->count)return NULL;
 return &equipment->entries[index];
}
int ssx3_mode_grant_trophy(struct ssx3_rider_award_services *s,int32_t profile,int32_t character,unsigned id)
{
 if(!s||!s->services||!s->characters||!s->results||!s->random||profile<0||profile>=3||character<0||character>=10||id<17||id>=32)return EINVAL;
 struct ssx3_character_settings *v=&s->characters->profiles[profile][character];
 if(id>=20&&(v->summary&(UINT32_C(1)<<id)))return 0;
 int e=kind_access(s,9);if(e)return e;
 struct ssx3_bolt_equipment *eq=&v->equipment;struct ssx3_bolt_catalog *catalog=eq->catalog;
 if(!catalog||!catalog->loaded||!eq->admitted)return ENODATA;
 struct ssx3_bolt_span span=catalog->primary[character];
 if(span.first>catalog->record_count||span.count>catalog->record_count-span.first)return ERANGE;
 unsigned candidates=0;
 for(size_t i=span.first;i<span.first+span.count;i++)if(catalog->details[i].flags&0x800u){
  struct ssx3_menu_asset_identifier *item=entry(eq,catalog->records[i].equipment_id);if(!item)return ENODATA;
  if(!(item->attributes&2u))++candidates;
 }
 int chosen=-1;
 if(candidates){unsigned wanted=ssx3_game_random_next(s->random)%candidates;
  for(size_t i=span.first;i<span.first+span.count;i++)if(catalog->details[i].flags&0x800u){
   struct ssx3_menu_asset_identifier *item=entry(eq,catalog->records[i].equipment_id);if(!item)return ENODATA;
   if(!(item->attributes&2u)){if(!wanted){chosen=catalog->records[i].equipment_id;break;}--wanted;}
  }
 }
 v->summary|=UINT32_C(1)<<id;
 if(chosen>=0){
  e=kind_access(s,9);if(e)return e;
  e=ssx3_rider_award_results_record(s->results,id,9,chosen);if(e)return e;
  e=kind_access(s,11);if(e)return e;
  struct ssx3_menu_asset_identifier *item=entry(eq,chosen);if(!item)return ENODATA;item->attributes|=2u;
  for(size_t i=span.first;i<span.first+span.count;i++){
   int n=catalog->details[i].cost;if(n>0)n*=10;
   if(n==-chosen){item=entry(eq,catalog->records[i].equipment_id);if(!item)return ENODATA;item->attributes|=2u;}
  }
  e=kind_access(s,9);if(e)return e;
 }
 return ssx3_rider_award_reconcile_all(s,profile,character);
}
