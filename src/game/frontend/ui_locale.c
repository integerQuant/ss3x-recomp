#include "frontend/ui_locale.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
static int span(size_t at,size_t size,size_t total){return at<=total&&size<=total-at;}
static const char *const paths[16]={
 "data/locale/cmnamer.loc","data/locale/cmnfren.loc","data/locale/cmngrmn.loc","data/locale/cmnspan.loc",
 "data/locale/feamer.loc","data/locale/fefren.loc","data/locale/fegrmn.loc","data/locale/fespan.loc",
 "data/locale/cramer.loc","data/locale/crfren.loc","data/locale/crgrmn.loc","data/locale/crspan.loc",
 "data/locale/ovamer.loc","data/locale/ovfren.loc","data/locale/ovgrmn.loc","data/locale/ovspan.loc"};
void ssx3_ui_locale_construct(struct ssx3_ui_locale *locale)
{memset(locale,0,sizeof *locale);}
/* 172F90 resolves the optional sorted u16 remap before the LOCL index. */
static int remap(const unsigned char *data,size_t bytes,uint32_t input,uint32_t *output)
{
 if(!(u32(data+8)&1u)){*output=input;return 1;}
 size_t block=u32(data+4);if(!span(block,16,bytes))return 0;
 size_t count=u32(data+block+8);if(count>(bytes-block-16)/4)return 0;
 size_t lo=0,hi=count;uint16_t key=(uint16_t)input;
 while(lo<hi){size_t middle=lo+(hi-lo)/2;uint16_t current=u16(data+block+16+middle*4);
  if(current==key){*output=u16(data+block+18+middle*4);return 1;}
  if(current<key)lo=middle+1;else hi=middle;
 }
 *output=UINT32_MAX;return 1;
}
static int decode(struct ssx3_ui_locale_slot *slot,int *error)
{
 const unsigned char *data=slot->file.bytes;size_t bytes=slot->file.size;
 if(bytes<20){*error=EINVAL;return 0;}
 size_t table=u32(data+4),list_index=u16(data+14);
 if(list_index>(SIZE_MAX-16)/4||!span(16+list_index*4,4,bytes)||!span(table,16,bytes)||memcmp(data+table,"LOCT",4)){*error=EINVAL;return 0;}
 size_t list=u32(data+16+list_index*4);
 if(!span(list,16,bytes)){*error=EINVAL;return 0;}
 size_t count=u32(data+list+12),records=table+u32(data+table+4);
 if(records<table||count>INT32_MAX||count>(SIZE_MAX/8)-1||!span(records,(count+1)*8,bytes)||count>(bytes-list-16)/4){*error=EINVAL;return 0;}
 slot->entries=count?calloc(count,sizeof *slot->entries):NULL;
 if(count&&!slot->entries){*error=ENOMEM;return 0;}
 if(bytes>SIZE_MAX-1){*error=EOVERFLOW;return 0;}
 size_t words=(bytes+1)/2;slot->wide_backing=calloc(words,sizeof(uint16_t));
 if(words&&!slot->wide_backing){*error=ENOMEM;return 0;}
 for(size_t i=0;i<bytes/2;i++)slot->wide_backing[i]=u16(data+2*i);
 slot->count=count;slot->sentinel_key=u32(data+records+count*8);
 for(size_t i=0;i<count;i++){
  slot->entries[i].key=u32(data+records+i*8);uint32_t index;
  if(!remap(data,bytes,u32(data+records+i*8+4),&index)){*error=EINVAL;return 0;}
  if(index==UINT32_MAX||index>=count)continue;
  size_t offset=u32(data+list+16+(size_t)index*4);
  if(offset>SIZE_MAX-list){*error=EINVAL;return 0;}
  size_t absolute=list+offset;
  if((absolute&1u)||absolute>=bytes){*error=EINVAL;return 0;}
  size_t end=absolute;
  while(span(end,2,bytes)&&u16(data+end))end+=2;
  if(!span(end,2,bytes)){*error=EINVAL;return 0;}
  slot->entries[i].text=slot->wide_backing+absolute/2;
 }
 return 1;
}
int ssx3_ui_locale_load_slot(struct ssx3_ui_locale *locale,unsigned index,
 struct ssx3_native_file_channel *channel,const int32_t *priority,int *error)
{
 if(!locale||!channel||!priority||!error||index>=16){if(error)*error=EINVAL;return 0;}
 if(locale->slots[index]){
  if(locale->slots[index]->ready||locale->slots[index]->loading)return 1;
  *error=locale->slots[index]->native_error?locale->slots[index]->native_error:EIO;return 0;
 }
 struct ssx3_ui_locale_slot *slot=calloc(1,sizeof *slot);if(!slot){*error=ENOMEM;return 0;}
 slot->language=(unsigned char)(index%4);slot->loading=1;locale->slots[index]=slot;
 if(!ssx3_ui_lui_file_load(&slot->file,channel,paths[index],*priority)){
  *error=slot->file.result.native_error?slot->file.result.native_error:EIO;slot->native_error=*error;slot->loading=0;return 0;
 }
 if(!decode(slot,error)){slot->native_error=*error;slot->loading=0;return 0;}
 slot->ready=1;slot->loading=0;return 1;
}
int ssx3_ui_locale_unload_slot(struct ssx3_ui_locale *locale,unsigned index,
 struct ssx3_native_file_channel *channel,int *error)
{
 if(!locale||!channel||!error||index>=16){if(error)*error=EINVAL;return 0;}
 struct ssx3_ui_locale_slot *slot=locale->slots[index];if(!slot)return 1;
 if(slot->loading||slot->loan_count){*error=EBUSY;return 0;}
 if(!ssx3_ui_file_close(&slot->file,channel,slot->file.scope_priority)){
  *error=slot->file.result.native_error?slot->file.result.native_error:EIO;return 0;
 }
 free(slot->entries);free(slot->wide_backing);free(slot);locale->slots[index]=NULL;return 1;
}
/* 75FB0: FE, then career locale. The original repeats the final load;
 * an already-owned slot is observed and left intact. */
int ssx3_ui_locale_enter_frontend(struct ssx3_ui_locale *locale,
 struct ssx3_native_file_channel *channel,const int32_t *priority,int *error)
{
 locale->phase=1;
 unsigned language=locale->language;
 if(language>=4)return 1;
 unsigned first=4u+language;
 if(!ssx3_ui_locale_load_slot(locale,first,channel,priority,error))return 0;
 language=locale->language; /* The actual first file operation can reenter. */
 if(language>=4)return ssx3_ui_locale_load_slot(locale,first,channel,priority,error);
 if(!ssx3_ui_locale_load_slot(locale,8u+language,channel,priority,error))return 0;
 return ssx3_ui_locale_load_slot(locale,8u+language,channel,priority,error);
}
/* 760B0 publishes phase 2 before selecting the language-specific OV slot.
 * Out-of-range signed languages select -1, which 75EA0 ignores. */
int ssx3_ui_locale_enter_gameplay(struct ssx3_ui_locale *locale,
 struct ssx3_native_file_channel *channel,const int32_t *priority,int *error)
{
 if(!locale||!channel||!priority||!error)return 0;
 *error=0;
 locale->phase=2;
 if(locale->language>=4)return 1;
 return ssx3_ui_locale_load_slot(locale,12u+locale->language,channel,priority,error);
}
/* 76080 frees FE slots only unless the original language lock is set. */
int ssx3_ui_locale_leave_frontend(struct ssx3_ui_locale *locale,
 struct ssx3_native_file_channel *channel,int *error)
{
 if(locale->mode_flags&1u)return 1;
 for(unsigned i=4;i<8;i++)if(!ssx3_ui_locale_unload_slot(locale,i,channel,error))return 0;
 return 1;
}
/* Original binary search compares endpoints, then repeatedly bisects without
 * visiting either endpoint again after the midpoint ceases to move. */
static int find(const struct ssx3_ui_locale_slot *slot,uint32_t key,const uint16_t **out,int *error)
{
 if(!slot->entries){if(!slot->count&&key==slot->sentinel_key){*error=EINVAL;return 0;}return 1;}
 if(key>slot->sentinel_key||key<slot->entries[0].key)return 1;
 size_t lo=0,hi=slot->count,mid=hi/2;
 for(;;){
  uint32_t current=mid==slot->count?slot->sentinel_key:slot->entries[mid].key;
  if(current==key){if(mid==slot->count){*error=EINVAL;return 0;}*out=slot->entries[mid].text;return 1;}
  if(key<current)hi=mid;else lo=mid;
  size_t next=lo+(hi-lo)/2;if(next==mid)return 1;mid=next;
 }
}
int ssx3_ui_locale_lookup(struct ssx3_ui_locale *locale,uint32_t key,const uint16_t **out,int *error)
{
 if(!locale||!out||!error){if(error)*error=EINVAL;return 0;}
 *out=NULL;
 if(!locale->disabled)for(unsigned i=0;i<16;i++){
  struct ssx3_ui_locale_slot *slot=locale->slots[i];
  if(slot&&slot->language==locale->language){
   if(slot->loading)continue; /* 1251F0 sees its not-yet-published backing. */
   if(!slot->ready){*error=slot->native_error?slot->native_error:EIO;return 0;}
   if(!find(slot,key,out,error))return 0;
   if(*out)return 1;
  }
 }
 locale->fallback[0]=0x20;locale->fallback[1]=0;*out=locale->fallback;return 1;
}

/* 76220 walks every existing slot in ascending order. On a native cleanup
 * failure, earlier releases stand and the remaining owners stay attached. */
int ssx3_ui_locale_close(struct ssx3_ui_locale *locale,struct ssx3_native_file_channel *channel,int *error)
{
 if(!locale||!channel||!error)return 0;
 for(unsigned i=0;i<16;i++)if(!ssx3_ui_locale_unload_slot(locale,i,channel,error))return 0;
 if(locale->fallback_loans){*error=EBUSY;return 0;}
 return 1;
}
/* 76250 publishes the language before checking the source suppression bit.
 * Calls to load may run real file callbacks, so the later overlay selection
 * reads the live language again rather than a cached initial value. */
int ssx3_ui_locale_set_language(struct ssx3_ui_locale *locale,uint8_t language,
 struct ssx3_native_file_channel *channel,const int32_t *priority,int *error)
{
 if(!locale||!channel||!priority||!error)return 0;
 if(locale->language==language)return 1;
 locale->language=language;
 if(locale->mode_flags&1u)return 1;
 if(!ssx3_ui_locale_close(locale,channel,error))return 0;
 if(language<4u && !ssx3_ui_locale_load_slot(locale,language,channel,priority,error))return 0;
 if(locale->phase==1u)return ssx3_ui_locale_enter_frontend(locale,channel,priority,error);
 locale->phase=2;
 uint8_t current=locale->language;
 if(current<4u && !ssx3_ui_locale_load_slot(locale,12u+current,channel,priority,error))return 0;
 return 1;
}

/* E1E70 obtains the configured language from the real process configuration,
 * invokes the live language setter and finally calls 75F40. The setter may
 * have performed its own common load; the second call is source behavior. */
int ssx3_ui_locale_process_start(struct ssx3_ui_locale *locale,uint8_t configured_language,
 struct ssx3_native_file_channel *channel,const int32_t *priority,int *error)
{
 if(!ssx3_ui_locale_set_language(locale,configured_language,channel,priority,error))return 0;
 uint8_t live=locale->language;
 return live>=4u||ssx3_ui_locale_load_slot(locale,live,channel,priority,error);
}

int ssx3_ui_locale_lookup_loan(struct ssx3_ui_locale *locale,uint32_t key,
 struct ssx3_ui_locale_loan *loan,int *error)
{
 if(!locale||!loan||loan->locale||!error){if(error)*error=EINVAL;return 0;}
 const uint16_t *text=NULL;if(!ssx3_ui_locale_lookup(locale,key,&text,error))return 0;
 struct ssx3_ui_locale_slot *owner=NULL;
 if(text!=locale->fallback){
  for(unsigned i=0;i<16&&!owner;i++){struct ssx3_ui_locale_slot *slot=locale->slots[i];
   if(!slot)continue;for(size_t j=0;j<slot->count;j++)if(slot->entries[j].text==text){owner=slot;break;}
  }
  if(!owner){*error=ENODATA;return 0;}
 }
 size_t *count=owner?&owner->loan_count:&locale->fallback_loans;
 if(*count==SIZE_MAX){*error=EOVERFLOW;return 0;}++*count;
 *loan=(struct ssx3_ui_locale_loan){locale,owner,text};return 1;
}
void ssx3_ui_locale_release_loan(struct ssx3_ui_locale_loan *loan)
{
 if(!loan||!loan->locale)return;
 size_t *count=loan->slot?&loan->slot->loan_count:&loan->locale->fallback_loans;
 if(*count)--*count;memset(loan,0,sizeof *loan);
}
