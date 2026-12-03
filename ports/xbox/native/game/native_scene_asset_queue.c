#include "native_scene_asset_queue.h"
#include "native_scene_asset_start.h"
#include <errno.h>
#include <string.h>

struct compare_context { struct ssx3_scene_asset_manager *manager; unsigned group; int32_t kind; };
static unsigned fold(unsigned c){return c>='A'&&c<='Z'?c+('a'-'A'):c;}
static int path_compare(const char *a,const char *b)
{
 for(;;a++,b++) {
  unsigned x=fold((unsigned char)*a),y=fold((unsigned char)*b);
  if(x!=y)return x<y?-1:1;
  if(!x)return 0;
 }
}
/* All entries in this particular source array have the same group, so the
 * original comparator's use of its first operand's group for both is exact. */
static int compare(const struct compare_context *ctx,uint32_t a,uint32_t b)
{
 const struct ssx3_scene_asset_entry *x=&ctx->manager->groups[ctx->group][a&0xffffu];
 const struct ssx3_scene_asset_entry *y=&ctx->manager->groups[ctx->group][b&0xffffu];
 int xq=x->state==3&&x->related_index==ctx->kind&&x->last_use==0;
 int yq=y->state==3&&y->related_index==ctx->kind&&y->last_use==0;
 if(xq!=yq)return xq?-1:1;
 return xq?path_compare(x->path,y->path):0;
}
static void swap(uint32_t *a,uint32_t *b){uint32_t t=*a;*a=*b;*b=t;}
/* 212A40 chooses the first maximum and swaps it to the end, repeatedly. */
static void small_sort(uint32_t *v,int low,int high,const struct compare_context *ctx)
{
 while(high>low) {
  int largest=low;
  for(int i=low+1;i<=high;i++)if(compare(ctx,v[i],v[largest])>0)largest=i;
  if(largest!=high)swap(&v[largest],&v[high]);
  --high;
 }
}
/* 212AB0 median-of-three partition and its equal-pivot scan, using native
 * array indices. Its partition order matters for nonqualifying equal entries. */
static void queue_sort(uint32_t *v,const struct compare_context *ctx)
{
 int lows[30],highs[30],depth=0,low=0,high=255;
 for(;;) {
  int n=high-low+1;
  if(n<=8) {
   small_sort(v,low,high,ctx);
  } else {
   int pivot=low+n/2;
   if(compare(ctx,v[low],v[pivot])>0)swap(&v[low],&v[pivot]);
   if(compare(ctx,v[low],v[high])>0)swap(&v[low],&v[high]);
   if(compare(ctx,v[pivot],v[high])>0)swap(&v[pivot],&v[high]);
   int left=low,right=high;
   for(;;) {
    if(pivot>left) {
     do { ++left; } while(left<pivot&&compare(ctx,v[left],v[pivot])<=0);
     if(left>=pivot) {
      do { ++left; } while(left<=high&&compare(ctx,v[left],v[pivot])<=0);
     }
    } else {
     do { ++left; } while(left<=high&&compare(ctx,v[left],v[pivot])<=0);
    }
    do { --right; } while(right>pivot&&compare(ctx,v[right],v[pivot])>0);
    if(left>right)break;
    if(left!=right)swap(&v[left],&v[right]);
    if(pivot==right)pivot=left;
   }
   ++right;
   if(pivot<right) {
    do {--right;} while(right>pivot&&compare(ctx,v[right],v[pivot])==0);
    if(right<=pivot) {
     do {--right;} while(right>low&&compare(ctx,v[right],v[pivot])==0);
    }
   } else {
    do {--right;} while(right>low&&compare(ctx,v[right],v[pivot])==0);
   }
   if(right-low>=high-left) {
    if(low<right){lows[depth]=low;highs[depth++]=right;}
    if(left<high){low=left;continue;}
   } else {
    if(left<high){lows[depth]=left;highs[depth++]=high;}
    if(low<right){high=right;continue;}
   }
  }
  if(!depth)break;
  --depth;low=lows[depth];high=highs[depth];
 }
}
int ssx3_scene_asset_queue_start(struct ssx3_scene_asset_manager *manager,unsigned group,
 int32_t kind,struct ssx3_native_file_channel *channel,struct ssx3_native_file_worker *worker,
 const int32_t *priority,int *error)
{
 if(error)*error=0;
 if(!manager||group>=10||(kind!=8&&kind!=11)||!channel||!priority||!error) {
  if(error)*error=EINVAL;
  return 0;
 }
 uint32_t order[256];
 for(unsigned i=0;i<256;i++) {
  struct ssx3_scene_asset_entry *e=&manager->groups[group][i];
  if(e->state==3&&e->related_index==kind&&!e->last_use&&
     !memchr(e->path,0,sizeof e->path)){*error=EINVAL;return 0;}
  order[i]=(group<<16)|i;
 }
 struct compare_context ctx={manager,group,kind};queue_sort(order,&ctx);
 for(size_t i=0;i<256;i++) {
  unsigned index=order[i]&0xffffu;
  struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
  if(entry->last_use||entry->related_index!=kind)break;
  entry->last_use=manager->group_sequence[group]++;
  int32_t active;memcpy(&active,&manager->async_load_count,sizeof active);
  if(active<1&&entry->state==3&&
     !ssx3_scene_asset_start(manager,channel,worker,group,index,priority)) {
   *error=manager->last_failure.native_error?manager->last_failure.native_error:EIO;
   return 0;
  }
 }
 return 1;
}
