#include "scripts/runtime/script_curve_value.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_native_script_curve_value {
 struct ssx3_native_script_arena *arena;
 struct ssx3_native_script_lease lease;
 struct ssx3_native_script_scope *scope;
 struct ssx3_native_script_curve_asset *asset;
 const struct ssx3_native_script_curve_key *first,*current,*next;
 const void *extra;
 size_t count,index;
 float value;
};
static uint16_t read16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t read32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int ssx3_native_script_curve_asset_open(struct ssx3_native_script_curve_asset *asset,const void *data,size_t bytes,int *error)
{
 if(!asset||asset->keys||asset->borrowers||!data||!error)return 0;*error=0;
 const unsigned char *source=data;if(bytes<4){*error=EINVAL;return 0;}
 uint32_t count=read32(source);if(!count||count>(bytes-4)/20){*error=EINVAL;return 0;}
 asset->keys=calloc(count,sizeof *asset->keys);if(!asset->keys){*error=ENOMEM;return 0;}
 asset->count=count;size_t at=4;
 for(size_t i=0;i<count;i++){
  if(at>bytes||bytes-at<20){*error=EINVAL;goto fail;}
  uint16_t length=read16(source+at);if(length<20||length>bytes-at){*error=EINVAL;goto fail;}
  struct ssx3_native_script_curve_key *key=&asset->keys[i];key->time=read16(source+at+2);
  for(unsigned k=0;k<4;k++){uint32_t bits=read32(source+at+4+k*4);memcpy(&key->coefficient[k],&bits,4);}
  if(length>20){void *extra=malloc(length-20);if(!extra){*error=ENOMEM;goto fail;}memcpy(extra,source+at+20,length-20);key->extra=extra;}
  if(i+1<count)key->next=&asset->keys[i+1];at+=length;
 }
 return 1;
fail:
 for(size_t i=0;i<asset->count;i++)free((void *)asset->keys[i].extra);
 free(asset->keys);asset->keys=NULL;asset->count=0;return 0;
}
int ssx3_native_script_curve_asset_close(struct ssx3_native_script_curve_asset *asset)
{
 if(!asset||asset->borrowers)return 0;
 for(size_t i=0;i<asset->count;i++)free((void *)asset->keys[i].extra);
 free(asset->keys);asset->keys=NULL;asset->count=0;return 1;
}
/* F19C0 has a binary32 store after each multiply/add, and the exact
 * FUCOMPP zero test chooses the final coefficient for either signed zero. */
static float evaluate(const struct ssx3_native_script_curve_key *key,float time)
{
 if(ssx3_native_float_equal(time,0.0f))return ssx3_native_original_load_store_f32(key->coefficient[3]);
 float x=ssx3_native_original_mul_add_f32(key->coefficient[0],time,key->coefficient[1]);
 x=ssx3_native_original_mul_add_f32(x,time,key->coefficient[2]);
 return ssx3_native_original_mul_add_f32(x,time,key->coefficient[3]);
}
int ssx3_native_script_curve_create(struct ssx3_native_script_arena *arena,
 struct ssx3_native_script_curve_asset *asset,struct ssx3_native_script_scope *scope,
 struct ssx3_native_script_curve_value **out,unsigned char *continues,int *error)
{
 if(!arena||!asset||!asset->keys||!asset->count||!out||*out||!continues||!error)return 0;
 const struct ssx3_native_script_curve_key *first=asset->keys;size_t count=asset->count;
 struct ssx3_native_script_lease lease={0};
 /* F1010 reserves its four-byte allocation owner plus the source 0x24
  * value. The separate native backing holds the naturally aligned native type. */
 if(!ssx3_native_script_arena_allocate_native(arena,0x28,sizeof(struct ssx3_native_script_curve_value),&lease,error))return 0;
 struct ssx3_native_script_curve_value *v=lease.bytes;
 *v=(struct ssx3_native_script_curve_value){.arena=arena,.lease=lease,.scope=scope,.asset=asset,.first=first,.current=first,.next=count>1?first->next:NULL,.count=count,.extra=first->extra};
 v->value=evaluate(first,0.0f);++asset->borrowers;*continues=v->next!=NULL;*out=v;return 1;
}
int ssx3_native_script_curve_reset(struct ssx3_native_script_curve_value *v,unsigned char *animated,int *error)
{
 if(!v||!animated||!error)return 0;*error=0;
 const struct ssx3_native_script_curve_key *first=v->asset->keys;
 v->first=v->current=first;v->index=0;v->next=v->count>1?first->next:NULL;
 v->extra=first->extra;v->value=evaluate(first,0.0f);*animated=v->next!=NULL;return 1;
}
unsigned char ssx3_native_script_curve_update(struct ssx3_native_script_curve_value *v,float time)
{
 if(!v->next)return 0;
 float next_time=ssx3_native_original_i32_f32(v->next->time);
 enum ssx3_numeric_order cmp=ssx3_native_original_compare_f32(next_time,time);
 /* FCOMP next,time; TEST AH,41; JP skips greater and unordered. */
 if(cmp==SSX3_NUM_LESS||cmp==SSX3_NUM_EQUAL){
  v->current=v->next;++v->index;v->extra=v->current->extra;
  if(v->index==v->count-1){v->next=NULL;v->value=evaluate(v->current,0.0f);return 0;}
  v->next=v->current->next;
 }
 float current_time=ssx3_native_original_i32_f32(v->current->time);
 v->value=evaluate(v->current,ssx3_native_original_sub_f32(time,current_time));return 1;
}
float *ssx3_native_script_curve_current(struct ssx3_native_script_curve_value *v){return &v->value;}
const void *ssx3_native_script_curve_extra(const struct ssx3_native_script_curve_value *v){return v->extra;}
int ssx3_native_script_curve_destroy(struct ssx3_native_script_curve_value **owner)
{
 if(!owner||!*owner)return 0;struct ssx3_native_script_curve_value *v=*owner;
 struct ssx3_native_script_arena *arena=v->arena;struct ssx3_native_script_curve_asset *asset=v->asset;struct ssx3_native_script_lease lease=v->lease;
 v->scope=NULL;v->first=v->current=v->next=NULL;v->extra=NULL;v->count=v->index=0;v->value=0.0f;
 if(!ssx3_native_script_arena_release(arena,&lease))return 0;--asset->borrowers;*owner=NULL;return 1;
}
