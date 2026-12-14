#include "frontend/equipment/catalog.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
/* 58820 emits a match before recursing; a negative depth remains unbounded
 * for valid source graphs. This finite native admission rejects a cyclic or
 * oversized malformed graph rather than writing beyond the caller's owner. */
static int collect(const struct ssx3_bolt_catalog *catalog,struct ssx3_bolt_span span,
 int32_t group,int depth,int recurse_groups,int use_group,size_t *indices,size_t capacity,
 size_t *count,size_t level)
{
 if(level>span.count)return ELOOP;
 for(size_t i=0;i<span.count;i++){
  size_t index=span.first+i;const struct ssx3_bolt_detail *detail=&catalog->details[index];
  if((use_group?detail->group:detail->parent)!=group)continue;
  if(*count>=capacity)return ENOSPC;
  indices[(*count)++]=index;
  if(depth&&(!(detail->flags&0x20u)||recurse_groups)){
   if(depth==INT_MIN)return EOVERFLOW;
   int error=collect(catalog,span,catalog->records[index].equipment_id,depth-1,recurse_groups,use_group,indices,capacity,count,level+1);
   if(error)return error;
  }
 }
 return 0;
}
int ssx3_native_equipment_catalog_children(const struct ssx3_bolt_catalog *catalog,unsigned mode,
 int32_t group,int depth,int recurse_groups,size_t *indices,size_t capacity,size_t *count)
{
 if(!catalog||!catalog->loaded||mode>=SSX3_BOLT_MODES||!count||(capacity&&!indices))return EINVAL;
 struct ssx3_bolt_span span=catalog->primary[mode];
 if(span.first>catalog->record_count||span.count>catalog->record_count-span.first||
    (span.count&&(!catalog->details||!catalog->records)))return EINVAL;
 *count=0;return collect(catalog,span,group,depth,recurse_groups,0,indices,capacity,count,0);
}

int ssx3_native_equipment_catalog_group(const struct ssx3_bolt_catalog *catalog,unsigned mode,
 int32_t group,int depth,int recurse_groups,size_t *indices,size_t capacity,size_t *count)
{
 if(!catalog||!catalog->loaded||mode>=SSX3_BOLT_MODES||!count||(capacity&&!indices))return EINVAL;
 struct ssx3_bolt_span span=catalog->primary[mode];
 if(span.first>catalog->record_count||span.count>catalog->record_count-span.first||
    (span.count&&(!catalog->details||!catalog->records)))return EINVAL;
 *count=0;return collect(catalog,span,group,depth,recurse_groups,1,indices,capacity,count,0);
}

/* Source 85D40 and 85DF0 use the real recursively enumerated descendants. */
static int listed_descendant(const struct ssx3_bolt_equipment *equipment,int16_t group,
 int buy_mode,int32_t type_filter,int *found)
{
 size_t indices[0x20d],count=0;const struct ssx3_bolt_catalog *catalog=equipment->catalog;
 int error=ssx3_native_equipment_catalog_children(catalog,(unsigned)equipment->mode,group,-1,1,indices,0x20d,&count);
 if(error)return error;*found=0;
 for(size_t i=0;i<count;i++){
  size_t index=indices[i];const struct ssx3_bolt_detail *d=&catalog->details[index];
  if(!(d->flags&4u)||(d->flags&0x20u))continue;
  int32_t id=catalog->records[index].equipment_id;
  if(id<0||(size_t)id>=equipment->reverse_count)return EINVAL;
  int16_t slot=equipment->reverse[id];if(slot<0||(size_t)slot>=equipment->count)return EINVAL;
  int owned=!!(equipment->entries[slot].attributes&2u);
  if((!buy_mode&&owned)||(buy_mode&&!owned&&d->type==type_filter)){*found=1;break;}
 }
 return 0;
}
static int compare_key(const struct ssx3_bolt_catalog *catalog,size_t a,size_t b)
{return (int)catalog->details[a].sort_key-(int)catalog->details[b].sort_key;}
static void exchange(size_t *values,ptrdiff_t a,ptrdiff_t b)
{size_t temporary=values[a];values[a]=values[b];values[b]=temporary;}
/* 212AB0/212A40: preserve the source sort's equal-key ordering, including
 * its short-partition maximum selection and median-of-three exchanges. */
static void sort_source(const struct ssx3_bolt_catalog *catalog,size_t *values,ptrdiff_t lo,ptrdiff_t hi)
{
 if(lo>=hi)return;
 if(hi-lo+1<=8){
  while(hi>lo){ptrdiff_t largest=lo;
   for(ptrdiff_t i=lo+1;i<=hi;i++)if(compare_key(catalog,values[i],values[largest])>0)largest=i;
   if(largest!=hi)exchange(values,largest,hi);--hi;}
  return;
 }
 ptrdiff_t mid=lo+(hi-lo+1)/2;
 if(compare_key(catalog,values[lo],values[mid])>0)exchange(values,lo,mid);
 if(compare_key(catalog,values[lo],values[hi])>0)exchange(values,lo,hi);
 if(compare_key(catalog,values[mid],values[hi])>0)exchange(values,mid,hi);
 ptrdiff_t left=lo,right=hi;
 for(;;){
  if(mid>left){do{++left;}while(left<mid&&compare_key(catalog,values[left],values[mid])<=0);}
  if(mid<=left){do{++left;}while(left<=hi&&compare_key(catalog,values[left],values[mid])<=0);}
  do{--right;}while(right>mid&&compare_key(catalog,values[right],values[mid])>0);
  if(left>right)break;
  if(left!=right)exchange(values,left,right);
  if(mid==right)mid=left;
 }
 ++right;
 if(mid<right){do{--right;}while(right>mid&&compare_key(catalog,values[right],values[mid])==0);}
 if(mid>=right){do{--right;}while(right>lo&&compare_key(catalog,values[right],values[mid])==0);}
 if(lo<right)sort_source(catalog,values,lo,right);
 if(left<hi)sort_source(catalog,values,left,hi);
}

int ssx3_native_equipment_catalog_list(const struct ssx3_bolt_equipment *equipment,int32_t group,
 int buy_mode,int32_t type_filter,size_t *indices,size_t capacity,size_t *count)
{
 if(!equipment||!equipment->admitted||!equipment->catalog||equipment->mode<0||
    equipment->mode>=SSX3_BOLT_MODES||!count||(capacity&&!indices))return EINVAL;
 const struct ssx3_bolt_catalog *catalog=equipment->catalog;size_t candidates[0x20d],length=0;
 int error=ssx3_native_equipment_catalog_children(catalog,(unsigned)equipment->mode,group,-1,0,candidates,0x20d,&length);
 if(error)return error;*count=0;
 for(size_t i=0;i<length;i++){
  size_t index=candidates[i];const struct ssx3_bolt_detail *d=&catalog->details[index];
  if(!d->names[0]||!(d->flags&(4u|0x20u)))continue;
  int group_record=!!(d->flags&0x20u),include=0;
  if(group_record){int found=0;error=listed_descendant(equipment,catalog->records[index].equipment_id,buy_mode,type_filter,&found);if(error)return error;include=found;}
  else {int32_t id=catalog->records[index].equipment_id;
   if(id<0||(size_t)id>=equipment->reverse_count)return EINVAL;
   int16_t slot=equipment->reverse[id];if(slot<0||(size_t)slot>=equipment->count)return EINVAL;
   int owned=!!(equipment->entries[slot].attributes&2u);
   include=buy_mode?!owned&&(type_filter==-1||d->type==type_filter):owned;
  }
  if(include){if(*count>=capacity)return ENOSPC;indices[(*count)++]=index;}
 }
 if(*count>1)sort_source(catalog,indices,0,(ptrdiff_t)*count-1);
 return 0;
}
