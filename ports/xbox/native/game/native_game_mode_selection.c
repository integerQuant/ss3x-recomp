#include "native_game_mode_selection.h"
#include "native_game_services_data.h"
#include "native_character_process.h"
#include <errno.h>
#include <string.h>
static uint32_t u32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int32_t i32(uint32_t n){int32_t out;memcpy(&out,&n,sizeof out);return out;}
static int8_t i8(uint8_t n){int8_t out;memcpy(&out,&n,sizeof out);return out;}
static int within(size_t n,size_t at,size_t len){return at<=n&&len<=n-at;}
int ssx3_game_mode_title_decode(struct ssx3_game_mode_title_data *out,const void *source,size_t bytes)
{
 const unsigned char *p=source;if(!out||!p||!within(bytes,0,0x124)||memcmp(p,"XBEH",4))return EINVAL;
 uint32_t base=u32(p+0x104),headers=u32(p+0x108),count=u32(p+0x11c),table=u32(p+0x120);
 if(headers>bytes||!count||count>64||table<base||!within(headers,table-base,(size_t)count*56))return EINVAL;
 for(uint32_t i=0;i<count;i++){
  const unsigned char *s=p+(table-base)+(size_t)i*56;uint32_t name=u32(s+20);
  if(name<base||!within(headers,name-base,6))return EINVAL;
  if(memcmp(p+name-base,".data",6))continue;
  size_t raw=u32(s+12),length=u32(s+16);
  if(!within(bytes,raw,length)||!within(length,0x2378,3u*67u)||!within(length,0x2448,7u*60u)||!within(length,0x25f0,14u*84u)||!within(length,0x5658,21u*4u))return EINVAL;
  struct ssx3_game_mode_title_data value;
  memcpy(value.category_enabled,p+raw+0x2378,3u*67u);
  for(unsigned j=0;j<3;j++){const unsigned char *name=p+raw+0x2378+j*67u+7u;
   if(!memchr(name,0,60))return EINVAL;memcpy(value.session_name[j],name,60);}
  for(unsigned j=0;j<7;j++){const unsigned char *name=p+raw+0x2448+j*60u;
   if(!memchr(name,0,60))return EINVAL;memcpy(value.category_name[j],name,60);}

  for(unsigned j=0;j<14;j++){
   const unsigned char *row=p+raw+0x25f0+j*84u;
   value.event_category[j]=i32(u32(row));
   if(!memchr(row+4,0,80))return EINVAL;
   memcpy(value.event_name[j],row+4,80);
  }
  for(unsigned mode=0;mode<3;mode++)for(unsigned category=0;category<7;category++)
   value.limit[mode][category]=i32(u32(p+raw+0x5658+4u*(mode*7u+category)));
  *out=value;return 0;
 }
 return EINVAL;
}
void ssx3_game_mode_selection_initialize(struct ssx3_game_mode_selection *s,const struct ssx3_game_mode_title_data *title)
{memset(s,0,sizeof *s);s->title=title;}
void ssx3_game_mode_selection_capture(struct ssx3_game_mode_selection *state,const struct ssx3_character_process *characters)
{
 const uint32_t *words=characters->active_selections;
 for(unsigned i=0;i<6;i++)state->order[i]=i32(words[i]);
 for(unsigned i=0;i<6;i++)state->inverse_order[i]=i32(words[6+i]);
 state->total=i32(words[12]);state->base=i32(words[13]);state->delta=i32(words[14]);
 state->variant=i32(words[15]);state->course=i32(words[16]);state->reserved_word=words[17];
 state->category=i8((uint8_t)words[18]);state->session=i8((uint8_t)(words[18]>>8));
 state->event=i8((uint8_t)(words[18]>>16));state->reserved_byte=(uint8_t)(words[18]>>24);
}
void ssx3_game_mode_selection_restore(const struct ssx3_game_mode_selection *state,struct ssx3_character_process *characters)
{
 uint32_t *words=characters->active_selections;
 for(unsigned i=0;i<6;i++)words[i]=(uint32_t)state->order[i];
 for(unsigned i=0;i<6;i++)words[6+i]=(uint32_t)state->inverse_order[i];
 words[12]=(uint32_t)state->total;words[13]=(uint32_t)state->base;words[14]=(uint32_t)state->delta;
 words[15]=(uint32_t)state->variant;words[16]=(uint32_t)state->course;words[17]=state->reserved_word;
 words[18]=(uint32_t)(uint8_t)state->category|((uint32_t)(uint8_t)state->session<<8)|
  ((uint32_t)(uint8_t)state->event<<16)|((uint32_t)state->reserved_byte<<24);
}
void ssx3_game_mode_selection_set_base(struct ssx3_game_mode_selection *s,int32_t value)
{
 s->base=value;s->total=i32((uint32_t)s->variant+(uint32_t)s->delta+(uint32_t)value);
 for(int32_t i=0;i<6;i++){s->order[i]=i;s->inverse_order[i]=i;}
}
int ssx3_game_mode_selection_set_variant(struct ssx3_game_mode_selection *s,int32_t value)
{
 if(!s->title||s->session<0||s->session>=3||s->category<0||s->category>=7)return ENOTSUP;
 s->total=i32((uint32_t)s->base+(uint32_t)s->delta+(uint32_t)value);
 s->variant=value;
 return (uint32_t)value<=(uint32_t)s->title->limit[(unsigned)s->session][(unsigned)s->category]?0:ERANGE;
}
int ssx3_game_mode_selection_session(struct ssx3_game_mode_selection *s,int32_t value)
{
 if(!s)return EINVAL;
 s->session=i8((uint8_t)value);
 if(value==2){ssx3_game_mode_selection_set_base(s,2);int result=ssx3_game_mode_selection_set_variant(s,0);return result==ERANGE?0:result;}
 if(value==0){ssx3_game_mode_selection_set_base(s,1);int result=ssx3_game_mode_selection_set_variant(s,0);return result==ERANGE?0:result;}
 if(value==1){ssx3_game_mode_selection_set_base(s,1);if(s->variant<0){int result=ssx3_game_mode_selection_set_variant(s,0);if(result!=ERANGE&&result)return result;}
  if(s->variant>5){int result=ssx3_game_mode_selection_set_variant(s,5);if(result!=ERANGE&&result)return result;}}
 return 0;
}
int ssx3_game_mode_selection_event(struct ssx3_game_mode_selection *s,int32_t event,int *matches)
{
 if(!s||!s->title||!matches)return EINVAL;
 if(event<0||event>=14)return ENOTSUP;
 int32_t category=s->title->event_category[event];s->event=i8((uint8_t)event);
 if(event==4||event==5){int result=ssx3_game_mode_selection_set_variant(s,s->session==2?0:1);if(result!=ERANGE&&result)return result;}
 *matches=category==s->category;return 0;
}

static void set_delta(struct ssx3_game_mode_selection *s,int32_t value)
{s->delta=value;s->total=i32((uint32_t)s->base+(uint32_t)s->variant+(uint32_t)value);}
static void commit_selections(struct ssx3_game_services_data *data,struct ssx3_character_process *characters,unsigned char writable)
{
 for(unsigned i=0;i<6;i++){
  struct ssx3_character_selection *dst=&characters->selections[i];
  const struct ssx3_character_selection *src=&data->current_selections[i];
  if(writable)*dst=*src;
  else {dst->flags=(dst->flags&~2u)|(src->flags&2u);memcpy(dst->name,src->name,sizeof dst->name);}
 }
}
int ssx3_game_mode_selection_category(struct ssx3_game_mode_selection *s,int32_t category,
 struct ssx3_game_services_data *data,struct ssx3_character_process *characters,const unsigned char *writable,int *accepted)
{
 if(!s||!s->title||!data||!characters||!writable||!accepted)return EINVAL;
 if(s->session<0||s->session>=3||category<0||category>=67)return ENOTSUP;
 *accepted=0;if(s->title->category_enabled[(unsigned)s->session][category]!=1)return 0;
 /* Domain established before entering the source branch that indexes the
  * seven-column category table and the real kind-1 selection mapping. */
 if(category>=7||characters->active_selections[1]>=6)return ENOTSUP;
 unsigned index=characters->active_selections[1];int32_t base=s->session==2?2:1;
 if(category==4){
  s->category=4;ssx3_game_mode_selection_set_base(s,1);int e=ssx3_game_mode_selection_set_variant(s,0);if(e&&e!=ERANGE)return e;set_delta(s,1);
  data->current_selections[index].character=data->current_selections[0].character;
  data->current_selections[index].flags|=4u;commit_selections(data,characters,*writable);
 }else if(s->category==4){
  ssx3_game_mode_selection_set_base(s,base);int e=ssx3_game_mode_selection_set_variant(s,0);if(e&&e!=ERANGE)return e;set_delta(s,0);
  if(data->current_selections[index].flags&4u){
   data->current_selections[index].character=0;data->current_selections[index].flags&=~4u;
   commit_selections(data,characters,*writable);
  }
 }
 s->category=i8((uint8_t)category);
 if(category==3||category==5||category==6){
  ssx3_game_mode_selection_set_base(s,base);int e=ssx3_game_mode_selection_set_variant(s,(s->event==4||s->event==5)&&s->session!=2?1:0);
  if(e&&e!=ERANGE)return e;set_delta(s,0);
 }
 if(category==0||category==1){
  ssx3_game_mode_selection_set_base(s,base);int e=ssx3_game_mode_selection_set_variant(s,category==0?(s->session==2?4:5):1);
  if(e&&e!=ERANGE)return e;set_delta(s,0);
 }else if(category==5){int matches;int e=ssx3_game_mode_selection_event(s,4,&matches);if(e)return e;}
 *accepted=1;return 0;
}
