#include "native_replay_file.h"
#include "native_player_causal_replay.h"
#include "native_action_map.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put(unsigned char *p,uint32_t v)
{p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static uint32_t hash(const unsigned char *p,size_t n)
{uint32_t h=2166136261u;for(size_t i=0;i<n;i++)h=(h^p[i])*16777619u;return h;}
static int action_blob_valid(const unsigned char *bytes,size_t size)
{
 if(!bytes||size<4+SSX3_GAME_ACTION_COUNT*4u)return 0;uint32_t count=word(bytes);
 if(!count||count>(SIZE_MAX-4-SSX3_GAME_ACTION_COUNT*4u)/16u||size!=4+SSX3_GAME_ACTION_COUNT*4u+(size_t)count*16u)return 0;
 for(unsigned i=0;i<SSX3_GAME_ACTION_COUNT;i++){uint32_t offset=word(bytes+4+i*4u);if(offset!=UINT32_MAX&&offset>=count)return 0;}
 size_t at=4+SSX3_GAME_ACTION_COUNT*4u;for(uint32_t i=0;i<count;i++,at+=16){uint32_t op=word(bytes+at),target=word(bytes+at+12);
  if(op&~0x3f3fu)return 0;unsigned code=op&255u;if((code==2||code==3)?(target<=i||target>=count):(target!=UINT32_MAX))return 0;}
 return 1;
}
enum { ROW_BYTES=16+SSX3_REPLAY_CONTROLS_BYTES };
static void put_wide(unsigned char *p,uint64_t n)
{put(p,(uint32_t)n);put(p+4,(uint32_t)(n>>32));}
static uint64_t wide(const unsigned char *p)
{return word(p)|((uint64_t)word(p+4)<<32);}
int ssx3_player_causal_replay_validate(const struct ssx3_player_causal_replay_image *image)
{
 if(!image||image->version!=1||!image->roster_count||image->roster_count>6||image->group_count>6)return EILSEQ;
 unsigned seen=0,slots=0,literal=0;
 for(unsigned i=0;i<image->roster_count;i++){
  const struct ssx3_player_causal_replay_roster *r=&image->roster[i];
  if(r->selection<0||r->selection>=6||(slots&(1u<<r->selection))||!!r->rows!=!!r->count||
     r->count>SSX3_REPLAY_MAX_BYTES/ROW_BYTES||r->actions_size>SSX3_REPLAY_MAX_BYTES)return EILSEQ;
  slots|=1u<<r->selection;
  if(r->group==UINT32_MAX){
   if(r->port!=UINT32_MAX||r->actions||r->actions_size||r->count)return EILSEQ;
   continue;
  }
  if(!action_blob_valid(r->actions,r->actions_size))return EILSEQ;
  if(r->group==SSX3_REPLAY_LITERAL_GROUP){
   if(literal++||r->port!=UINT32_MAX||!r->count||!r->rows[0].revision||(r->count>1&&r->rows[0].end_ns))return EILSEQ;
  }else{
   if(r->group>=image->group_count||r->port>=4)return EILSEQ;
   seen|=1u<<r->group;
  }
  for(size_t j=0;j<r->count;j++){
   const struct ssx3_causal_replay_row *v=r->rows+j;
   unsigned char packed[SSX3_REPLAY_CONTROLS_BYTES];
   if(ssx3_native_replay_controls_pack(&v->controls,packed))return EILSEQ;
   if(r->group!=SSX3_REPLAY_LITERAL_GROUP){if(v->revision||v->end_ns)return EILSEQ;}
   else if(j&&(!v->revision||v->revision!=v[-1].revision+1||v->end_ns<v[-1].end_ns))return EILSEQ;
  }
 }
 if(seen!=((1u<<image->group_count)-1u))return EILSEQ;
 for(unsigned i=0;i<image->group_count;i++)if(ssx3_native_decoded_replay_validate(image->groups+i))return EILSEQ;
 return 0;
}
int ssx3_player_causal_replay_encode(const struct ssx3_player_causal_replay_image *image,void **out,size_t *length)
{
 if(!out||*out||!length)return EINVAL;
 int e=ssx3_player_causal_replay_validate(image);if(e)return e;
 void *groups[6]={0};size_t sizes[6]={0},total=28+image->roster_count*20;
 for(unsigned i=0;i<image->roster_count;i++){
  const struct ssx3_player_causal_replay_roster *r=image->roster+i;
  size_t n=r->actions_size+r->count*ROW_BYTES;
  if(n>SSX3_REPLAY_MAX_BYTES-total)return ENOSPC;
  total+=n;
 }
 for(unsigned i=0;i<image->group_count;i++){
  e=ssx3_native_decoded_input_replay_encode(image->groups+i,groups+i,sizes+i);if(e)goto done;
  if(sizes[i]+4>SSX3_REPLAY_MAX_BYTES-total){e=ENOSPC;goto done;}total+=4+sizes[i];
 }
 unsigned char *bytes=malloc(total);if(!bytes){e=ENOMEM;goto done;}
 memcpy(bytes,"SSX3CG01",8);put(bytes+8,(uint32_t)total);put(bytes+12,image->version);
 put(bytes+16,image->roster_count);put(bytes+20,image->group_count);size_t at=24;
 for(unsigned i=0;i<image->roster_count;i++){
  const struct ssx3_player_causal_replay_roster *r=image->roster+i;
  put(bytes+at,(uint32_t)r->selection);put(bytes+at+4,r->group);put(bytes+at+8,r->port);
  put(bytes+at+12,(uint32_t)r->actions_size);put(bytes+at+16,(uint32_t)r->count);at+=20;
  if(r->actions_size){memcpy(bytes+at,r->actions,r->actions_size);at+=r->actions_size;}
  for(size_t j=0;j<r->count;j++){
   put_wide(bytes+at,r->rows[j].revision);put_wide(bytes+at+8,r->rows[j].end_ns);
   e=ssx3_native_replay_controls_pack(&r->rows[j].controls,bytes+at+16);if(e){free(bytes);goto done;}
   at+=ROW_BYTES;
  }
 }
 for(unsigned i=0;i<image->group_count;i++){
  put(bytes+at,(uint32_t)sizes[i]);at+=4;memcpy(bytes+at,groups[i],sizes[i]);at+=sizes[i];
 }
 put(bytes+at,hash(bytes,at));*out=bytes;*length=total;
done:for(unsigned i=0;i<6;i++)free(groups[i]);return e;
}
int ssx3_player_causal_replay_decode(const void *data,size_t size,struct ssx3_player_causal_replay_image *out)
{
 if(!data||!out)return EINVAL;
 for(unsigned i=0;i<6;i++)if(out->roster[i].actions||out->roster[i].rows)return EBUSY;
 if(size<28||size>SSX3_REPLAY_MAX_BYTES||memcmp(data,"SSX3CG01",8))return EILSEQ;
 const unsigned char *p=data;if(word(p+8)!=size||word(p+size-4)!=hash(p,size-4))return EBADMSG;
 struct ssx3_player_causal_replay_image *image=calloc(1,sizeof *image);if(!image)return ENOMEM;
 image->version=word(p+12);image->roster_count=word(p+16);image->group_count=word(p+20);int e=0;size_t at=24;
 if(image->roster_count>6||image->group_count>6){e=EILSEQ;goto done;}
 for(unsigned i=0;i<image->roster_count;i++){
  if(size-4-at<20){e=EILSEQ;goto done;}
  struct ssx3_player_causal_replay_roster *r=image->roster+i;
  r->selection=(int32_t)word(p+at);r->group=word(p+at+4);r->port=word(p+at+8);
  r->actions_size=word(p+at+12);r->count=word(p+at+16);at+=20;
  if(r->actions_size>size-4-at||r->count>(size-4-at-r->actions_size)/ROW_BYTES){e=EILSEQ;goto done;}
  if(r->actions_size){
   r->actions=malloc(r->actions_size);if(!r->actions){e=ENOMEM;goto done;}
   memcpy(r->actions,p+at,r->actions_size);at+=r->actions_size;
  }
  if(r->count){r->rows=calloc(r->count,sizeof *r->rows);if(!r->rows){e=ENOMEM;goto done;}}
  for(size_t j=0;j<r->count;j++){
   r->rows[j].revision=wide(p+at);r->rows[j].end_ns=wide(p+at+8);
   e=ssx3_native_replay_controls_unpack(p+at+16,&r->rows[j].controls);if(e)goto done;
   at+=ROW_BYTES;
  }
 }
 for(unsigned i=0;i<image->group_count;i++){
  if(size-4-at<4){e=EILSEQ;goto done;}uint32_t n=word(p+at);at+=4;
  if(n>size-4-at){e=EILSEQ;goto done;}
  e=ssx3_native_decoded_input_replay_decode(p+at,n,image->groups+i);if(e)goto done;at+=n;
 }
 if(at!=size-4){e=EILSEQ;goto done;}
 e=ssx3_player_causal_replay_validate(image);if(e)goto done;
 *out=*image;memset(image,0,sizeof *image);
done:ssx3_player_causal_replay_image_close(image);free(image);return e;
}
static int action_index(const struct ssx3_native_action_map *map,const struct ssx3_action_instruction *p,uint32_t *out)
{
 if(!p){*out=UINT32_MAX;return 0;}
 uintptr_t base=(uintptr_t)map->instructions,at=(uintptr_t)p;
 if(!map->instructions||map->instruction_count>UINT32_MAX||map->instruction_count>SIZE_MAX/sizeof *p||at<base)return EILSEQ;
 uintptr_t delta=at-base;if(delta%sizeof *p||delta/sizeof *p>=map->instruction_count)return EILSEQ;
 *out=(uint32_t)(delta/sizeof *p);return 0;
}
static int action_size(const struct ssx3_native_action_map *map,size_t *length)
{
 if(!map)return EINVAL;
 if(!map->instructions||!map->instruction_count||
    map->instruction_count>(SSX3_REPLAY_MAX_BYTES-4-SSX3_GAME_ACTION_COUNT*4u)/16u)return EILSEQ;
 *length=4+SSX3_GAME_ACTION_COUNT*4u+map->instruction_count*16u;return 0;
}
static int action_words(const struct ssx3_native_action_map *map,unsigned char *dst,const unsigned char *expected)
{
 size_t at=4;
 if(dst)put(dst,(uint32_t)map->instruction_count);
 else if(word(expected)!=map->instruction_count)return ESTALE;
 for(unsigned i=0;i<SSX3_GAME_ACTION_COUNT;i++){
  uint32_t index;int e=action_index(map,map->actions[i],&index);if(e)return e;
  if(dst)put(dst+at,index);else if(word(expected+at)!=index)return ESTALE;
  at+=4;
 }
 for(size_t i=0;i<map->instruction_count;i++){
  const struct ssx3_action_instruction *ins=&map->instructions[i];uint32_t target,bits;
  int e=action_index(map,ins->target,&target);if(e)return e;
  if((ins->opcode==2||ins->opcode==3)!=(target!=UINT32_MAX))return EILSEQ;
  memcpy(&bits,&ins->immediate,4);
  uint32_t data[4]={ins->opcode|((uint32_t)ins->destination<<8),ins->left|((uint32_t)ins->right<<16),bits,target};
  for(unsigned j=0;j<4;j++,at+=4){
   if(dst)put(dst+at,data[j]);else if(word(expected+at)!=data[j])return ESTALE;
  }
 }
 return 0;
}
int ssx3_player_causal_replay_match(const struct ssx3_native_action_map *map,const unsigned char *bytes,size_t length)
{
 if(!bytes)return EINVAL;
 size_t n=0;int e=action_size(map,&n);if(e)return e;
 return n==length?action_words(map,NULL,bytes):ESTALE;
}
int ssx3_player_causal_replay_actions(const struct ssx3_native_action_map *map,void **out,size_t *length)
{
 if(!out||*out||!length)return EINVAL;
 size_t n=0;int e=action_size(map,&n);if(e)return e;
 unsigned char *bytes=malloc(n);if(!bytes)return ENOMEM;
 e=action_words(map,bytes,NULL);
 if(e||!action_blob_valid(bytes,n)){free(bytes);return e?e:EILSEQ;}
 *out=bytes;*length=n;return 0;
}
void ssx3_player_causal_replay_image_close(struct ssx3_player_causal_replay_image *image)
{if(image){for(unsigned i=0;i<6;i++){free(image->roster[i].actions);free(image->roster[i].rows);}memset(image,0,sizeof *image);}}
int ssx3_player_causal_replay_readers_close(struct ssx3_causal_replay_readers *readers)
{
 if(!readers)return EINVAL;
 int first=ssx3_replay_literal_close(&readers->literal);if(first)return first;
 for(unsigned i=0;i<6;i++)if(readers->group[i]){
  int e=ssx3_native_decoded_input_cancel(readers->group+i);if(e&&!first)first=e;
 }
 return first;
}
int ssx3_player_causal_replay_restore(struct ssx3_causal_replay_readers *out,
 const struct ssx3_player_causal_replay_image *image,uint64_t anchor)
{
 if(!out)return EINVAL;
 if(out->literal)return EBUSY;
 for(unsigned i=0;i<6;i++)if(out->group[i])return EBUSY;
 struct ssx3_causal_replay_readers readers={0};
 int e=ssx3_replay_literal_restore(&readers.literal,image,anchor);if(e)return e;
 for(unsigned i=0;i<image->group_count;i++){
  e=ssx3_native_decoded_input_replay_restore(readers.group+i,image->groups+i,anchor);
  if(e){ssx3_player_causal_replay_readers_close(&readers);return e;}
 }
 *out=readers;return 0;
}
