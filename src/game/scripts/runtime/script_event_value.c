#include "scripts/runtime/script_event_value.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_native_script_event_record {
 uint16_t slot,start,end;
 uint32_t kind,parameter;
 int32_t initial;
 float rate;
 void *extra;
 size_t extra_bytes;
};
struct ssx3_native_script_event_value {
 struct ssx3_native_script_arena *arena;
 struct ssx3_native_script_lease object_lease,instances_lease;
 struct ssx3_native_script_event_asset *asset;
 struct ssx3_native_script_event_item *instances,*active;
 size_t next_record;uint32_t active_count;
};
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
int ssx3_native_script_event_asset_open(struct ssx3_native_script_event_asset *a,const void *data,size_t bytes,unsigned kind,int *error)
{
 if(!a||a->records||a->borrowers||!data||!error||(kind!=1&&kind!=2))return 0;*error=0;
 const unsigned char *p=data;if(bytes<4){*error=EINVAL;return 0;}
 size_t minimum=kind==1?24u:16u;
 size_t count=u16(p),slots=u16(p+2);if(count>(bytes-4)/minimum){*error=EINVAL;return 0;}
 if(count){a->records=calloc(count,sizeof *a->records);if(!a->records){*error=ENOMEM;return 0;}}
 a->count=count;a->slots=slots;a->kind=kind;size_t at=4;
 for(size_t i=0;i<count;i++){
  if(at>bytes||bytes-at<minimum){*error=EINVAL;goto fail;}
  uint16_t length=u16(p+at);if(length<minimum||length>bytes-at){*error=EINVAL;goto fail;}
  struct ssx3_native_script_event_record *r=&a->records[i];
  r->slot=u16(p+at+2);r->start=u16(p+at+4);r->end=u16(p+at+6);
  if(r->slot>=slots){*error=EINVAL;goto fail;}
  r->kind=u32(p+at+8);
  if(kind==1){uint32_t bits=u32(p+at+12);memcpy(&r->initial,&bits,4);
   bits=u32(p+at+16);memcpy(&r->rate,&bits,4);r->parameter=u32(p+at+20);
  }else r->parameter=u32(p+at+12);
  r->extra_bytes=length-minimum;
  if(r->extra_bytes){r->extra=malloc(r->extra_bytes);if(!r->extra){*error=ENOMEM;goto fail;}memcpy(r->extra,p+at+minimum,r->extra_bytes);}
  at+=length;
 }
 return 1;
fail:
 for(size_t i=0;i<a->count;i++)free(a->records[i].extra);
 free(a->records);a->records=NULL;a->count=a->slots=0;a->kind=0;return 0;
}
int ssx3_native_script_event_asset_close(struct ssx3_native_script_event_asset *a)
{
 if(!a||a->borrowers)return 0;
 for(size_t i=0;i<a->count;i++)free(a->records[i].extra);
 free(a->records);a->records=NULL;a->count=a->slots=0;a->kind=0;return 1;
}
static struct ssx3_native_script_event_item *begin(struct ssx3_native_script_event_value *v,const struct ssx3_native_script_event_record *r)
{
 struct ssx3_native_script_event_item *e=&v->instances[r->slot];
 e->kind=r->kind;e->parameter=r->parameter;
 if(v->asset->kind==1)e->current=ssx3_native_original_i32_f32(r->initial);
 e->rate=r->rate;e->slot=r->slot;e->start=r->start;e->end=r->end;e->extra=r->extra;e->extra_bytes=r->extra_bytes;
 e->next=v->active;v->active=e;++v->active_count;return e;
}
/* At operation admission, validate actual slot ownership before the source
 * starts any new events. Existing live list links are not instrumented. */
static int slot_available(const struct ssx3_native_script_event_value *v,size_t first,size_t end)
{
 for(size_t i=first;i<end;i++){
  uint16_t slot=v->asset->records[i].slot;
  for(const struct ssx3_native_script_event_item *e=v->active;e;e=e->next)if(e->slot==slot)return 0;
  for(size_t j=first;j<i;j++)if(v->asset->records[j].slot==slot)return 0;
 }
 return 1;
}
/* Source pending insertion uses a stored (time - frame) and admits only an
 * ordered nonnegative result. uint16 frames are represented exactly in F32. */
static int due(uint16_t frame,uint32_t time_bits)
{
 uint32_t magnitude=time_bits&0x7fffffffu;
 if(magnitude>0x7f800000u)return 0;
 if((time_bits&0x80000000u)&&magnitude)return 0;
 float f=(float)frame;uint32_t frame_bits;memcpy(&frame_bits,&f,4);
 return frame_bits<=magnitude;
}
int ssx3_native_script_event_create(struct ssx3_native_script_arena *arena,struct ssx3_native_script_event_asset *asset,
 struct ssx3_native_script_event_value **out,unsigned char *animated,uint32_t *changed,int *error)
{
 if(!arena||!asset||!out||*out||!animated||!changed||!error||(!asset->records&&asset->count))return 0;
 struct ssx3_native_script_lease object={0};
 if(!ssx3_native_script_arena_allocate_native(arena,asset->kind==1?0x28:0x2c,sizeof(struct ssx3_native_script_event_value),&object,error))return 0;
 struct ssx3_native_script_event_value *v=object.bytes;
 *v=(struct ssx3_native_script_event_value){.arena=arena,.object_lease=object,.asset=asset};
 if(asset->count&&asset->slots){
  if(!ssx3_native_script_arena_allocate_native(arena,(uint32_t)asset->slots*(asset->kind==1?36u:28u),asset->slots*sizeof *v->instances,&v->instances_lease,error)){
   ssx3_native_script_arena_release(arena,&object);return 0;}
  v->instances=v->instances_lease.bytes;memset(v->instances,0,asset->slots*sizeof *v->instances);
 }
 size_t initial=0;while(initial<asset->count&&asset->records[initial].start==0)++initial;
 if(!slot_available(v,0,initial)){
  if(v->instances_lease.chunk)ssx3_native_script_arena_release(arena,&v->instances_lease);
  ssx3_native_script_arena_release(arena,&object);*error=EOVERFLOW;return 0;
 }
 ++asset->borrowers;*out=v;
 while(v->next_record<asset->count&&asset->records[v->next_record].start==0){
  *changed|=asset->kind==1?1u:4u;begin(v,&asset->records[v->next_record++]);
 }
 *animated=asset->count!=0;return 1;
}
/* F12C0/F1870 then F1230/F17E0: retain the value object, replace its
 * arena-backed instance storage, and replay authored time-zero records. */
int ssx3_native_script_event_reset(struct ssx3_native_script_event_value *v,unsigned char *animated,uint32_t *changed,int *error)
{
 if(!v||!animated||!changed||!error)return 0;*error=0;
 struct ssx3_native_script_event_asset *a=v->asset;
 if(v->instances_lease.chunk&&!ssx3_native_script_arena_release(v->arena,&v->instances_lease)){*error=EBUSY;return 0;}
 v->instances=NULL;v->active=NULL;v->active_count=0;v->next_record=0;
 if(a->count&&a->slots){
  if(!ssx3_native_script_arena_allocate_native(v->arena,(uint32_t)a->slots*(a->kind==1?36u:28u),a->slots*sizeof *v->instances,&v->instances_lease,error))return 0;
  v->instances=v->instances_lease.bytes;memset(v->instances,0,a->slots*sizeof *v->instances);
 }
 size_t initial=0;while(initial<a->count&&a->records[initial].start==0)++initial;
 if(!slot_available(v,0,initial)){*error=EOVERFLOW;return 0;}
 while(v->next_record<initial){*changed|=a->kind==1?1u:4u;begin(v,&a->records[v->next_record++]);}
 *animated=a->count!=0;return 1;
}
int ssx3_native_script_event_update(struct ssx3_native_script_event_value *v,float time,float elapsed,uint32_t *changed,unsigned char *animated,int *error)
{
 if(!v||!changed||!animated||!error)return 0;*error=0;
 struct ssx3_native_script_event_item **link=&v->active;
 while(*link){
  struct ssx3_native_script_event_item *e=*link;float end=ssx3_native_original_i32_f32((int32_t)e->end);
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(end,time);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL){*changed|=v->asset->kind==1?2u:8u;*link=e->next;--v->active_count;}
  else{if(v->asset->kind==1)e->current=ssx3_native_original_mul_add_f32(elapsed,e->rate,e->current);link=&e->next;}
 }
 uint32_t bits;memcpy(&bits,&time,4);size_t end=v->next_record;
 while(end<v->asset->count&&due(v->asset->records[end].start,bits))++end;
 if(!slot_available(v,v->next_record,end)){*error=EOVERFLOW;return 0;}
 while(v->next_record<v->asset->count){
  const struct ssx3_native_script_event_record *r=&v->asset->records[v->next_record];
  float start=ssx3_native_original_i32_f32(r->start);
  float difference=ssx3_native_original_sub_f32(time,start);
  enum ssx3_numeric_order order=ssx3_native_original_compare_f32(difference,0.0f);
  if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED)break;
  *changed|=v->asset->kind==1?1u:4u;struct ssx3_native_script_event_item *e=begin(v,r);
  if(v->asset->kind==1)e->current=ssx3_native_original_mul_add_f32(difference,e->rate,e->current);++v->next_record;
 }
 *animated=(unsigned char)(v->active||v->next_record<v->asset->count);return 1;
}
/* F10B0/F1670: earliest active end or pending authored start. */
int32_t ssx3_native_script_event_next_boundary(const struct ssx3_native_script_event_value *v)
{
 if(!v||!v->asset->count)return -1;
 int32_t next=-1;
 for(const struct ssx3_native_script_event_item *e=v->active;e;e=e->next)
  if(next<0||(int32_t)e->end<next)next=(int32_t)e->end;
 if(v->next_record<v->asset->count){int32_t start=v->asset->records[v->next_record].start;
  if(next<0||start<next)next=start;}
 return next;
}
uint32_t *ssx3_native_script_event_active_count(struct ssx3_native_script_event_value *v){return &v->active_count;}
struct ssx3_native_script_event_item *ssx3_native_script_event_active(struct ssx3_native_script_event_value *v){return v->active;}
int ssx3_native_script_event_destroy(struct ssx3_native_script_event_value **owner)
{
 if(!owner||!*owner)return 0;struct ssx3_native_script_event_value *v=*owner;
 struct ssx3_native_script_arena *arena=v->arena;struct ssx3_native_script_event_asset *asset=v->asset;
 if(v->instances_lease.chunk&&!ssx3_native_script_arena_release(arena,&v->instances_lease))return 0;
 v->instances=NULL;v->active=NULL;v->active_count=0;
 struct ssx3_native_script_lease object=v->object_lease;
 if(!ssx3_native_script_arena_release(arena,&object))return 0;
 --asset->borrowers;*owner=NULL;return 1;
}
