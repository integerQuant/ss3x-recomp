#include "frontend/riders/character_settings.h"
#include <string.h>

int ssx3_character_record_set_bit(struct ssx3_character_record *record,unsigned bit)
{
 if(!record||bit>=64)return 0;
 record->value[bit/32]|=UINT32_C(1)<<(bit&31);
 /* 4EF70 recounts both 32-bit words even for a repeated pickup. */
 uint8_t count=0;
 for(unsigned i=0;i<64;i++)count+=(uint8_t)((record->value[i/32]>>(i&31))&1u);
 record->enabled=count;return 1;
}

int ssx3_character_record_test_bit(const struct ssx3_character_record *record,unsigned bit,int *set)
{
 if(!record||!set||bit>=64)return 0;
 *set=(record->value[bit/32]&(UINT32_C(1)<<(bit&31)))!=0;return 1;
}

void ssx3_character_mode_slots_initialize(struct ssx3_character_settings *s,
 const struct ssx3_character_defaults *d,unsigned mode)
{
 const struct ssx3_character_mode_defaults *active=&d->modes[mode];
 for(unsigned i=0;i<10;i++) {
  struct ssx3_character_mode_slot slot={1,0,0};
  if((int32_t)i==active->first_slot)slot.kind=0;
  else if((int32_t)i==active->second_slot){slot.kind=3;slot.selection=2;}
  s->mode_slots[i]=slot;
 }
}

enum ssx3_bolt_result ssx3_character_settings_reset(
 struct ssx3_character_settings *s,const struct ssx3_character_defaults *d,
 const uint8_t mode_values[7],unsigned mode,int reset_equipment)
{
 if(!s||!d||!mode_values||mode>=10||!s->equipment.admitted)return SSX3_BOLT_INVALID;
 if(reset_equipment) {
  enum ssx3_bolt_result result=ssx3_bolt_equipment_reset(&s->equipment,mode);
  if(result!=SSX3_BOLT_OK)return result;
 }
 if(s->equipment.mode<0||s->equipment.mode>=10)return SSX3_BOLT_INVALID;
 s->current[0]=s->current[1]=1;
 s->previous[0]=s->previous[1]=0;
 s->enabled=1;
 s->selection_flags=(s->selection_flags&UINT32_C(0xffffffc0))|UINT32_C(0xfffc0);
 s->progress[2]=0;
 memset(s->counters,0,sizeof s->counters);
 for(unsigned i=0;i<26;i++)s->scores[i]=(struct ssx3_character_score){0,-1,0,0};
 for(unsigned i=0;i<23;i++) {
  s->records[i].enabled=0;
  s->records[i].value[0]=s->records[i].value[1]=0;
 }
 for(unsigned i=0;i<88;i++) {
  uint32_t flags=(s->descriptors[i]&UINT32_C(0xfffffff2))|
   (d->descriptors[i].default_enabled&1u)|2u;
  s->descriptors[i]=(flags&~UINT32_C(0x10))|
   ((uint32_t)(d->descriptors[i].default_marked&1u)<<4);
 }
 memcpy(s->values,mode_values,sizeof s->values);
 s->progress[0]=s->progress[1]=0;
 ssx3_character_mode_slots_initialize(s,d,(unsigned)s->equipment.mode);
 ssx3_character_options_initialize(s->options,&d->options,(unsigned)s->equipment.mode);
 memset(s->secondary_counters,0,sizeof s->secondary_counters);
 memset(s->results,0,sizeof s->results);
 s->result_enabled=0;
 for(unsigned i=0;i<25;i++)s->challenges[i].value=0;
 s->challenge_flags&=UINT32_C(0xfe000000);
 s->result_flags[0]=0;
 s->result_flags[1]&=UINT32_C(0xe0000000);
 s->summary=0;
 memset(s->detail,0,sizeof s->detail);
 s->detail_count=0;
 s->return_station=SSX3_GREEN_STATION;
 return SSX3_BOLT_OK;
}

void ssx3_character_settings_close(struct ssx3_character_settings *s)
{
 if(s)ssx3_bolt_equipment_close(&s->equipment);
}

void ssx3_character_equipment_restore_defaults(struct ssx3_character_settings *s)
{
 for(size_t i=0;i<s->equipment.count;i++) {
  uint16_t *flags=&s->equipment.entries[i].attributes;
  if(*flags&0x20u)*flags|=0x16u;else *flags&=(uint16_t)~0x14u;
 }
}
