#include "platform/common/install.h"
#include "services/saves/game_save_restore.h"
#include "services/modes/game_mode_selection.h"
#include "services/modes/mode_notice.h"
#include <errno.h>
#include <string.h>

static uint16_t u16(const unsigned char *p)
{return (uint16_t)((uint16_t)p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int32_t i32(const unsigned char *p)
{uint32_t bits=u32(p);int32_t result;memcpy(&result,&bits,sizeof result);return result;}
/* 17B0F0: reflected polynomial A001, seed FBEA. The source compares the
 * 16-bit result to the entire serialized 32-bit word. */
uint16_t ssx3_game_save_checksum(const void *bytes,size_t length)
{
 const unsigned char *p=bytes;uint16_t crc=0xfbea;
 for(size_t i=0;i<length;i++){
  crc^=p[i];for(unsigned bit=0;bit<8;bit++)crc=(uint16_t)((crc>>1)^((crc&1u)?0xa001u:0));
 }
 return crc;
}
static int valid_crc(const unsigned char *p,size_t bytes)
{return (uint32_t)ssx3_game_save_checksum(p,bytes-4)==u32(p+bytes-4);}

/* 54C00: preserve the live viewport selection bits while restoring the
 * remaining settings, scores, and six selection fields. The caller still
 * performs the real E1E70/E1F10 locale and renderer refresh in source order. */
int ssx3_game_save_restore_settings(struct ssx3_game_configuration *configuration,
 struct ssx3_game_score_entry scores[26][5],struct ssx3_character_process *characters,
 struct ssx3_game_services_data *data,const void *raw,size_t bytes,int *accepted,int *error)
{
 if(!error||!accepted)return 0;*error=0;*accepted=0;
 if(!configuration||!scores||!characters||!data||!raw||bytes!=SSX3_GAME_SAVE_SETTINGS_BYTES){*error=EINVAL;return 0;}
 const unsigned char *p=raw;if(!valid_crc(p,bytes))return 1;
 uint32_t preserved=configuration->current.flags&UINT32_C(0x00300000);
 configuration->current.flags=ssx3_host_language_flags((u32(p)&~UINT32_C(0x00300000))|preserved,1);
 configuration->current.values=u32(p+4);
 ssx3_game_configuration_store(configuration);p+=8;
 for(unsigned group=0;group<26;group++)for(unsigned rank=0;rank<5;rank++,p+=20){
  scores[group][rank].score=i32(p);scores[group][rank].character=i32(p+4);
  memcpy(scores[group][rank].name,p+8,12);
 }
 ssx3_game_result_transfer_initialize(&data->results);
 for(unsigned i=0;i<6;i++){
  uint32_t v=u32(p+4*i);
  characters->selections[i].flags=(characters->selections[i].flags&~2u)|((v<<1)&2u);
  characters->selections[i].values[0]=(uint8_t)(v>>1);
 }
 memcpy(data->current_selections,characters->selections,sizeof data->current_selections);
 *accepted=1;return 1;
}

static void equipment_entries(const unsigned char *p,struct ssx3_menu_asset_identifier entries[0x20d])
{
 for(unsigned i=0;i<0x20d;i++){
  uint16_t id=u16(p+0x290+4*i);memcpy(&entries[i].identifier,&id,sizeof id);
  entries[i].attributes=u16(p+0x292+4*i);
 }
}
static void mode_values(struct ssx3_character_settings *s,const unsigned char *p)
{
 s->enabled=p[0];
 for(unsigned i=0;i<23;i++){
  const unsigned char *v=p+4+12*i;s->records[i].enabled=v[0];
  s->records[i].value[0]=u32(v+4);s->records[i].value[1]=u32(v+8);
 }
 for(unsigned i=0;i<88;i++)s->descriptors[i]=u32(p+0x118+4*i);
 s->selection_flags=u32(p+0x278);s->return_station=u32(p+0x27c);
 s->current[0]=u16(p+0x280);s->previous[0]=u16(p+0x282);
 s->current[1]=u16(p+0x284);s->previous[1]=u16(p+0x286);
 for(unsigned i=0;i<3;i++)s->progress[i]=u32(p+0xac4+4*i);
 for(unsigned i=0;i<26;i++){
  const unsigned char *v=p+0xad0+8*i;s->scores[i].state=v[0];
  memcpy(&s->scores[i].selection,v+1,1);s->scores[i].flags=u16(v+2);s->scores[i].value=u32(v+4);
 }
 for(unsigned i=0;i<6;i++)s->counters[i]=u32(p+0xba0+4*i);
 for(unsigned i=0;i<2;i++)s->secondary_counters[i]=u32(p+0xbb8+4*i);
 for(unsigned i=0;i<10;i++){
  const unsigned char *v=p+0xbc1+3*i;s->mode_slots[i]=(struct ssx3_character_mode_slot){v[0],v[1],v[2]};
 }
 memcpy(s->values,p+0xbdf,7);
 for(unsigned i=0;i<85;i++){
  const unsigned char *v=p+0xbe6+6*i;
  s->options[i]=(struct ssx3_character_option){v[0],v[1],u16(v+2),u16(v+4)};
 }
 for(unsigned i=0;i<21;i++)s->results[i]=u32(p+0xde4+4*i);
 for(unsigned i=0;i<SSX3_INBOX_CAPACITY;i++){
  s->challenges[i].value=u32(p+0xe38+8*i);s->challenges[i].retained=u32(p+0xe3c+8*i);
 }
 s->challenge_flags=u32(p+0xf00);s->result_enabled=p[0xf04];
 /* A valid checksum does not guarantee a valid inbox. Only inspect
  * occupied slots, preserving the opaque data in unused records. */
 if(s->result_enabled>SSX3_INBOX_CAPACITY)s->result_enabled=SSX3_INBOX_CAPACITY;
 for(unsigned i=s->result_enabled;i>0;i--)
  if(s->challenges[i-1].value>=256)ssx3_mode_notice_remove_at(s,i-1);
 for(unsigned i=0;i<8;i++)s->result_flags[i]=u32(p+0xf08+4*i);
 s->summary=u32(p+0xf28);s->retained_summary=u32(p+0xf2c);
 for(unsigned i=0;i<20;i++)s->detail[i]=u32(p+0xf30+4*i);
 s->detail_count=u32(p+0xf80);
}

static int state_mode_admit(struct ssx3_character_settings *s,const unsigned char *p)
{
 struct ssx3_bolt_equipment *owner=&s->equipment;
 if(!owner->admitted||u32(p+0x28c)!=owner->count||p[0xbc0]!=(uint8_t)owner->mode)return 0;
 struct ssx3_menu_asset_identifier entries[0x20d];equipment_entries(p,entries);
 struct ssx3_bolt_equipment check=*owner;
 return ssx3_bolt_equipment_restore_entries(&check,entries,0x20d)==SSX3_BOLT_OK;
}
static int state_mode_restore(struct ssx3_character_settings *s,const unsigned char *p)
{
 struct ssx3_menu_asset_identifier entries[0x20d];equipment_entries(p,entries);
 if(ssx3_bolt_equipment_restore_entries(&s->equipment,entries,0x20d)!=SSX3_BOLT_OK)return 0;
 mode_values(s,p);return 1;
}

/* 763E0/4AC60: the leading BB90 bytes of kind 1 are committed on their
 * own CRC, before the remaining stream has necessarily finished. */
int ssx3_game_save_restore_state(struct ssx3_character_process *characters,
 struct ssx3_game_services_data *data,struct ssx3_frontend_rules *rules,const void *raw,size_t bytes,
 int *accepted,int *error)
{
 if(!error||!accepted)return 0;*error=0;*accepted=0;
 if(!characters||!data||!rules||!raw||bytes!=SSX3_GAME_SAVE_STATE_BYTES){*error=EINVAL;return 0;}
 const unsigned char *p=raw;if(!valid_crc(p,bytes))return 1;
 if(!data->mode_selection){*error=EINVAL;return 0;}
 const unsigned char *selection=p+0x4c;
 int first=(int8_t)selection[0x14],second=(int8_t)selection[0x34];
 if(first<0||first>=10||second>=10){*error=ENOTSUP;return 0;}
 const unsigned char *mode=selection+0xc0;
 if(!state_mode_admit(&characters->profiles[0][first],mode)){*error=ENOTSUP;return 0;}
 mode+=0xf88;
 if(second>=0){if(!state_mode_admit(&characters->profiles[1][second],mode)){*error=ENOTSUP;return 0;}mode+=0xf88;}
 for(unsigned i=0;i<10;i++,mode+=0xf88)
  if(!state_mode_admit(&characters->profiles[2][i],mode)){*error=ENOTSUP;return 0;}
 for(unsigned i=0;i<19;i++)characters->active_selections[i]=u32(p+4*i);
 ssx3_game_mode_selection_capture(data->mode_selection,characters);
 for(unsigned i=0;i<6;i++){
  const unsigned char *v=selection+32*i;struct ssx3_character_selection *s=&characters->selections[i];
  memcpy(s->name,v,12);s->identity=i32(v+12);s->flags=u32(v+16);
  memcpy(&s->character,v+20,1);memcpy(&s->variant,v+21,1);memcpy(s->values,v+22,10);
 }
 memcpy(data->current_selections,characters->selections,sizeof data->current_selections);
 mode=selection+0xc0;
 if(!state_mode_restore(&characters->profiles[0][first],mode)){*error=EIO;return 0;}mode+=0xf88;
 if(second>=0){if(!state_mode_restore(&characters->profiles[1][second],mode)){*error=EIO;return 0;}mode+=0xf88;}
 for(unsigned i=0;i<10;i++,mode+=0xf88)
  if(!state_mode_restore(&characters->profiles[2][i],mode)){*error=EIO;return 0;}
 for(unsigned i=0;i<2;i++){rules->player[i].flags=u32(mode+12*i);
  rules->player[i].word4=u32(mode+12*i+4);rules->player[i].word8=u32(mode+12*i+8);}
 rules->flags=u32(mode+24);rules->value=u32(mode+28);
 ssx3_game_services_options_construct(data,characters);
 ssx3_game_result_transfer_initialize(&data->results);
 ssx3_game_services_values_construct(data,characters);
 *accepted=1;return 1;
}

/* 54D90: CRC first, then the actual profile and all ten modes. The native
 * equipment owner keeps its existing reverse allocation; source +288 is a
 * serialized address and is never treated as a native pointer. */
int ssx3_game_save_restore_profile(struct ssx3_character_process *characters,
 struct ssx3_game_services_data *data,unsigned profile,const void *raw,size_t bytes,
 int *accepted,int *error)
{
 if(!error||!accepted)return 0;*error=0;*accepted=0;
 if(!characters||!data||profile>=3||!raw||bytes!=SSX3_GAME_SAVE_PROFILE_BYTES){*error=EINVAL;return 0;}
 const unsigned char *p=raw;if(!valid_crc(p,bytes))return 1;
 struct ssx3_menu_asset_identifier entries[0x20d];
 /* Admission is checked for all ten before the first live mutation. */
 for(unsigned mode=0;mode<10;mode++){
  const unsigned char *v=p+12+(size_t)mode*0xf88;
  struct ssx3_bolt_equipment *owner=&characters->profiles[profile][mode].equipment;
  if(!owner->admitted||u32(v+0x28c)!=owner->count||v[0xbc0]!=(uint8_t)owner->mode){*error=ENOTSUP;return 0;}
  equipment_entries(v,entries);struct ssx3_bolt_equipment check=*owner;
  if(ssx3_bolt_equipment_restore_entries(&check,entries,0x20d)!=SSX3_BOLT_OK){*error=ENOTSUP;return 0;}
 }
 unsigned copying=1;for(unsigned i=0;i<12;i++){
  unsigned char c=copying?p[i]:0;characters->selections[profile].name[i]=(char)c;if(!c)copying=0;
 }
 for(unsigned mode=0;mode<10;mode++){
  const unsigned char *v=p+12+(size_t)mode*0xf88;
  struct ssx3_character_settings *s=&characters->profiles[profile][mode];
  equipment_entries(v,entries);
  if(ssx3_bolt_equipment_restore_entries(&s->equipment,entries,0x20d)!=SSX3_BOLT_OK){*error=EIO;return 0;}
  mode_values(s,v);
 }
 memcpy(&characters->selections[profile].character,p+12+0x9b50,1);
 memcpy(data->current_selections,characters->selections,sizeof data->current_selections);
 ssx3_game_services_values_construct(data,characters);
 ssx3_game_services_options_construct(data,characters);
 for(unsigned mode=0;mode<10;mode++)ssx3_bolt_equipment_restore_active(&characters->profiles[profile][mode].equipment);
 *accepted=1;return 1;
}
