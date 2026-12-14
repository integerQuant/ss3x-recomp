#include "gameplay/world/world_section_map.h"
#include "scripts/world/program.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <stdlib.h>
static void release_value(struct ssx3_world_map_value *v)
{if(v->type==4)ssx3_world_section_map_release(&v->value.map);else if(v->type==5&&v->value.program)ssx3_wscript_program_release(v->value.program);v->type=0;}
static void release_chain(struct ssx3_world_map_bucket *b)
{
 while(b){struct ssx3_world_map_bucket *next=b->next;release_value(&b->value);release_value(&b->key);free(b);b=next;}
}
int ssx3_world_section_map_retain(struct ssx3_world_section_map *m)
{if(!m||m->references==SIZE_MAX)return 0;++m->references;return 1;}
static void retire_value(struct ssx3_world_map_value *v,struct ssx3_world_section_map **pending)
{
 if(v->type==4&&v->value.map){struct ssx3_world_section_map *m=v->value.map;if(!--m->references){m->retire_next=*pending;*pending=m;}}
 else if(v->type==5&&v->value.program)ssx3_wscript_program_release(v->value.program);
 v->type=0;
}
void ssx3_world_section_map_release(struct ssx3_world_section_map **slot)
{
 if(!slot||!*slot)return;struct ssx3_world_section_map *pending=*slot;*slot=NULL;
 if(--pending->references)return;pending->retire_next=NULL;
 while(pending){struct ssx3_world_section_map *m=pending;pending=m->retire_next;
  if(m->buckets){for(unsigned i=m->mask+1;i>0;i--){struct ssx3_world_map_bucket *primary=&m->buckets[i-1],*b=primary;
   while(b){struct ssx3_world_map_bucket *next=b->next;retire_value(&b->value,&pending);retire_value(&b->key,&pending);if(b!=primary)free(b);b=next;}}
   free(m->buckets);}
  free(m);
 }
}
/* 1693D0 is deliberately asymmetric: integer-vs-float truncates the
 * float, while float-vs-integer compares against the converted integer. */
int ssx3_world_map_value_equal(const struct ssx3_world_map_value *left,const struct ssx3_world_map_value *right)
{
 if(!left||!right)return 0;
 if(left->type==right->type){if(left->type==4)return left->value.map==right->value.map;if(left->type==5)return ssx3_wscript_program_source_identity(left->value.program)==ssx3_wscript_program_source_identity(right->value.program);return left->value.bits==right->value.bits;}
 if(left->type==2&&right->type==1){float f;int32_t n;memcpy(&f,&left->value.bits,4);memcpy(&n,&right->value.bits,4);return ssx3_native_original_compare_f32(f,ssx3_native_original_i32_f32(n))==SSX3_NUM_EQUAL;}
 if(left->type==1&&right->type==2){float f;memcpy(&f,&right->value.bits,4);return left->value.bits==ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(f));}
 if(left->type==3&&right->type==1)return left->value.bits==right->value.bits;
 return 0;
}
/* Source 1699E0 deliberately clears first; this also preserves its
 * self-assignment behavior. Only type 5 copies the auxiliary word. */
void ssx3_world_map_value_assign(struct ssx3_world_map_value *dst,const struct ssx3_world_map_value *src)
{
 if(!dst||!src)return;
 release_value(dst);dst->value.bits=0;
 if(src->type==4){dst->value.map=src->value.map;if(dst->value.map)ssx3_world_section_map_retain(dst->value.map);dst->type=src->type;}
 else if(src->type==5){dst->value.program=src->value.program;if(dst->value.program)ssx3_wscript_program_retain(dst->value.program);dst->auxiliary=src->auxiliary;dst->type=5;}
 else {dst->value.bits=src->value.bits;dst->type=src->type;}
}
/* The original divides by mask, not bucket count. Empty primary buckets
 * retain their chain; clearing a primary value does not remove that chain. */
int ssx3_world_section_map_assign(struct ssx3_world_section_map *m,const struct ssx3_world_map_value *key,const struct ssx3_world_map_value *value)
{
 if(!m||!key||!value||!m->mask)return EINVAL;
 if(!key->type)return 0;
 uint32_t hash=key->type==4?(uint32_t)(uintptr_t)key->value.map:key->type==5?(uint32_t)(uintptr_t)ssx3_wscript_program_source_identity(key->value.program):key->value.bits;
 struct ssx3_world_map_bucket *b=&m->buckets[hash%m->mask];
 if(!b->value.type){ssx3_world_map_value_assign(&b->key,key);ssx3_world_map_value_assign(&b->value,value);return 0;}
 if(ssx3_world_map_value_equal(&b->key,key)){ssx3_world_map_value_assign(&b->value,value);return 0;}
 while(b->next){struct ssx3_world_map_bucket *n=b->next;
  if(ssx3_world_map_value_equal(&n->key,key)){
   ssx3_world_map_value_assign(&n->value,value);if(!n->value.type){b->next=n->next;n->next=NULL;release_chain(n);}return 0;}
  b=n;
 }
 if(!value->type)return 0;
 struct ssx3_world_map_bucket *n=calloc(1,sizeof *n);if(!n)return ENOMEM;
 ssx3_world_map_value_assign(&n->key,key);ssx3_world_map_value_assign(&n->value,value);b->next=n;return 0;
}
struct ssx3_world_map_value *ssx3_world_section_map_lookup(struct ssx3_world_section_map *m,const struct ssx3_world_map_value *key,struct ssx3_world_map_value *empty)
{
 if(!m||!m->mask||!key||!empty)return NULL;
 uint32_t hash=key->type==4?(uint32_t)(uintptr_t)key->value.map:key->type==5?(uint32_t)(uintptr_t)ssx3_wscript_program_source_identity(key->value.program):key->value.bits;
 struct ssx3_world_map_bucket *b=&m->buckets[hash%m->mask];
 if(!b->value.type)return empty;
 do {if(ssx3_world_map_value_equal(&b->key,key))return &b->value;b=b->next;}while(b);
 return empty;
}
struct ssx3_world_map_value *ssx3_world_section_map_lookup_integer(struct ssx3_world_section_map *m,uint32_t key,struct ssx3_world_map_value *empty)
{
 struct ssx3_world_map_value lookup={.value.bits=key,.type=3};return ssx3_world_section_map_lookup(m,&lookup,empty);
}
int ssx3_world_section_map_open(struct ssx3_world_section_map **out,unsigned buckets)
{
 if(!out||*out||buckets<2||(buckets&(buckets-1)))return EINVAL;
 struct ssx3_world_section_map *map=calloc(1,sizeof *map);if(!map)return ENOMEM;
 map->buckets=calloc(buckets,sizeof *map->buckets);if(!map->buckets){free(map);return ENOMEM;}
 map->mask=buckets-1;map->references=1;*out=map;return 0;
}
int ssx3_world_section_maps_reset(struct ssx3_world_section_maps *owner,unsigned section)
{
 if(!owner||section>=50)return EINVAL;
 struct ssx3_world_section_map_owner *old=owner->slots[section];owner->slots[section]=NULL;
 if(old){ssx3_world_section_map_release(&old->map);free(old);}
 struct ssx3_world_section_map_owner *slot=calloc(1,sizeof *slot);if(!slot)return ENOMEM;
 int e=ssx3_world_section_map_open(&slot->map,64);if(e){free(slot);return e;}
 owner->slots[section]=slot;return 0;
}
int ssx3_world_section_maps_remove(struct ssx3_world_section_maps *owner,unsigned section)
{
 if(!owner||section>=50)return EINVAL;
 struct ssx3_world_section_map_owner *slot=owner->slots[section];owner->slots[section]=NULL;
 if(slot){ssx3_world_section_map_release(&slot->map);free(slot);}
 return 0;
}
void ssx3_world_section_maps_close(struct ssx3_world_section_maps *owner)
{
 if(!owner)return;for(unsigned i=0;i<50;i++){
  struct ssx3_world_section_map_owner *slot=owner->slots[i];owner->slots[i]=NULL;
  if(slot){ssx3_world_section_map_release(&slot->map);free(slot);}
 }
}
