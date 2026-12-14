#include "scripts/runtime/script_pulse_value.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_native_script_pulse_record {uint16_t time;uint32_t value;void *extra;size_t extra_bytes;};
struct ssx3_native_script_pulse_value {
 struct ssx3_native_script_arena *arena;struct ssx3_native_script_lease object,items_lease;
 struct ssx3_native_script_pulse_asset *asset;struct ssx3_native_script_pulse_item *items;
 size_t next,count;float previous_time;
};
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int ssx3_native_script_pulse_asset_open(struct ssx3_native_script_pulse_asset *a,const void *data,size_t bytes,int *error)
{
 if(!a||a->records||a->borrowers||!data||!error)return 0;*error=0;
 const unsigned char *p=data;if(bytes<4){*error=EINVAL;return 0;}
 size_t count=u16(p),slots=u16(p+2);if(count>(bytes-4)/8){*error=EINVAL;return 0;}
 if(count){a->records=calloc(count,sizeof *a->records);if(!a->records){*error=ENOMEM;return 0;}}
 a->count=count;a->slots=slots;size_t at=4;
 for(size_t i=0;i<count;i++){
  if(at>bytes||bytes-at<8){*error=EINVAL;goto fail;}
  uint16_t length=u16(p+at);if(length<8||length>bytes-at){*error=EINVAL;goto fail;}
  struct ssx3_native_script_pulse_record *r=&a->records[i];r->time=u16(p+at+2);r->value=u32(p+at+4);
  r->extra_bytes=length-8;
  if(length>8){r->extra=malloc(length-8);if(!r->extra){*error=ENOMEM;goto fail;}memcpy(r->extra,p+at+8,length-8);}
  at+=length;
 }
 return 1;
fail:
 for(size_t i=0;i<a->count;i++)free(a->records[i].extra);
 free(a->records);a->records=NULL;a->count=a->slots=0;return 0;
}
int ssx3_native_script_pulse_asset_close(struct ssx3_native_script_pulse_asset *a)
{
 if(!a||a->borrowers)return 0;for(size_t i=0;i<a->count;i++)free(a->records[i].extra);
 free(a->records);a->records=NULL;a->count=a->slots=0;return 1;
}
static void append(struct ssx3_native_script_pulse_value *v)
{
 const struct ssx3_native_script_pulse_record *r=&v->asset->records[v->next++];
 v->items[v->count++]=(struct ssx3_native_script_pulse_item){r->value,r->extra,r->extra_bytes};
}
int ssx3_native_script_pulse_create(struct ssx3_native_script_arena *arena,struct ssx3_native_script_pulse_asset *asset,
 struct ssx3_native_script_pulse_value **out,unsigned char *animated,uint32_t *changed,int *error)
{
 if(!arena||!asset||!out||*out||!animated||!changed||!error||(!asset->records&&asset->count))return 0;
 struct ssx3_native_script_lease object={0};
 if(!ssx3_native_script_arena_allocate_native(arena,0x28,sizeof(struct ssx3_native_script_pulse_value),&object,error))return 0;
 struct ssx3_native_script_pulse_value *v=object.bytes;
 *v=(struct ssx3_native_script_pulse_value){.arena=arena,.object=object,.asset=asset};
 size_t initial=0;while(initial<asset->count&&asset->records[initial].time==0)++initial;
 if(initial>asset->slots){ssx3_native_script_arena_release(arena,&object);*error=EOVERFLOW;return 0;}
 if(asset->count){
  size_t actual=asset->slots?asset->slots*sizeof *v->items:1;
  if(!ssx3_native_script_arena_allocate_native(arena,(uint32_t)asset->slots*8u,actual,&v->items_lease,error)){
   ssx3_native_script_arena_release(arena,&object);return 0;}
  v->items=v->items_lease.bytes;
 }
 ++asset->borrowers;*out=v;
 while(v->next<asset->count&&asset->records[v->next].time==0){*changed|=0x10u;append(v);v->previous_time=0.0f;}
 *animated=v->next<asset->count;return 1;
}
/* F1590/F1500: keep the object and replace its backing before reinitializing. */
int ssx3_native_script_pulse_reset(struct ssx3_native_script_pulse_value *v,unsigned char *animated,uint32_t *changed,int *error)
{
 if(!v||!animated||!changed||!error)return 0;*error=0;
 struct ssx3_native_script_pulse_asset *a=v->asset;
 if(v->items_lease.chunk&&!ssx3_native_script_arena_release(v->arena,&v->items_lease)){*error=EBUSY;return 0;}
 v->items=NULL;v->next=v->count=0;v->previous_time=0.0f;
 size_t initial=0;while(initial<a->count&&a->records[initial].time==0)++initial;
 if(initial>a->slots){*error=EOVERFLOW;return 0;}
 if(a->count){size_t actual=a->slots?a->slots*sizeof *v->items:1;
  if(!ssx3_native_script_arena_allocate_native(v->arena,(uint32_t)a->slots*8u,actual,&v->items_lease,error))return 0;
  v->items=v->items_lease.bytes;
 }
 while(v->next<initial){*changed|=0x10u;append(v);v->previous_time=0.0f;}
 *animated=v->next<a->count;return 1;
}
/* Compare exact nonnegative integer frame times without performing a second
 * FP comparison during admission. All uint16 frame values are exact in F32. */
static int due(uint16_t frame,uint32_t time_bits)
{
 uint32_t magnitude=time_bits&0x7fffffffu;
 if(magnitude>0x7f800000u)return 1; /* source unordered branch processes */
 if((time_bits&0x80000000u)&&magnitude)return 0;
 float f=(float)frame;uint32_t frame_bits;memcpy(&frame_bits,&f,4);
 return frame_bits<=magnitude;
}
static int same_time(float left,float right)
{
 uint32_t a,b;memcpy(&a,&left,4);memcpy(&b,&right,4);
 if((a&0x7fffffffu)>0x7f800000u||(b&0x7fffffffu)>0x7f800000u)return 0;
 return a==b||((a|b)&0x7fffffffu)==0;
}
int ssx3_native_script_pulse_update(struct ssx3_native_script_pulse_value *v,float time,uint32_t *changed,unsigned char *animated,int *error)
{
 if(!v||!changed||!animated||!error)return 0;*error=0;
 /* The original producer clears its output on a new time and may emit
  * several due records in one call. Admit that complete write range once. */
 uint32_t bits;memcpy(&bits,&time,4);
 size_t prospective=same_time(v->previous_time,time)?v->count:0;
 for(size_t i=v->next;i<v->asset->count&&due(v->asset->records[i].time,bits);i++)++prospective;
 if(prospective>v->asset->slots){*error=EOVERFLOW;return 0;}
 if(!ssx3_native_float_equal(v->previous_time,time))v->count=0;
 while(v->next<v->asset->count){
  float next=ssx3_native_original_i32_f32(v->asset->records[v->next].time);
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(next,time);
  if(order==SSX3_NUM_GREATER)break;
  *changed|=0x10u;append(v);v->previous_time=next;
 }
 *animated=v->next<v->asset->count;return 1;
}
/* F1400: next pending pulse, or -1 after exhaustion. */
int32_t ssx3_native_script_pulse_next_boundary(const struct ssx3_native_script_pulse_value *v)
{return v&&v->next<v->asset->count?v->asset->records[v->next].time:-1;}
const struct ssx3_native_script_pulse_item *ssx3_native_script_pulse_items(const struct ssx3_native_script_pulse_value *v,size_t *count)
{*count=v->count;return v->items;}
int ssx3_native_script_pulse_destroy(struct ssx3_native_script_pulse_value **owner)
{
 if(!owner||!*owner)return 0;struct ssx3_native_script_pulse_value *v=*owner;
 struct ssx3_native_script_arena *arena=v->arena;struct ssx3_native_script_pulse_asset *asset=v->asset;
 if(v->items_lease.chunk&&!ssx3_native_script_arena_release(arena,&v->items_lease))return 0;
 v->items=NULL;v->count=0;struct ssx3_native_script_lease object=v->object;
 if(!ssx3_native_script_arena_release(arena,&object))return 0;
 --asset->borrowers;*owner=NULL;return 1;
}
