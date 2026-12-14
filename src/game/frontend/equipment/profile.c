#include "frontend/equipment/profile.h"
#include <errno.h>
#include <string.h>
int ssx3_native_equipment_profile_commit(struct ssx3_bolt_equipment *equipment)
{
 if(!equipment||!equipment->admitted||equipment->count>0x20du)return EINVAL;
 for(size_t i=0;i<equipment->count;i++){
  uint16_t *flags=&equipment->entries[i].attributes;
  if(*flags&0x10u)*flags|=4u;else *flags&=(uint16_t)~4u;
 }
 return 0;
}
int ssx3_native_equipment_profile_points(const struct ssx3_bolt_equipment *equipment,int32_t *out)
{
 if(!equipment||!out||!equipment->admitted||!equipment->catalog||equipment->mode<0||equipment->mode>=SSX3_BOLT_MODES)return EINVAL;
 const struct ssx3_bolt_catalog *catalog=equipment->catalog;struct ssx3_bolt_span span=catalog->primary[(unsigned)equipment->mode];
 if(span.first>catalog->record_count||span.count>catalog->record_count-span.first)return EINVAL;
 uint32_t total=0;
 for(size_t i=0;i<span.count;i++){
  size_t index=span.first+i;int32_t id=catalog->records[index].equipment_id;
  if(id<0||(size_t)id>=equipment->reverse_count)return EINVAL;
  int16_t entry=equipment->reverse[id];if(entry<0||(size_t)entry>=equipment->count)return EINVAL;
  if(equipment->entries[entry].attributes&0x10u)total+=(uint32_t)(int32_t)catalog->details[index].equipment_points;
 }
 memcpy(out,&total,sizeof total);return 0;
}
int32_t ssx3_native_equipment_record_price(const struct ssx3_bolt_detail *detail)
{int32_t value=detail->cost;return value>0?value*10:value;}

#include "frontend/equipment/catalog.h"
/* 59450: for each authored default group, ensure a live member with the
 * source-required 0x10 record flag; otherwise select that group's default. */
static int settle_defaults(struct ssx3_bolt_equipment *equipment)
{
 const struct ssx3_bolt_catalog *catalog=equipment->catalog;unsigned mode=(unsigned)equipment->mode;
 struct ssx3_bolt_span defaults=catalog->auxiliary_modes[2][mode];
 if(defaults.first>catalog->auxiliary_count[2]||defaults.count>catalog->auxiliary_count[2]-defaults.first||
    (defaults.count&&!catalog->auxiliary[2]))return EINVAL;
 for(size_t i=0;i<defaults.count;i++){
  const struct ssx3_bolt_auxiliary *rule=&catalog->auxiliary[2][defaults.first+i];
  size_t indices[0x20d],count=0;int error=ssx3_native_equipment_catalog_group(catalog,mode,rule->relation,-1,1,indices,0x20d,&count);
  if(error)return error;int present=0;
  for(size_t j=0;j<count;j++){
   size_t index=indices[j];int32_t id=catalog->records[index].equipment_id;
   if(id<0||(size_t)id>=equipment->reverse_count)return EINVAL;
   int16_t slot=equipment->reverse[id];if(slot<0||(size_t)slot>=equipment->count)return EINVAL;
   if((equipment->entries[slot].attributes&0x10u)&&(catalog->details[index].flags&0x10u)){present=1;break;}
  }
  if(!present&&ssx3_bolt_equipment_set(equipment,rule->identifier,1)!=SSX3_BOLT_OK)return EINVAL;
 }
 return 0;
}
int ssx3_native_equipment_profile_select(struct ssx3_bolt_equipment *equipment,int32_t identifier,int enabled,int *accepted)
{
 if(!accepted)return EINVAL;*accepted=0;
 if(!equipment||!equipment->admitted||!equipment->catalog||equipment->count>0x20du||
    equipment->mode<0||equipment->mode>=SSX3_BOLT_MODES)return EINVAL;
 struct ssx3_menu_asset_identifier saved[0x20d];memcpy(saved,equipment->entries,sizeof saved);
 if(ssx3_bolt_equipment_set(equipment,identifier,(uint8_t)!!enabled)!=SSX3_BOLT_OK){
  memcpy(equipment->entries,saved,sizeof saved);return EINVAL;
 }
 /* 4D312 writes the requested live bit again after 59290's rules. */
 if(identifier<0||(size_t)identifier>=equipment->reverse_count){memcpy(equipment->entries,saved,sizeof saved);return EINVAL;}
 int16_t selected=equipment->reverse[identifier];
 if(selected<0||(size_t)selected>=equipment->count){memcpy(equipment->entries,saved,sizeof saved);return EINVAL;}
 if(enabled)equipment->entries[selected].attributes|=0x10u;
 else equipment->entries[selected].attributes&=(uint16_t)~0x10u;
 int error=settle_defaults(equipment),changed=0;
 const struct ssx3_bolt_catalog *catalog=equipment->catalog;struct ssx3_bolt_span span=catalog->primary[(unsigned)equipment->mode];
 if(!error&&(span.first>catalog->record_count||span.count>catalog->record_count-span.first))error=EINVAL;
 for(size_t i=0;!error&&i<span.count;i++){
  size_t index=span.first+i;if(!(catalog->details[index].flags&0x1000u))continue;
  int32_t id=catalog->records[index].equipment_id;
  if(id<0||(size_t)id>=equipment->reverse_count){error=EINVAL;break;}
  int16_t slot=equipment->reverse[id];if(slot<0||(size_t)slot>=equipment->count){error=EINVAL;break;}
  if(equipment->entries[slot].attributes&0x10u){changed=1;
   if(ssx3_bolt_equipment_reapply_rules(equipment,id,1)!=SSX3_BOLT_OK)error=EINVAL;}
 }
 if(!error&&changed)error=settle_defaults(equipment);
 if(error){memcpy(equipment->entries,saved,sizeof saved);return error;}
 *accepted=1;return 0;
}

/* 4D5C0: entries whose converted signed cost equals -identifier belong to
 * the same purchase. Validate all actual reverse slots before changing the
 * owned profile, so a native admission error cannot leave a partial debit. */
int ssx3_native_equipment_profile_purchase(struct ssx3_bolt_equipment *equipment,
 int32_t identifier,uint32_t *credit,int debit,int32_t *remaining)
{
 if(!equipment||!equipment->admitted||!equipment->catalog||!credit||!remaining||
    equipment->mode<0||equipment->mode>=SSX3_BOLT_MODES||identifier<0||
    (size_t)identifier>=equipment->reverse_count)return EINVAL;
 const struct ssx3_bolt_catalog *catalog=equipment->catalog;
 struct ssx3_bolt_span span=catalog->primary[(unsigned)equipment->mode];
 if(span.first>catalog->record_count||span.count>catalog->record_count-span.first)return EINVAL;
 int16_t requested=equipment->reverse[identifier];
 if(requested<0||(size_t)requested>=equipment->count)return EINVAL;
 const struct ssx3_bolt_detail *selected=NULL;
 for(size_t i=0;i<span.count;i++){
  size_t n=span.first+i;int32_t id=catalog->records[n].equipment_id;
  if(id==identifier)selected=&catalog->details[n];
  if(ssx3_native_equipment_record_price(&catalog->details[n])==-identifier &&
     (id<0||(size_t)id>=equipment->reverse_count||equipment->reverse[id]<0||
      (size_t)equipment->reverse[id]>=equipment->count))return EINVAL;
 }
 if(!selected)return EINVAL;
 equipment->entries[requested].attributes|=2u;
 for(size_t i=0;i<span.count;i++){
  size_t n=span.first+i;
  if(ssx3_native_equipment_record_price(&catalog->details[n])==-identifier)
   equipment->entries[equipment->reverse[catalog->records[n].equipment_id]].attributes|=2u;
 }
 if(debit)*credit-=(uint32_t)ssx3_native_equipment_record_price(selected);
 memcpy(remaining,credit,sizeof *remaining);return 0;
}

int ssx3_native_equipment_profile_toggle(struct ssx3_bolt_equipment *equipment,int32_t identifier,int *accepted)
{
 if(!equipment||!accepted||!equipment->admitted||identifier<0||
    (size_t)identifier>=equipment->reverse_count)return EINVAL;
 int16_t slot=equipment->reverse[identifier];
 if(slot<0||(size_t)slot>=equipment->count)return EINVAL;
 int error=ssx3_native_equipment_profile_select(equipment,identifier,
  !(equipment->entries[slot].attributes&4u),accepted);
 if(error||!*accepted)return error;
 return ssx3_native_equipment_profile_commit(equipment);
}

int ssx3_native_equipment_profile_preview(struct ssx3_bolt_equipment *equipment,
 int32_t identifier,int32_t *delta,int *accepted)
{
 if(!equipment||!delta||!accepted||!equipment->admitted||identifier<0||
    (size_t)identifier>=equipment->reverse_count||equipment->count>0x20du)return EINVAL;
 int16_t slot=equipment->reverse[identifier];
 if(slot<0||(size_t)slot>=equipment->count)return EINVAL;
 struct ssx3_menu_asset_identifier saved[0x20d];memcpy(saved,equipment->entries,sizeof saved);
 int32_t before=0,after=0;int error=ssx3_native_equipment_profile_points(equipment,&before);
 if(!error)error=ssx3_native_equipment_profile_select(equipment,identifier,
  !(equipment->entries[slot].attributes&4u),accepted);
 if(!error&&*accepted)error=ssx3_native_equipment_profile_points(equipment,&after);
 memcpy(equipment->entries,saved,sizeof saved);
 if(error)return error;
 if(*accepted){uint32_t value=(uint32_t)after-(uint32_t)before;memcpy(delta,&value,sizeof value);}
 return 0;
}
