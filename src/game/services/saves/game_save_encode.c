#include "services/saves/game_save_encode.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static void put16(unsigned char *p,uint16_t value)
{p[0]=(unsigned char)value;p[1]=(unsigned char)(value>>8);}
static void put32(unsigned char *p,uint32_t value)
{put16(p,(uint16_t)value);put16(p+2,(uint16_t)(value>>16));}
static unsigned char *new_snapshot(struct ssx3_game_services_data *data,size_t bytes,int *error)
{
 ssx3_game_services_data_snapshot_close(data);
 struct ssx3_game_save_snapshot *snapshot=malloc(sizeof *snapshot+bytes);
 if(!snapshot){*error=ENOMEM;return NULL;}
 snapshot->size=bytes;data->save_snapshot=snapshot;
 /* Original stack/padding bits and its serialized reverse-table address are
  * not game values. No native address is truncated into the file format. */
 memset(snapshot->bytes,0,bytes);return snapshot->bytes;
}
static void finish_snapshot(unsigned char *p,size_t bytes,const void **out,size_t *length)
{put32(p+bytes-4,ssx3_game_save_checksum(p,bytes-4));*out=p;*length=bytes;}

int ssx3_game_save_encode_settings(const struct ssx3_game_configuration *configuration,
 const struct ssx3_game_score_entry scores[26][5],const struct ssx3_character_process *characters,
 struct ssx3_game_services_data *data,const void **out,size_t *length,int *error)
{
 if(!error||!out||!length)return 0;*error=0;*out=NULL;*length=0;
 if(!configuration||!scores||!characters||!data){*error=EINVAL;return 0;}
 unsigned char *base=new_snapshot(data,SSX3_GAME_SAVE_SETTINGS_BYTES,error);if(!base)return 0;
 put32(base,configuration->current.flags);put32(base+4,configuration->current.values);
 unsigned char *p=base+8;
 for(unsigned group=0;group<26;group++)for(unsigned rank=0;rank<5;rank++,p+=20){
  put32(p,(uint32_t)scores[group][rank].score);put32(p+4,(uint32_t)scores[group][rank].character);
  memcpy(p+8,scores[group][rank].name,12);
 }
 /*54F70 replaces exactly the meaningful low9 bits of six stack words.
  *54C00 consumes only these bits; unused original stack bits remain absent. */
 for(unsigned i=0;i<6;i++)put32(p+4*i,
  ((characters->selections[i].flags>>1)&1u)|((uint32_t)characters->selections[i].values[0]<<1));
 finish_snapshot(base,SSX3_GAME_SAVE_SETTINGS_BYTES,out,length);return 1;
}

static int mode_admitted(const struct ssx3_character_settings *s)
{return s->equipment.admitted&&s->equipment.count<=0x20du;}
static void encode_mode(unsigned char *p,const struct ssx3_character_settings *s)
{
 p[0]=s->enabled;
 for(unsigned i=0;i<23;i++){
  unsigned char *v=p+4+12*i;v[0]=s->records[i].enabled;
  put32(v+4,s->records[i].value[0]);put32(v+8,s->records[i].value[1]);
 }
 for(unsigned i=0;i<88;i++)put32(p+0x118+4*i,s->descriptors[i]);
 put32(p+0x278,s->selection_flags);put32(p+0x27c,s->return_station);
 put16(p+0x280,s->current[0]);put16(p+0x282,s->previous[0]);
 put16(p+0x284,s->current[1]);put16(p+0x286,s->previous[1]);
 /*+288 was a serialized Xbox allocation identity. Both original54D90 and
  * the native load boundary retain the destination's real reverse owner. */
 put32(p+0x288,0);put32(p+0x28c,(uint32_t)s->equipment.count);
 for(unsigned i=0;i<0x20d;i++){
  put16(p+0x290+4*i,(uint16_t)s->equipment.entries[i].identifier);
  put16(p+0x292+4*i,s->equipment.entries[i].attributes);
 }
 for(unsigned i=0;i<3;i++)put32(p+0xac4+4*i,s->progress[i]);
 for(unsigned i=0;i<26;i++){
  unsigned char *v=p+0xad0+8*i;v[0]=s->scores[i].state;
  memcpy(v+1,&s->scores[i].selection,1);put16(v+2,s->scores[i].flags);put32(v+4,s->scores[i].value);
 }
 for(unsigned i=0;i<6;i++)put32(p+0xba0+4*i,s->counters[i]);
 for(unsigned i=0;i<2;i++)put32(p+0xbb8+4*i,s->secondary_counters[i]);
 memcpy(p+0xbc0,&s->equipment.mode,1);
 for(unsigned i=0;i<10;i++){
  unsigned char *v=p+0xbc1+3*i;v[0]=s->mode_slots[i].kind;v[1]=s->mode_slots[i].selection;v[2]=s->mode_slots[i].flags;
 }
 memcpy(p+0xbdf,s->values,7);
 for(unsigned i=0;i<85;i++){
  unsigned char *v=p+0xbe6+6*i;v[0]=s->options[i].kind;v[1]=s->options[i].selected;
  put16(v+2,s->options[i].available);put16(v+4,s->options[i].unlocked);
 }
 for(unsigned i=0;i<21;i++)put32(p+0xde4+4*i,s->results[i]);
 for(unsigned i=0;i<SSX3_INBOX_CAPACITY;i++){
  put32(p+0xe38+8*i,s->challenges[i].value);put32(p+0xe3c+8*i,s->challenges[i].retained);
 }
 put32(p+0xf00,s->challenge_flags);p[0xf04]=s->result_enabled;
 for(unsigned i=0;i<8;i++)put32(p+0xf08+4*i,s->result_flags[i]);
 put32(p+0xf28,s->summary);put32(p+0xf2c,s->retained_summary);
 for(unsigned i=0;i<20;i++)put32(p+0xf30+4*i,s->detail[i]);
 put32(p+0xf80,s->detail_count);
}
static void profile_bytes(const struct ssx3_character_process *characters,unsigned profile,unsigned char *base)
{
 unsigned copying=1;for(unsigned i=0;i<12;i++){
  unsigned char c=copying?(unsigned char)characters->selections[profile].name[i]:0;
  base[i]=c;if(!c)copying=0;
 }
 for(unsigned mode=0;mode<10;mode++)encode_mode(base+12+(size_t)mode*0xf88,&characters->profiles[profile][mode]);
 memcpy(base+12+0x9b50,&characters->selections[profile].character,1);
}
int ssx3_game_save_snapshot_profile(const struct ssx3_character_process *characters,unsigned profile,unsigned char *base)
{
 if(!characters||profile>=3||!base)return EINVAL;
 for(unsigned i=0;i<10;i++)if(!mode_admitted(&characters->profiles[profile][i]))return ENOTSUP;
 memset(base,0,SSX3_GAME_SAVE_PROFILE_BYTES);
 profile_bytes(characters,profile,base);
 put32(base+SSX3_GAME_SAVE_PROFILE_BYTES-4,ssx3_game_save_checksum(base,SSX3_GAME_SAVE_PROFILE_BYTES-4));
 return 0;
}
int ssx3_game_save_encode_profile(struct ssx3_character_process *characters,
 struct ssx3_game_services_data *data,unsigned profile,const void **out,size_t *length,int *error)
{
 if(!error||!out||!length)return 0;*error=0;*out=NULL;*length=0;
 if(!characters||!data||profile>=3){*error=EINVAL;return 0;}
 for(unsigned mode=0;mode<10;mode++)if(!mode_admitted(&characters->profiles[profile][mode])){*error=ENOTSUP;return 0;}
 unsigned char *base=new_snapshot(data,SSX3_GAME_SAVE_PROFILE_BYTES,error);if(!base)return 0;
 profile_bytes(characters,profile,base);
 /*55100 copies the payload before its live snapshot/result refresh calls. */
 memcpy(data->current_selections,characters->selections,sizeof data->current_selections);
 ssx3_game_services_options_construct(data,characters);
 /*4EE30/+4 is the authenticated immediate return4EE20. */
 ssx3_game_result_transfer_initialize(&data->results);
 ssx3_game_services_values_construct(data,characters);
 finish_snapshot(base,SSX3_GAME_SAVE_PROFILE_BYTES,out,length);return 1;
}
/* 4ABC0/4BCB0 copies live selections, selected first/optional second mode,
 * then all ten third-profile modes and the actual eight rule words. */
int ssx3_game_save_encode_state(const struct ssx3_character_process *characters,
 const struct ssx3_frontend_rules *rules,struct ssx3_game_services_data *data,
 const void **out,size_t *length,int *error)
{
 if(!error||!out||!length)return 0;*error=0;*out=NULL;*length=0;
 if(!characters||!rules||!data){*error=EINVAL;return 0;}
 int first=characters->selections[0].character,second=characters->selections[1].character;
 if(first<0||first>=10||second>=10){*error=ENOTSUP;return 0;}
 if(!mode_admitted(&characters->profiles[0][first])||(second>=0&&!mode_admitted(&characters->profiles[1][second]))){*error=ENOTSUP;return 0;}
 for(unsigned i=0;i<10;i++)if(!mode_admitted(&characters->profiles[2][i])){*error=ENOTSUP;return 0;}
 unsigned char *base=new_snapshot(data,SSX3_GAME_SAVE_STATE_BYTES,error);if(!base)return 0;
 for(unsigned i=0;i<19;i++)put32(base+4*i,characters->active_selections[i]);
 unsigned char *selection=base+0x4c;
 for(unsigned i=0;i<6;i++){unsigned char *v=selection+32*i;const struct ssx3_character_selection *s=&characters->selections[i];
  memcpy(v,s->name,12);put32(v+12,(uint32_t)s->identity);put32(v+16,s->flags);memcpy(v+20,&s->character,1);memcpy(v+21,&s->variant,1);memcpy(v+22,s->values,10);}
 unsigned char *mode=selection+0xc0;encode_mode(mode,&characters->profiles[0][first]);mode+=0xf88;
 if(second>=0){encode_mode(mode,&characters->profiles[1][second]);mode+=0xf88;}
 for(unsigned i=0;i<10;i++,mode+=0xf88)encode_mode(mode,&characters->profiles[2][i]);
 for(unsigned i=0;i<2;i++){put32(mode+12*i,rules->player[i].flags);put32(mode+12*i+4,rules->player[i].word4);put32(mode+12*i+8,rules->player[i].word8);}
 put32(mode+24,rules->flags);put32(mode+28,rules->value);finish_snapshot(base,SSX3_GAME_SAVE_STATE_BYTES,out,length);return 1;
}
