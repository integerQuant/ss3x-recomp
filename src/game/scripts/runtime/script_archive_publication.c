#include "scripts/runtime/script_archive_publication.h"
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
struct frame {const struct ssx3_native_archive_node *node;size_t next;};
struct ssx3_script_archive_record {struct ssx3_script_archive_record *next;struct ssx3_script_archive_publication **root_owner;const struct ssx3_native_archive_node *node;struct ssx3_native_script_object *pending_script;int32_t key;unsigned type,leaf,installed,removal_done,key_captured;};
struct ssx3_script_archive_publication {
 struct ssx3_native_owned_archive *archive;
 struct ssx3_animation_assets *animations;
 struct ssx3_script_sound_resources *sounds;
 struct ssx3_native_startup_script_index *scripts;
 const int32_t *source_key;
 struct frame *stack;size_t depth,capacity;
 struct ssx3_script_archive_record_pool *pool;
 struct ssx3_script_archive_record *root,*pending,*first,**tail;
 const char *root_name;
 unsigned root_leaf_pending,complete,closing;
 int close_error;
};
int ssx3_script_archive_record_pool_open(struct ssx3_script_archive_record_pool *pool,size_t capacity,int *error)
{
 if(!pool||pool->storage||pool->capacity||!error)return 0;*error=0;
 if(capacity>SIZE_MAX/sizeof *pool->storage){*error=EOVERFLOW;return 0;}
 struct ssx3_script_archive_record *records=capacity?calloc(capacity,sizeof *records):NULL;
 if(capacity&&!records){*error=ENOMEM;return 0;}
 pool->storage=records;pool->capacity=capacity;
 for(size_t i=0;i<capacity;i++){records[i].next=pool->free;pool->free=&records[i];}
 return 1;
}
int ssx3_script_archive_record_pool_close(struct ssx3_script_archive_record_pool *pool,int *error)
{
 if(!pool||!error)return 0;*error=0;if(pool->used){*error=EBUSY;return 0;}
 free(pool->storage);memset(pool,0,sizeof *pool);return 1;
}
int ssx3_script_archive_record_pool_clear_roots(struct ssx3_script_archive_record_pool *pool,int *error)
{
 if(!pool||!error)return 0;*error=0;
 for(size_t i=0;i<pool->capacity;i++){
  struct ssx3_script_archive_publication **root=pool->storage[i].root_owner;
  if(root&&*root){int done=0,e=ssx3_script_archive_publication_close_continue(root,&done);
   int first=ssx3_script_archive_publication_close_error(*root);
   if(first&&!pool->retire_error)pool->retire_error=first;
   if(!done){*error=e?e:EBUSY;return 0;}
   if(e&&!pool->retire_error)pool->retire_error=e;}
 }
 return 1;
}
static struct ssx3_script_archive_record *take_record(struct ssx3_script_archive_record_pool *pool)
{
 struct ssx3_script_archive_record *record=pool->free;if(!record)return NULL;
 pool->free=record->next;memset(record,0,sizeof *record);++pool->used;return record;
}
static void return_record(struct ssx3_script_archive_record_pool *pool,struct ssx3_script_archive_record *record)
{memset(record,0,sizeof *record);record->next=pool->free;pool->free=record;--pool->used;}
static int prefix(const char *name,const char *expected)
{
 for(unsigned i=0;i<3;i++){
  unsigned char c=(unsigned char)name[i];if(!c)return 0;
  if(c!=(unsigned char)expected[i])return 0;
 }
 return 1;
}
static int push(struct ssx3_script_archive_publication *p,const struct ssx3_native_archive_node *node)
{
 if(p->depth==p->capacity){size_t next=p->capacity?p->capacity*2:8;
  if(next<p->capacity||next>SIZE_MAX/sizeof *p->stack)return EOVERFLOW;
  void *memory=realloc(p->stack,next*sizeof *p->stack);if(!memory)return ENOMEM;
  p->stack=memory;p->capacity=next;
 }
 p->stack[p->depth++]=(struct frame){node,0};return 0;
}
int ssx3_script_archive_publication_open(struct ssx3_script_archive_publication **out,
 struct ssx3_native_owned_archive *archive,const char *name,
 struct ssx3_animation_assets *animations,const int32_t *source_key,
 struct ssx3_script_sound_resources *sounds,struct ssx3_native_startup_script_index *scripts,struct ssx3_script_archive_record_pool *pool,int *error)
{
 if(!out||*out||!archive||!name||!animations||!source_key||!sounds||!scripts||!scripts->slots||!pool||!pool->storage||!error)return 0;*error=0;
 struct ssx3_script_archive_publication *p=calloc(1,sizeof *p);if(!p){*error=ENOMEM;return 0;}
 p->pool=pool;p->root=take_record(pool);if(!p->root){free(p);*error=ENOSPC;return 0;}
 int e=ssx3_native_owned_archive_retain(archive);if(e){return_record(pool,p->root);free(p);*error=e;return 0;}
 p->archive=archive;p->animations=animations;p->sounds=sounds;p->scripts=scripts;p->source_key=source_key;p->root_name=name;p->tail=&p->first;
 const struct ssx3_native_archive_node *root=ssx3_native_owned_archive_root(archive);
 if(root->collection)e=push(p,root);else p->root_leaf_pending=1;
 if(e){ssx3_native_owned_archive_release(&p->archive);return_record(pool,p->root);free(p->stack);free(p);*error=e;return 0;}
 *out=p;p->root->root_owner=out;return 1;
}
static int publish_leaf(struct ssx3_script_archive_publication *p,const char *name,
 const struct ssx3_native_archive_node *node,int root_leaf,int *error)
{
 struct ssx3_script_archive_record *entry=root_leaf?p->root:p->pending;
 if(!entry){entry=take_record(p->pool);if(!entry){*error=ENOSPC;return 0;}
  /* F3C50 links the new record before calling the actual leaf consumer. */
  p->pending=entry;*p->tail=entry;p->tail=&entry->next;
 }
 entry->leaf=1;entry->node=node;
 if(prefix(name,"scr")&&!entry->installed){
  if(!entry->key_captured){entry->key=*p->source_key;entry->key_captured=1;}
  if(!ssx3_script_program_publish(p->scripts,p->archive,node,(uint32_t)entry->key,error))return 0;
  entry->installed=1;
 }
 if(prefix(name,"snd")&&!entry->installed){
  int32_t effect_id;if(entry->type!=2){entry->type=2;entry->key=*p->source_key;}
  if(!ssx3_script_sound_resources_publish(p->sounds,entry->key,p->archive,node,&effect_id,error))return 0;
  entry->installed=1;
 }
 if(prefix(name,"anm")&&!entry->installed){
  struct ssx3_animation_asset_installation outcome;
  if(entry->type!=1){entry->type=1;entry->key=*p->source_key;}
  enum ssx3_animation_decode_result status=ssx3_animation_assets_install(p->animations,entry->key,node->bytes,node->size,&outcome);
  if(outcome.committed)entry->installed=1;
  if(status!=SSX3_ANIMATION_DECODE_OK){*error=outcome.native_error?outcome.native_error:status==SSX3_ANIMATION_DECODE_NOMEM?ENOMEM:EINVAL;return 0;}
 }
 if(!root_leaf)p->pending=NULL;return 1;
}
int ssx3_script_archive_publication_continue(struct ssx3_script_archive_publication *p,int *error)
{
 if(!p||!error)return 0;*error=0;if(p->closing){*error=EBUSY;return 0;}if(p->complete)return 1;
 if(p->root_leaf_pending){
  if(!publish_leaf(p,p->root_name,ssx3_native_owned_archive_root(p->archive),1,error))return 0;
  p->root_leaf_pending=0;
 }
 while(p->depth){
  struct frame *f=&p->stack[p->depth-1];
  if(f->next==f->node->count){--p->depth;continue;}
  const struct ssx3_native_archive_member *member=&f->node->members[f->next];
  if(member->node->collection){const struct ssx3_native_archive_node *child=member->node;
   int e=push(p,child);if(e){*error=e;return 0;}
   ++p->stack[p->depth-2].next;continue;
  }
  if(!publish_leaf(p,member->name,member->node,0,error)){
   fprintf(stderr,"SCRIPT_ARCHIVE_LEAF_ERROR name=%s key=%d error=%d bytes=%zu\n",member->name,*p->source_key,*error,member->node->size);return 0;
  }
  ++p->stack[p->depth-1].next;
 }
 p->complete=1;return 1;
}
static int remove_animation(struct ssx3_script_archive_publication *p,struct ssx3_script_archive_record *entry,int *error)
{
 if(entry->type!=1||entry->removal_done)return 1;
 struct ssx3_animation_asset_removal outcome;
 int success=ssx3_animation_assets_remove(p->animations,entry->key,&outcome);
 if(outcome.completed){entry->removal_done=1;if(!success&&outcome.native_error&&!p->close_error)p->close_error=outcome.native_error;}
 if(!success){*error=outcome.native_error?outcome.native_error:EBUSY;return 0;}return 1;
}
static int remove_leaf(struct ssx3_script_archive_publication *p,struct ssx3_script_archive_record *entry,int *error)
{
 if(!entry->leaf)return 1;
 if(entry->type==1)return remove_animation(p,entry,error);
 if(entry->type==2){if(entry->removal_done)return 1;int done=0;
  int e=ssx3_script_sound_resources_remove_continue(p->sounds,entry->key,&done);
  int first=ssx3_script_sound_resources_remove_error(p->sounds,entry->key);
  if(first&&!p->close_error)p->close_error=first;
  if(!done){*error=e?e:EBUSY;return 0;}
  entry->removal_done=1;if(e&&!p->close_error)p->close_error=e;return 1;}
 /* F7850 treats source type zero as script cleanup, including unknown names. */
 return ssx3_script_program_unpublish(p->scripts,entry->node,&entry->pending_script,error);
}
int ssx3_script_archive_publication_close_error(const struct ssx3_script_archive_publication *owner)
{return owner?owner->close_error:0;}
int ssx3_script_archive_publication_close_continue(struct ssx3_script_archive_publication **owner,int *done)
{
 if(!done)return EINVAL;*done=0;
 if(!owner||!*owner)return EINVAL;int error=0;struct ssx3_script_archive_publication *p=*owner;p->closing=1;
 while(p->first){struct ssx3_script_archive_record *entry=p->first;
  struct ssx3_script_archive_record *next=entry->next;
  if(!remove_leaf(p,entry,&error))return error?error:EBUSY;
  p->first=next;if(entry==p->pending)p->pending=NULL;return_record(p->pool,entry);
 }
 if(!remove_leaf(p,p->root,&error))return error?error:EBUSY;
 error=p->close_error;return_record(p->pool,p->root);ssx3_native_owned_archive_release(&p->archive);free(p->stack);free(p);*owner=NULL;*done=1;return error;
}
int ssx3_script_archive_publication_close(struct ssx3_script_archive_publication **owner,int *error)
{
 if(!error)return 0;int done=0;*error=ssx3_script_archive_publication_close_continue(owner,&done);return done&&!*error;
}
