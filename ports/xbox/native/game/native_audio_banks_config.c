#include "native_audio_banks_config.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>
struct parser {const char *p,*end;};
static int space(char c){return c==' '||c=='\t'||c=='\r'||c=='\n';}
static void skip(struct parser *p)
{
 for(;;){while(p->p<p->end&&space(*p->p))p->p++;
  if(p->p==p->end||(*p->p!='#'&&*p->p!=';'))return;
  while(p->p<p->end&&*p->p!='\r'&&*p->p!='\n')p->p++;
 }
}
static unsigned char fold(unsigned char c){return c>='A'&&c<='Z'?(unsigned char)(c+('a'-'A')):c;}
static int equal(const char *a,size_t n,const char *b)
{size_t i=0;while(i<n&&b[i]&&fold((unsigned char)a[i])==fold((unsigned char)b[i]))i++;return i==n&&b[i]==0;}
/* 102160/1021D0 scans section headings from the current source cursor. */
static int section(struct parser *p,const char *name)
{
 while(p->p<p->end){
  skip(p);while(p->p<p->end&&*p->p!='['){
   if(*p->p=='#'||*p->p==';'){while(p->p<p->end&&*p->p!='\r'&&*p->p!='\n')p->p++;}
   else p->p++;
  }
  if(p->p==p->end)return 0;const char *start=++p->p;
  while(p->p<p->end&&*p->p!=']')p->p++;
  if(p->p==p->end)return -1;size_t n=(size_t)(p->p-start);p->p++;
  if(equal(start,n,name))return 1;
 }
 return 0;
}
static int token(struct parser *p,const char **text,size_t *length)
{
 skip(p);if(p->p==p->end||*p->p=='[')return 0;
 *text=p->p;while(p->p<p->end&&!space(*p->p))p->p++;
 *length=(size_t)(p->p-*text);return 1;
}
/* 1022D0 accepts '=' then a quoted value; original asset uses whitespace
 * around the equals token. Unknown names leave the cursor untouched here. */
static int value(struct parser *p,char **out)
{
 skip(p);if(p->p==p->end||*p->p!='=')return 0;p->p++;
 skip(p);if(p->p==p->end||*p->p!='"')return -1;
 const char *start=++p->p;while(p->p<p->end&&*p->p!='"')p->p++;
 if(p->p==p->end)return -1;size_t n=(size_t)(p->p-start);p->p++;
 char *v=malloc(n+1);if(!v)return -2;memcpy(v,start,n);v[n]=0;free(*out);*out=v;return 1;
}
static int decode(struct ssx3_audio_banks_config *c,int include_fe)
{
 struct parser p={c->bytes,c->bytes+c->length};int found=section(&p,"GLOBAL");
 if(found<0)return EINVAL;
 if(found){const char *key;size_t n;while(token(&p,&key,&n))if(equal(key,n,"BASEPATH")){
  int v=value(&p,&c->base_path);if(v<0)return v==-2?ENOMEM:EINVAL;
 }}
 if(!include_fe)return 0;
 p.p=c->bytes;found=section(&p,"FE");if(found<0)return EINVAL;
 if(found){const char *key;size_t n;while(token(&p,&key,&n))if(equal(key,n,"MAIN")){
  char *name=NULL;int v=value(&p,&name);if(v<0)return v==-2?ENOMEM:EINVAL;if(v==1){
   if(c->bank_count==SIZE_MAX/sizeof *c->front_end_banks){free(name);return ENOMEM;}
   char **list=realloc(c->front_end_banks,(c->bank_count+1)*sizeof *list);
   if(!list){free(name);return ENOMEM;}c->front_end_banks=list;list[c->bank_count++]=name;
  }
 }}
 return 0;
}
static int open_config(struct ssx3_audio_banks_config *c,struct ssx3_native_file_channel *channel,int priority,int include_fe)
{
 if(!c||!channel||c->channel)return 0;c->channel=channel;c->priority=priority;
 uint32_t size=0;
 /* 201C00 initializes size to zero before the real provider lookup. */
 (void)ssx3_native_file_path_info(channel,NULL,"data/config/banks.inf",&size,&c->result);
 /* 101E60 leaves both parser pointers null and performs no read when the
  * provider reports a zero size, including the source's ignored lookup. */
 if(!size){
  /*101E60 itself returns with NULL parser backing.109DB8 then enters
   *1021D0, whose first cursor read cannot proceed. Preserve the genuine
   * lookup error or decline that actual parser admission without I/O. */
  if(!c->result.native_error)c->result.native_error=ENODATA;return 0;
 }
 c->bytes=malloc((size_t)size+1);if(!c->bytes){c->result.native_error=ENOMEM;return 0;}
 c->length=size;
 if(!ssx3_scene_sync_read_eof_attempt(channel,"data/config/banks.inf",c->bytes,(size_t)size+1,priority,&c->file,&c->result))return 0;
 c->bytes[size]=0;
 /* A completed short/error read can leave allocation bytes uninitialized.
  * The source ignores its result; native admission cannot interpret those
  * bytes until the real allocation-content policy is established. */
 if(c->result.status!=SSX3_NATIVE_FILE_OK||c->result.native_error||c->result.transferred<size)return 0;
 char *nul=memchr(c->bytes,0,c->length);if(nul)c->length=(size_t)(nul-c->bytes);
 int error=decode(c,include_fe);if(error){c->result.native_error=error;return 0;}return 1;
}
int ssx3_audio_banks_config_open(struct ssx3_audio_banks_config *c,struct ssx3_native_file_channel *channel,int priority)
{return open_config(c,channel,priority,1);}
int ssx3_audio_banks_config_open_world(struct ssx3_audio_banks_config *c,struct ssx3_native_file_channel *channel,int priority)
{return open_config(c,channel,priority,0);}
/* 10A0F0 compares the WORLD heading bytewise, while 214816 compares
 * keys case-insensitively. Apply matching records in file order. */
int ssx3_audio_banks_config_world_next(const struct ssx3_audio_banks_config *c,const char *wanted,size_t *cursor,int *in_world,int *world_entered,char **out)
{
 if(!c||!c->bytes||!wanted||!cursor||!in_world||!world_entered||!out||*out||*cursor>c->length)return EINVAL;
 *world_entered=0;struct parser p={c->bytes+*cursor,c->bytes+c->length};
 for(;;){
  skip(&p);if(p.p==p.end){*cursor=c->length;return 0;}
  if(*p.p=='['){const char *start=++p.p;while(p.p<p.end&&*p.p!=']')p.p++;
   if(p.p==p.end)return EINVAL;size_t n=(size_t)(p.p-start);++p.p;
   *in_world=n==5&&!memcmp(start,"WORLD",5);
   if(*in_world){*world_entered=1;*cursor=(size_t)(p.p-c->bytes);return 0;}continue;}
  const char *key;size_t n;if(!token(&p,&key,&n))return EINVAL;
  if(*in_world&&equal(key,n,wanted)){
   int v=value(&p,out);if(v<0)return v==-2?ENOMEM:EINVAL;
   *cursor=(size_t)(p.p-c->bytes);if(v==1)return 0;
  }
 }
}
int ssx3_audio_banks_config_world_crowd_next(const struct ssx3_audio_banks_config *c,size_t *cursor,int *in_world,int *world_entered,char **out)
{return ssx3_audio_banks_config_world_next(c,"CROWD",cursor,in_world,world_entered,out);}
int ssx3_audio_banks_config_world_ordered(const struct ssx3_audio_banks_config *c,size_t *cursor,int *in_world,char **base,char **name,int *slot)
{
 if(!c||!c->bytes||!cursor||!in_world||!base||!name||*name||!slot||*cursor>c->length)return EINVAL;
 struct parser p={c->bytes+*cursor,c->bytes+c->length};*slot=-1;
 for(;;){
  skip(&p);if(p.p==p.end){*cursor=c->length;return 0;}
  /* Section is byte-exact (10A0A7); keys use 214816's case fold. */
  if(*p.p=='['){const char *start=++p.p;while(p.p<p.end&&*p.p!=']')++p.p;
   if(p.p==p.end)return EINVAL;size_t n=(size_t)(p.p-start);++p.p;
   *in_world=n==5&&!memcmp(start,"WORLD",5);
   if(*in_world){if(!c->base_path)return ENODATA;size_t len=strlen(c->base_path);char *v=malloc(len+1);if(!v)return ENOMEM;memcpy(v,c->base_path,len+1);free(*base);*base=v;*slot=-3;*cursor=(size_t)(p.p-c->bytes);return 0;}
   continue;
  }
  const char *key;size_t n;if(!token(&p,&key,&n))return EINVAL;
  if(!*in_world)continue;
  /* 10A13F changes this local path only. +5454 was copied on section entry. */
  if(equal(key,n,"BASEPATH")){int v=value(&p,base);if(v<0)return v==-2?ENOMEM:EINVAL;continue;}
  static const struct {const char *name;int slot;} keys[]={
   {"MAIN",0},{"BOARD",1},{"SPUBOARD",-2},{"CROWD",5},{"AUX",6},
   {"TRICKY",7},{"MOUNTAIN",2},{"TRANSPORT",4},{"LAND",10}};
  for(size_t i=0;i<sizeof keys/sizeof keys[0];i++)if(equal(key,n,keys[i].name)){
   int v=value(&p,name);if(v<0)return v==-2?ENOMEM:EINVAL;
   if(v==1){*slot=keys[i].slot;*cursor=(size_t)(p.p-c->bytes);return 0;}break;
  }
 }
}
int ssx3_audio_banks_config_close(struct ssx3_audio_banks_config *c)
{
 if(!c)return 0;if(c->file&&!ssx3_scene_sync_close(c->channel,c->priority,&c->file,&c->result))return 0;
 for(size_t i=0;i<c->bank_count;i++)free(c->front_end_banks[i]);free(c->front_end_banks);
 free(c->base_path);free(c->bytes);memset(c,0,sizeof *c);return 1;
}
