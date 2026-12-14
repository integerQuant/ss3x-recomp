#include "player/loading/asset_paths.h"
#include "player/loading/load_list.h"
#include "frontend/equipment/bolt_equipment.h"
#include "frontend/equipment/bolt_catalog.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>

static unsigned fold(unsigned c){return c>='A'&&c<='Z'?c+('a'-'A'):c;}
static int compare(const struct ssx3_player_asset_path *a,const struct ssx3_player_asset_path *b)
{
 const unsigned char *x=(const unsigned char *)a->path,*y=(const unsigned char *)b->path;
 for(;;x++,y++){unsigned l=fold(*x),r=fold(*y);if(l!=r)return l<r?-1:1;if(!l)return 0;}
}
static void exchange(struct ssx3_player_asset_path *a,struct ssx3_player_asset_path *b)
{struct ssx3_player_asset_path t=*a;*a=*b;*b=t;}
/* 212AB0/212A40: equal folded names retain the original sort's exchange order. */
static void sort(struct ssx3_player_asset_path *v,ptrdiff_t lo,ptrdiff_t hi)
{
 if(lo>=hi)return;
 if(hi-lo+1<=8){while(hi>lo){ptrdiff_t m=lo;for(ptrdiff_t i=lo+1;i<=hi;i++)if(compare(v+i,v+m)>0)m=i;if(m!=hi)exchange(v+m,v+hi);--hi;}return;}
 ptrdiff_t mid=lo+(hi-lo+1)/2;
 if(compare(v+lo,v+mid)>0)exchange(v+lo,v+mid);
 if(compare(v+lo,v+hi)>0)exchange(v+lo,v+hi);
 if(compare(v+mid,v+hi)>0)exchange(v+mid,v+hi);
 ptrdiff_t left=lo,right=hi;
 for(;;){
  if(mid>left){do{++left;}while(left<mid&&compare(v+left,v+mid)<=0);}
  if(mid<=left){do{++left;}while(left<=hi&&compare(v+left,v+mid)<=0);}
  do{--right;}while(right>mid&&compare(v+right,v+mid)>0);
  if(left>right)break;
  if(left!=right)exchange(v+left,v+right);
  if(mid==right)mid=left;
 }
 ++right;
 if(mid<right){do{--right;}while(right>mid&&compare(v+right,v+mid)==0);}
 if(mid>=right){do{--right;}while(right>lo&&compare(v+right,v+mid)==0);}
 if(lo<right)sort(v,lo,right);if(left<hi)sort(v,left,hi);
}
static int append(struct ssx3_player_asset_paths *p,size_t first,size_t *count,const char *path)
{
 if(!path||!*path)return 0;
 for(size_t i=0;i<*count;i++)if(!strcmp(p->records[first+i].path,path))return 0;
 if(first+*count>=40)return ENOSPC;
 size_t n=strlen(path);if(n>=sizeof p->records[0].path)return ENAMETOOLONG;
 struct ssx3_player_asset_path *r=&p->records[first+(*count)++];
 memcpy(r->path,path,n+1);r->data=NULL;return 0;
}
int ssx3_player_asset_paths_prepare(struct ssx3_player_asset_paths *out,const struct ssx3_player_load_list *list)
{
 if(!out||!list||!list->characters||!list->catalog||out->model_count||out->texture_count||out->cancel.active)return EINVAL;
 struct ssx3_player_asset_paths next={0};int error;
 for(size_t i=0;i<list->count;i++){
  error=append(&next,0,&next.model_count,list->items[i]->names[5]);if(error)return error;
 }
 if(next.model_count>1)sort(next.records,0,(ptrdiff_t)next.model_count-1);
 for(size_t i=0;i<list->count;i++){
  const struct ssx3_bolt_detail *d=list->items[i];const char *path=d->names[6];char resolved[256];
  if(!list->variant){
   size_t index=(size_t)(d-list->catalog->details);
   int found=ssx3_bolt_equipment_texture_path(list->equipment,list->catalog,(unsigned)list->character,index,resolved);
   if(found<0)return EINVAL;if(!found)continue;path=resolved;
  }
  error=append(&next,next.model_count,&next.texture_count,path);if(error)return error;
 }
 if(next.texture_count>1)sort(next.records+next.model_count,0,(ptrdiff_t)next.texture_count-1);
 *out=next;return 0;
}

#include "services/io/async_file_load.h"
#include "player/presentation/model_attach.h"
#include "frontend/scenes/mesh_scene.h"
#include "scene/assets/refpack.h"
#include <stdlib.h>
static int paths_update(struct ssx3_player_asset_paths *p,
 struct ssx3_native_file_channel *files,const struct ssx3_character_process *characters,
 unsigned player,struct ssx3_menu_mesh_scene *scene,int *complete,int *close_pending,int *pending,int *runnable)
{
 if(!p||!files||!characters||!scene||!complete||!close_pending||p->model_count+p->texture_count>40)return EINVAL;
 *complete=0;*close_pending=0;if(pending)*pending=0;if(runnable)*runnable=0;
 if(p->cancel.active)return EBUSY;if(p->failure)return p->failure;size_t count=p->model_count+p->texture_count,active=0;
 for(size_t i=0;i<count;i++){
  struct ssx3_player_asset_path *r=&p->records[i];struct ssx3_native_file_result result={0};
  if(r->phase==1){
   int ready=0,waiting=0,error=ssx3_native_async_file_poll_progress(r->operation,&ready,&waiting,&result);if(error)return p->failure=error;
   if(!ready){if(pending&&!waiting)return EBUSY;if(pending)*pending=1;++active;continue;}
   if(result.status!=SSX3_NATIVE_FILE_OK||result.cancelled)return p->failure=result.native_error?result.native_error:EIO;
   size_t transferred=0;
   if(!ssx3_native_async_file_join(r->operation,&transferred,&result))return p->failure=result.native_error?result.native_error:EIO;
   size_t bytes=0;unsigned char *buffer=NULL;
   if(!ssx3_native_async_file_take_buffer(r->operation,&buffer,&bytes))return p->failure=EIO;
   r->data=buffer;r->bytes=bytes;r->phase=2;
   if(bytes!=transferred)return p->failure=EIO;
  }
  if(r->phase==2){
   struct ssx3_native_async_file_retirement child={0};
   int error=ssx3_native_async_file_close_continue(&r->operation,&result,&child);
   if(child.operation_error&&!p->operation_error)p->operation_error=child.operation_error;
   if(child.cleanup_error&&!p->cleanup_error)p->cleanup_error=child.cleanup_error;
   int failure=child.operation_error?child.operation_error:child.cleanup_error;
   if(!failure&&error&&error!=EBUSY&&error!=EAGAIN)failure=error;
   if(child.completed)r->phase=3;
   if(failure)return p->failure=failure;
   if(!child.completed){*close_pending=1;return error?error:EBUSY;}
   if(error)return p->failure=error;
   if(result.status!=SSX3_NATIVE_FILE_OK||result.cancelled||result.native_error)
    return p->failure=result.native_error?result.native_error:EIO;
  }
  if(r->phase==3&&i<p->model_count){
   struct ssx3_player_model_attach cursor={r->attach_detail,r->attach_part};int done=0;
   int error=ssx3_player_model_attach_update(&cursor,characters,player,scene,r->data,r->bytes,&done);
   r->attach_detail=cursor.detail;r->attach_part=cursor.part;
   if(error)return p->failure=error;if(!done)return p->failure=EIO;
   /* 1EE30's 20E730→20E560 retires the actual model file after its
    * four passes. Each inserted native mesh now owns its decompressed copy. */
   free(r->data);r->data=NULL;r->bytes=0;r->phase=4;
  }
  if(r->phase==3&&i>=p->model_count){
   size_t size=0;enum ssx3_scene_expand_status status=ssx3_scene_refpack_allocation(r->data,r->bytes,&size);
   if(status==SSX3_SCENE_EXPAND_OK){
    unsigned char *expanded=malloc(size?size:1);if(!expanded)return p->failure=ENOMEM;
    size_t written=0;status=ssx3_scene_refpack_decode(r->data,r->bytes,expanded,size,&written);
    if(status!=SSX3_SCENE_EXPAND_OK||written!=size){free(expanded);return p->failure=EINVAL;}
    free(r->data);r->data=expanded;r->bytes=size;
   }else if(status!=SSX3_SCENE_EXPAND_RAW)return p->failure=EINVAL;
   r->phase=5;
  }
 }
 for(size_t i=0;i<count&&active<10;i++){
  struct ssx3_player_asset_path *r=&p->records[i];if(r->phase)continue;
  struct ssx3_native_file_result result={0};
  int started=ssx3_native_async_file_start_allocated(&r->operation,files,r->path,&result);
  if(r->operation){r->phase=1;++active;}
  if(!started)return p->failure=result.native_error?result.native_error:EIO;
  if(pending){int ready=0,waiting=0,error=ssx3_native_async_file_poll_progress(r->operation,&ready,&waiting,&result);
   if(error)return p->failure=error;if(ready)*runnable=1;else if(waiting)*pending=1;else return EBUSY;}
 }
 *complete=active==0;return 0;
}
int ssx3_player_asset_paths_update(struct ssx3_player_asset_paths *p,struct ssx3_native_file_channel *files,
 const struct ssx3_character_process *characters,unsigned player,struct ssx3_menu_mesh_scene *scene,int *complete,int *close_pending)
{return paths_update(p,files,characters,player,scene,complete,close_pending,NULL,NULL);}
int ssx3_player_asset_paths_update_progress(struct ssx3_player_asset_paths *p,struct ssx3_native_file_channel *files,
 const struct ssx3_character_process *characters,unsigned player,struct ssx3_menu_mesh_scene *scene,int *complete,int *pending,int *runnable,int *operation_error,int *cleanup_error)
{
 if(!pending||!runnable||!operation_error||!cleanup_error)return EINVAL;*pending=*runnable=*operation_error=*cleanup_error=0;if(complete)*complete=0;int close_pending=0;
 int e=paths_update(p,files,characters,player,scene,complete,&close_pending,pending,runnable);
 if(p){*operation_error=p->operation_error;*cleanup_error=p->cleanup_error;}
 if(e&&!*operation_error&&!*cleanup_error)*operation_error=e;
 if(p&&e&&*cleanup_error&&!*operation_error)p->error_is_cleanup=1;
 if(close_pending||e){*pending=0;*runnable=0;return e?e:EBUSY;}return 0;
}
int ssx3_player_asset_paths_bind_textures(struct ssx3_player_asset_paths *p,struct ssx3_menu_mesh_scene *scene)
{
 if(!p||!scene||p->model_count+p->texture_count>40||
    (p->bound_scene&&p->bound_scene!=scene))return EINVAL;
 if(p->cancel.active)return EBUSY;
 if(!p->bound_scene&&(scene->collections||scene->collection_count))return EBUSY;
 while(p->textures_decoded<p->texture_count){
  size_t i=p->textures_decoded;struct ssx3_player_asset_path *r=&p->records[p->model_count+i];
  if(r->phase!=5||!r->data)return EBUSY;
  enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&p->textures[i],r->data,r->bytes);
  if(status!=SSX3_TEXTURE_COLLECTION_OK)return status==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:EINVAL;
  p->texture_views[i]=&p->textures[i].collection;++p->textures_decoded;
 }
 scene->collections=p->texture_views;scene->collection_count=p->texture_count;p->bound_scene=scene;return 0;
}
int ssx3_player_asset_paths_close_continue(struct ssx3_player_asset_paths *p,struct ssx3_texture_registry *registry,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!p||p->model_count+p->texture_count>40)return EINVAL;
 struct ssx3_runtime_cancel *c=&p->cancel;ssx3_runtime_cancel_begin(c,p->error_is_cleanup?0:p->failure);
 ssx3_runtime_cancel_cleanup(c,p->cleanup_error);
 size_t count=p->model_count+p->texture_count;int pending=0;
 if(p->bound_scene){
  if(!registry||p->bound_scene->collections!=p->texture_views){int error=registry?EBUSY:EINVAL;
   ssx3_runtime_cancel_cleanup(c,error);return ssx3_runtime_cancel_pending(c,out,error);}
  if(registry->collections==p->texture_views){registry->collections=NULL;registry->collection_count=0;}
  p->bound_scene->collections=NULL;p->bound_scene->collection_count=0;p->bound_scene=NULL;
 }
 for(size_t i=0;i<p->textures_decoded;i++)ssx3_texture_collection_close(&p->textures[i]);
 p->textures_decoded=0;
 for(size_t i=0;i<count;i++){
  struct ssx3_player_asset_path *r=&p->records[i];
  if(r->operation){struct ssx3_native_file_result result={0};size_t ignored=0;
   struct ssx3_native_async_file_retirement file={0};
   int e=ssx3_native_async_file_retire_continue(r->operation,&ignored,&result,&file);
   struct ssx3_sound_cancel_outcome child={.completed=file.completed,.operation_error=file.operation_error,.cleanup_error=file.cleanup_error};
   ssx3_runtime_cancel_join(c,&child);
   if(!file.completed){if(!pending)pending=e?e:EBUSY;continue;}
   if(result.status!=SSX3_NATIVE_FILE_OK&&result.status!=SSX3_NATIVE_FILE_CANCELLED&&
      !(result.status==SSX3_NATIVE_FILE_RESOURCE&&file.cleanup_error)&&!c->outcome.operation_error)
    c->outcome.operation_error=result.native_error&&!file.cleanup_error?result.native_error:EIO;
   file=(struct ssx3_native_async_file_retirement){0};
   e=ssx3_native_async_file_close_continue(&r->operation,&result,&file);
   child=(struct ssx3_sound_cancel_outcome){.completed=file.completed,.operation_error=file.operation_error,.cleanup_error=file.cleanup_error};
   ssx3_runtime_cancel_join(c,&child);
   if(!file.completed){if(!pending)pending=e?e:EBUSY;continue;}
  }
  free(r->data);r->data=NULL;r->bytes=0;r->phase=0;
 }
 if(pending)return ssx3_runtime_cancel_pending(c,out,pending);
 int e=ssx3_runtime_cancel_complete(c,out);memset(p,0,sizeof *p);return e;
}
int ssx3_player_asset_paths_close(struct ssx3_player_asset_paths *p,struct ssx3_texture_registry *registry,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_asset_paths_close_continue(p,registry,&out);*completed=out.completed;return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}
