#include "player/loading/load_list.h"
#include "frontend/riders/character_process.h"
#include "frontend/equipment/bolt_equipment.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
int ssx3_player_load_list_open(struct ssx3_player_load_list *out,const struct ssx3_character_process *p,unsigned player)
{
 if(!out||out->items||out->characters||!p||!p->catalog||!p->catalog->loaded||player>=19||p->active_selections[player]>=6)return EINVAL;
 const struct ssx3_character_selection *selection=&p->selections[p->active_selections[player]];
 int32_t mode=selection->character,variant=selection->variant,profile=-1;
 int32_t catalog_mode=variant?variant:mode;
 if(catalog_mode<0||catalog_mode>=SSX3_BOLT_MODES)return EINVAL;
 struct ssx3_bolt_catalog *catalog=p->catalog;struct ssx3_bolt_span span=catalog->primary[(unsigned)catalog_mode];
 if(span.first>catalog->record_count||span.count>catalog->record_count-span.first||span.count>SIZE_MAX/sizeof *out->items)return EINVAL;
 const struct ssx3_bolt_equipment *equipment=NULL;
 if(!variant){
  if(mode<0||mode>=10||!ssx3_character_selected_category(p,player,&profile)||profile<0||profile>=3)return EINVAL;
  equipment=&p->profiles[profile][mode].equipment;
  if(!equipment->admitted||equipment->catalog!=catalog)return ENODATA;
 }
 const struct ssx3_bolt_detail **items=span.count?malloc(span.count*sizeof *items):NULL;
 if(span.count&&!items)return ENOMEM;
 size_t count=0;
 for(size_t i=0;i<span.count;i++){
  size_t record=span.first+i;
  if(equipment){
   int32_t id=catalog->records[record].equipment_id;
   if(id<0||(size_t)id>=equipment->reverse_count){free(items);return EINVAL;}
   int16_t entry=equipment->reverse[id];
   if(entry<0||(size_t)entry>=equipment->count){free(items);return EINVAL;}
   if(!(equipment->entries[entry].attributes&0x10u))continue;
  }
  items[count++]=&catalog->details[record];
 }
 if(catalog->borrowers==UINT_MAX){free(items);return EOVERFLOW;}
 ++catalog->borrowers;out->characters=p;out->catalog=catalog;out->equipment=equipment;out->items=items;out->count=count;
 out->character=mode;out->variant=variant;out->profile=profile;return 0;
}
void ssx3_player_load_list_close(struct ssx3_player_load_list *list)
{if(list){if(list->catalog)--((struct ssx3_bolt_catalog *)list->catalog)->borrowers;
 free(list->items);memset(list,0,sizeof *list);}}
