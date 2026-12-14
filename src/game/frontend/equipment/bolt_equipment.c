#include "frontend/equipment/bolt_equipment.h"
#include <stdlib.h>
#include <string.h>
struct ssx3_bolt_rule {
 struct ssx3_bolt_item *condition,*target;
 uint8_t condition_value,target_value;
};
struct rule_span {struct ssx3_bolt_rule *first;size_t count;};
struct ssx3_bolt_item {
 struct ssx3_menu_asset_identifier *entry;
 int32_t logical_identifier;
 const struct ssx3_bolt_detail *detail;
 struct ssx3_bolt_span enabled_group,disabled_group;
 struct rule_span rules[2];
};
static struct ssx3_bolt_item *resolve(struct ssx3_bolt_equipment *owner,int32_t id)
{
 if(id<0||(uint32_t)id>=owner->reverse_count)return NULL;
 int16_t index=owner->reverse[id];
 return index<0||(size_t)index>=owner->count?NULL:&owner->items[index];
}
static int group_span(const struct ssx3_bolt_catalog *catalog,
 struct ssx3_bolt_span mode,int32_t group,struct ssx3_bolt_span *out)
{
 size_t first=mode.count,count=0;
 for(size_t i=0;i<mode.count;i++)if(catalog->details[mode.first+i].group==group){first=i;break;}
 /*58600 independently counts until the first greater group, just as the
  * original optional precomputed group table does for admitted source data. */
 for(size_t i=0;i<mode.count;i++) {
  int32_t key=catalog->details[mode.first+i].group;
  if(key==group)++count;else if(key>group)break;
 }
 if(count&&(first==mode.count||count>mode.count-first))return 0;
 *out=(struct ssx3_bolt_span){first,count};return 1;
}
static int select_item(struct ssx3_bolt_equipment *,struct ssx3_bolt_item *,uint8_t);
static int apply_rules(struct ssx3_bolt_equipment *owner,struct ssx3_bolt_item *item,uint8_t enabled)
{
 if(enabled>1)return 1; /*58980 compares normalized sourcebyte to the rawargument. */
 struct rule_span rules=item->rules[enabled];
 for(size_t i=0;i<rules.count;i++) {
  const struct ssx3_bolt_rule *rule=&rules.first[i];
  if(!rule->target)continue;
  if(rule->condition&&!!(rule->condition->entry->attributes&0x10u)!=!!rule->condition_value)continue;
  int live=!!(rule->target->entry->attributes&0x10u),desired=!!rule->target_value;
  if(live==desired){
   if(desired)continue;
   if(!rule->target->detail)return 0;
   if(!(rule->target->detail->flags&8u))continue;
  }
  /*58FF0 compares the live restored entry ID with the original incoming
   * logical ID, then recursively resolves that live ID on the other path.
   * Save restoration can deliberately retain the older reverse table. */
  int32_t target_id=rule->target->entry->identifier;
  if(target_id==item->logical_identifier) {
   if(desired)item->entry->attributes|=0x10u;else item->entry->attributes&=(uint16_t)~0x10u;
  } else if(!select_item(owner,resolve(owner,target_id),(uint8_t)desired))return 0;
 }
 return 1;
}
static int select_item(struct ssx3_bolt_equipment *owner,struct ssx3_bolt_item *item,uint8_t enabled)
{
 if(!item||!item->detail)return 0;
 int was=!!(item->entry->attributes&0x10u);
 if(enabled) {
  item->entry->attributes|=0x10u;
  if(was)return 1;
  if(item->detail->flags&1u) {
   struct ssx3_bolt_span span=item->enabled_group;
   struct ssx3_bolt_span mode=owner->catalog->primary[(unsigned)owner->mode];
   for(size_t i=0;i<span.count;i++) {
    size_t index=span.first+i;
    struct ssx3_bolt_item *other=owner->record_items[index];
    if(!other||!other->detail)return 0;
    if(other==item)continue;
    const struct ssx3_bolt_detail *raw=&owner->catalog->details[mode.first+index];
    if(((other->entry->attributes&0x10u)||(raw->flags&8u))&&!select_item(owner,other,0))return 0;
   }
  }
  if(!apply_rules(owner,item,enabled))return 0;
 } else {
  item->entry->attributes&=(uint16_t)~0x10u;
  if(!was&&!(item->detail->flags&8u))return 1;
  /*593D1 uses the identifier as group key, rather than its metadata group. */
  struct ssx3_bolt_span span=item->disabled_group;
  for(size_t i=0;i<span.count;i++)if(!select_item(owner,owner->record_items[span.first+i],0))return 0;
  if(was&&!apply_rules(owner,item,0))return 0;
 }
 return 1;
}
static int bind_graph(struct ssx3_bolt_equipment *owner,int preserve_logical)
{
 struct ssx3_bolt_catalog *catalog=owner->catalog;
 struct ssx3_bolt_span mode=catalog->primary[(unsigned)owner->mode];
 for(size_t i=0;i<owner->count;i++) {
  struct ssx3_bolt_item *item=&owner->items[i];
  int32_t logical=preserve_logical?item->logical_identifier:owner->entries[i].identifier;
  /* Rebinding must retire all old catalog-derived pointers and spans, even
   * when this logical ID is unavailable in the replacement catalog. */
  *item=(struct ssx3_bolt_item){.entry=&owner->entries[i],.logical_identifier=logical};
  /*585A0's uncached path finds the first source record for this ID. The
   * reverse equipment table separately retains59700's final matchingindex. */
  size_t first=0;
  while(first<mode.count&&catalog->records[mode.first+first].equipment_id!=item->logical_identifier)++first;
  if(first==mode.count)continue;
  item->detail=&catalog->details[mode.first+first];
  if(!group_span(catalog,mode,item->detail->group,&item->enabled_group)||
     !group_span(catalog,mode,item->logical_identifier,&item->disabled_group))return 0;
 }
 for(size_t i=0;i<mode.count;i++) {
  owner->record_items[i]=resolve(owner,catalog->records[mode.first+i].equipment_id);
  if(!owner->record_items[i])return 0;
 }
 struct ssx3_bolt_span span=catalog->auxiliary_modes[0][(unsigned)owner->mode];
 if(span.count)memset(owner->rules,0,span.count*sizeof *owner->rules);
 for(size_t i=0;i<span.count;i++) {
  const struct ssx3_bolt_constraint *source=&catalog->constraints[span.first+i];
  struct ssx3_bolt_rule *rule=&owner->rules[i];
  if(!resolve(owner,source->trigger)||source->target==-1)continue;
  rule->target=resolve(owner,source->target);
  if(!rule->target)return 0;
  if(source->condition!=-1){rule->condition=resolve(owner,source->condition);if(!rule->condition)return 0;}
  rule->condition_value=source->condition_value;rule->target_value=source->target_value;
 }
 for(size_t i=0;i<owner->count;i++)for(unsigned state=0;state<2;state++) {
  struct ssx3_bolt_item *item=&owner->items[i];size_t first=span.count,count=0;
  for(size_t j=0;j<span.count;j++) {
   const struct ssx3_bolt_constraint *source=&catalog->constraints[span.first+j];
   if(source->trigger!=item->logical_identifier){if(source->trigger>item->logical_identifier)break;continue;}
   if(!!source->trigger_value==(int)state){if(!count)first=j;++count;}
   else if(count)break;
  }
  if(count)item->rules[state]=(struct rule_span){owner->rules+first,count};
 }
 return 1;
}
/* Prepare bindings before retiring the old catalog backing. */
enum ssx3_bolt_result ssx3_bolt_equipment_prepare_binding(
 const struct ssx3_bolt_equipment *owner,struct ssx3_bolt_catalog *catalog,
 struct ssx3_bolt_binding *binding)
{
 if(!owner||!owner->admitted||!catalog||!catalog->loaded||!binding||
    binding->items||binding->record_items||binding->rules||owner->mode<0||
    (unsigned)owner->mode>=SSX3_BOLT_MODES)return SSX3_BOLT_INVALID;
 size_t records=catalog->primary[(unsigned)owner->mode].count;
 size_t rules=catalog->auxiliary_modes[0][(unsigned)owner->mode].count;
 struct ssx3_bolt_equipment temporary=*owner;
 temporary.catalog=catalog;
 temporary.items=calloc(owner->count,sizeof *temporary.items);
 temporary.record_items=calloc(records,sizeof *temporary.record_items);
 temporary.rules=calloc(rules,sizeof *temporary.rules);
 if((owner->count&&!temporary.items)||(records&&!temporary.record_items)||
    (rules&&!temporary.rules)){
  free(temporary.items);free(temporary.record_items);free(temporary.rules);return SSX3_BOLT_NOMEM;
 }
 for(size_t i=0;i<owner->count;i++)temporary.items[i].logical_identifier=owner->items[i].logical_identifier;
 if(!bind_graph(&temporary,1)){
  free(temporary.items);free(temporary.record_items);free(temporary.rules);return SSX3_BOLT_INVALID;
 }
 binding->items=temporary.items;binding->record_items=temporary.record_items;binding->rules=temporary.rules;
 return SSX3_BOLT_OK;
}
void ssx3_bolt_equipment_discard_binding(struct ssx3_bolt_binding *binding)
{
 if(!binding)return;
 free(binding->items);free(binding->record_items);free(binding->rules);
 *binding=(struct ssx3_bolt_binding){0};
}
void ssx3_bolt_equipment_commit_binding(struct ssx3_bolt_equipment *owner,
 struct ssx3_bolt_binding *binding)
{
 free(owner->items);free(owner->record_items);free(owner->rules);
 owner->items=binding->items;owner->record_items=binding->record_items;owner->rules=binding->rules;
 for(size_t i=0;i<owner->count;i++)owner->items[i].entry=&owner->entries[i];
 *binding=(struct ssx3_bolt_binding){0};
}
static int initial_flags(struct ssx3_bolt_equipment *owner)
{
 struct ssx3_bolt_catalog *catalog=owner->catalog;
 struct ssx3_bolt_span defaults=catalog->auxiliary_modes[2][(unsigned)owner->mode];
 for(size_t i=0;i<defaults.count;i++) {
  struct ssx3_bolt_item *item=resolve(owner,catalog->auxiliary[2][defaults.first+i].identifier);
  if(!item||!select_item(owner,item,1))return 0;
 }
 for(size_t i=0;i<owner->count;i++)if(owner->entries[i].attributes&0x10u)owner->entries[i].attributes|=0x26u;
 struct ssx3_bolt_span mode=catalog->primary[(unsigned)owner->mode];int changed=0;
 for(size_t i=0;i<mode.count;i++) {
  const struct ssx3_bolt_detail *detail=&catalog->details[mode.first+i];
  struct ssx3_bolt_item *item=owner->record_items[i];
  int32_t cost=detail->cost;if(cost>0)cost*=10;
  if(!cost)item->entry->attributes|=2u;
  else if(cost==-1){item->entry->attributes|=2u;if(!select_item(owner,item,1))return 0;changed=1;}
 }
 if(changed)for(size_t i=0;i<owner->count;i++) {
  if(owner->entries[i].attributes&0x10u)owner->entries[i].attributes|=6u;
  else owner->entries[i].attributes&=(uint16_t)~4u;
 }
 return 1;
}
enum ssx3_bolt_result ssx3_bolt_equipment_open(struct ssx3_bolt_equipment *owner,
 struct ssx3_bolt_catalog *catalog,unsigned mode)
{
 if(!owner||!catalog||!catalog->loaded||mode>=SSX3_BOLT_MODES||owner->catalog||owner->reverse||owner->items||owner->rules||owner->record_items)return SSX3_BOLT_INVALID;
 struct ssx3_bolt_span span=catalog->primary[mode];
 if(span.count>0x20du)return SSX3_BOLT_INVALID;
 for(size_t i=0;i<span.count;i++) {
  int32_t id=catalog->records[span.first+i].equipment_id;
  if(id<0||(uint32_t)id>=catalog->identifier_count)return SSX3_BOLT_INVALID;
 }
 size_t rule_count=catalog->auxiliary_modes[0][mode].count;
 owner->reverse=malloc((size_t)catalog->identifier_count*sizeof *owner->reverse);
 owner->items=calloc(span.count,sizeof *owner->items);
 owner->record_items=calloc(span.count,sizeof *owner->record_items);
 owner->rules=calloc(rule_count,sizeof *owner->rules);
 if((catalog->identifier_count&&!owner->reverse)||(span.count&&(!owner->items||!owner->record_items))||(rule_count&&!owner->rules))return SSX3_BOLT_NOMEM;
 owner->catalog=catalog;++catalog->equipment_owners;
 owner->mode=(int8_t)mode;owner->reverse_count=catalog->identifier_count;owner->count=span.count;
 for(size_t i=0;i<owner->reverse_count;i++)owner->reverse[i]=-1;
 for(size_t i=0;i<0x20du;i++)owner->entries[i]=(struct ssx3_menu_asset_identifier){-1,0};
 for(size_t i=0;i<span.count;i++) {
  int16_t id=catalog->records[span.first+i].equipment_id;
  owner->entries[i].identifier=id;owner->reverse[id]=(int16_t)i;
 }
 if(!bind_graph(owner,0)||!initial_flags(owner))return SSX3_BOLT_INVALID;
 owner->admitted=1;return SSX3_BOLT_OK;
}
enum ssx3_bolt_result ssx3_bolt_equipment_reset(struct ssx3_bolt_equipment *owner,unsigned mode)
{
 if(!owner||!owner->admitted||!owner->catalog||!owner->catalog->loaded||
    mode>=SSX3_BOLT_MODES||owner->reverse_count!=owner->catalog->identifier_count)
  return SSX3_BOLT_INVALID;
 struct ssx3_bolt_catalog *catalog=owner->catalog;
 struct ssx3_bolt_span span=catalog->primary[mode];
 if(span.count>0x20du)return SSX3_BOLT_INVALID;
 for(size_t i=0;i<span.count;i++) {
  int32_t id=catalog->records[span.first+i].equipment_id;
  if(id<0||(uint32_t)id>=owner->reverse_count)return SSX3_BOLT_INVALID;
 }
 {
  size_t count=catalog->auxiliary_modes[0][mode].count;
  struct ssx3_bolt_item *items=calloc(span.count,sizeof *items);
  struct ssx3_bolt_item **records=calloc(span.count,sizeof *records);
  struct ssx3_bolt_rule *rules=calloc(count,sizeof *rules);
  if((span.count&&(!items||!records))||(count&&!rules)){
   free(items);free(records);free(rules);return SSX3_BOLT_NOMEM;
  }
  /* These are private native graph owners, with no exported borrowers.
   * Entry and reverse storage retain their actual object identity. */
  free(owner->items);free(owner->record_items);free(owner->rules);
  owner->items=items;owner->record_items=records;owner->rules=rules;
 }
 owner->admitted=0;owner->mode=(int8_t)mode;owner->count=span.count;
 for(size_t i=0;i<owner->reverse_count;i++)owner->reverse[i]=-1;
 for(size_t i=0;i<0x20du;i++)owner->entries[i]=(struct ssx3_menu_asset_identifier){-1,0};
 for(size_t i=0;i<span.count;i++) {
  int16_t id=catalog->records[span.first+i].equipment_id;
  owner->entries[i].identifier=id;owner->reverse[id]=(int16_t)i;
 }
 if(!bind_graph(owner,0)||!initial_flags(owner))return SSX3_BOLT_INVALID;
 owner->admitted=1;return SSX3_BOLT_OK;
}
enum ssx3_bolt_result ssx3_bolt_equipment_copy(struct ssx3_bolt_equipment *destination,
 const struct ssx3_bolt_equipment *source)
{
 if(!destination||!source||!destination->admitted||!source->admitted||
    destination->catalog!=source->catalog||destination->reverse_count!=source->reverse_count||
    source->mode<0||(unsigned)source->mode>=SSX3_BOLT_MODES||source->count>0x20du)
  return SSX3_BOLT_INVALID;
 for(size_t i=0;i<0x20du;i++) {
  int32_t id=source->entries[i].identifier;
  if((id>=0&&(uint32_t)id>=source->reverse_count)||
     (i<source->count&&id<0)||(i>=source->count&&id>=0))return SSX3_BOLT_INVALID;
 }
 size_t count=source->count;
 size_t rule_count=source->catalog->auxiliary_modes[0][(unsigned)source->mode].count;
 {
  struct ssx3_bolt_item *items=calloc(count,sizeof *items);
  size_t record_count=source->catalog->primary[(unsigned)source->mode].count;
  struct ssx3_bolt_item **records=calloc(record_count,sizeof *records);
  struct ssx3_bolt_rule *rules=calloc(rule_count,sizeof *rules);
  if((count&&!items)||(record_count&&!records)||(rule_count&&!rules)){
   free(items);free(records);free(rules);return SSX3_BOLT_NOMEM;
  }
  free(destination->items);free(destination->record_items);free(destination->rules);
  destination->items=items;destination->record_items=records;destination->rules=rules;
 }
 destination->admitted=0;destination->mode=source->mode;destination->count=count;
 if(destination!=source)memcpy(destination->entries,source->entries,sizeof destination->entries);
 for(size_t i=0;i<destination->reverse_count;i++)destination->reverse[i]=-1;
 /*The source rebuild traverses all525 entries, with final duplicate wins. */
 for(size_t i=0;i<0x20du;i++) {
  int32_t id=destination->entries[i].identifier;
  if(id>=0)destination->reverse[id]=(int16_t)i;
 }
 if(!bind_graph(destination,0))return SSX3_BOLT_INVALID;
 destination->admitted=1;return SSX3_BOLT_OK;
}
enum ssx3_bolt_result ssx3_bolt_equipment_restore_entries(struct ssx3_bolt_equipment *owner,
 const struct ssx3_menu_asset_identifier *entries,size_t count)
{
 if(!owner||!owner->admitted||!entries||count!=0x20du)return SSX3_BOLT_INVALID;
 /*Admit the saved logical references once. The source's tail has no live
  * entries; broader malformed/foreign save layouts remain unadmitted. */
 unsigned char seen[0x20d]={0};
 for(size_t i=0;i<count;i++) {
  int32_t id=entries[i].identifier;
  if(i<owner->count){
   if(!resolve(owner,id))return SSX3_BOLT_INVALID;
   size_t index=(size_t)owner->reverse[id];
   if(seen[index])return SSX3_BOLT_INVALID;seen[index]=1;
  }
  else if(id>=0)return SSX3_BOLT_INVALID;
 }
 /*4FA restores the actual fields without59700/4B2D0's reverse rebuild.
  * The existing logical-ID graph remains bound to its existing entries. */
 if(entries!=owner->entries)memcpy(owner->entries,entries,sizeof owner->entries);
 return SSX3_BOLT_OK;
}
void ssx3_bolt_equipment_close(struct ssx3_bolt_equipment *owner)
{
 if(!owner)return;
 free(owner->reverse);free(owner->items);free(owner->record_items);free(owner->rules);
 if(owner->catalog)--owner->catalog->equipment_owners;
 *owner=(struct ssx3_bolt_equipment){0};
}
enum ssx3_bolt_result ssx3_bolt_equipment_set(struct ssx3_bolt_equipment *owner,int32_t identifier,uint8_t enabled)
{
 if(!owner||!owner->catalog||!owner->admitted)return SSX3_BOLT_INVALID;
 struct ssx3_bolt_item *item=resolve(owner,identifier);
 if(!item)return SSX3_BOLT_INVALID;
 return select_item(owner,item,enabled)?SSX3_BOLT_OK:SSX3_BOLT_INVALID;
}
enum ssx3_bolt_result ssx3_bolt_equipment_reapply_rules(struct ssx3_bolt_equipment *owner,int32_t identifier,uint8_t enabled)
{
 if(!owner||!owner->catalog||!owner->admitted)return SSX3_BOLT_INVALID;
 struct ssx3_bolt_item *item=resolve(owner,identifier);if(!item)return SSX3_BOLT_INVALID;
 return item->detail&&apply_rules(owner,item,enabled)?SSX3_BOLT_OK:SSX3_BOLT_INVALID;
}
void ssx3_bolt_equipment_restore_active(struct ssx3_bolt_equipment *owner)
{
 for(size_t i=0;i<owner->count;i++) {
  uint16_t flags=owner->entries[i].attributes;
  owner->entries[i].attributes=(uint16_t)((flags&~0x10u)|((flags&4u)?0x10u:0));
 }
}
struct ssx3_particle_equipment ssx3_bolt_equipment_view(const struct ssx3_bolt_equipment *owner)
{if(!owner||!owner->admitted)return (struct ssx3_particle_equipment){0};
 return (struct ssx3_particle_equipment){owner->reverse,owner->reverse_count,owner->entries,owner->count};}

/* 4D6E0, shared by actual menu and Player asset producers. */
int ssx3_bolt_equipment_texture_path(const struct ssx3_bolt_equipment *equipment,
 const struct ssx3_bolt_catalog *catalog,unsigned mode,size_t record,char out[256])
{
 const struct ssx3_bolt_detail *detail=&catalog->details[record];
 const char *path=detail->names[6];
 if(detail->texture_match==-1||!path){out[0]=0;return 0;}
 size_t n=strlen(path);if(n>=256)return -1;memcpy(out,path,n+1);
 char *first=strchr(out,'$');if(!first)return 1;
 size_t cursor=(size_t)(first-out);
 struct ssx3_bolt_span span=catalog->primary[mode];
 if(span.first>catalog->record_count||span.count>catalog->record_count-span.first)return -1;
 for(size_t i=span.first;i<span.first+span.count;i++) {
  const struct ssx3_bolt_detail *candidate=&catalog->details[i];
  int16_t id=catalog->records[i].equipment_id;
  if(candidate->texture_match!=detail->texture_match||!candidate->names[6]||
     id==catalog->records[record].equipment_id||id<0||(size_t)id>=equipment->reverse_count)continue;
  int16_t position=equipment->reverse[id];
  if(position<0||(size_t)position>=equipment->count||!(equipment->entries[position].attributes&0x10))continue;
  const char *from=candidate->names[6];
  uintptr_t base=(uintptr_t)catalog->strings,ptr=(uintptr_t)from;
  if(ptr<base||ptr-base>catalog->string_bytes)return -1;
  size_t available=catalog->string_bytes-(size_t)(ptr-base);
  for(size_t p=cursor;out[p]&&out[p]!='.';p++) {
   if(p>=available)return -1;
   if(from[p]!='$'&&out[p]=='$')out[p]=from[p];
  }
  while(out[cursor]&&out[cursor]!='$'&&out[cursor]!='.')cursor++;
  if(out[cursor]!='$')break;
 }
 return 1;
}

