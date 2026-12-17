#include "frontend/equipment/bolt_equipment.h"
#include <limits.h>
#include "frontend/scenes/actor_update.h"
#include "scene/assets/release.h"
#include "frontend/scenes/mesh_builder.h"
#include "scene/particles/actions.h"
#include "scene/assets/queue.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

static int texture_key(const struct ssx3_menu_actor *actor,
 const struct ssx3_menu_asset_identifier *item,struct ssx3_native_scene_lookup_key *key)
{
 return ssx3_native_scene_lookup_key_admit(key,(uint32_t)actor->asset_category,
  (uint32_t)(int32_t)item->identifier)==SSX3_SCENE_LOOKUP_OK;
}

static enum ssx3_menu_texture_admission_result ssx3_menu_actor_admit_textures(
 struct ssx3_menu_actor *actor,const struct ssx3_bolt_equipment *equipment,
 struct ssx3_native_scene_lookup *lookup,struct ssx3_scene_asset_manager *manager,
 struct ssx3_renderer *renderer,
 struct ssx3_texture_load_outcome *outcome,int32_t *partial_texture)
{
 if(!actor||!equipment||!lookup||!manager||!renderer||!outcome||
    !partial_texture||!equipment->admitted||equipment->count>0x20d||
    actor->asset_group<0||actor->asset_group>=10||actor->asset_category<0)
  return SSX3_MENU_TEXTURE_INVALID;
 unsigned group=(unsigned)actor->asset_group;
 /* Readiness is checked across the whole live profile before any consume. */
 for(size_t i=0;i<equipment->count;i++) {
  struct ssx3_native_scene_lookup_key key;
  if(!texture_key(actor,&equipment->entries[i],&key))return SSX3_MENU_TEXTURE_INVALID;
  int32_t index=ssx3_native_scene_lookup_secondary(lookup,&key);
  if(index<0)continue;
  if(index>=256)return SSX3_MENU_TEXTURE_INVALID;
  if(manager->groups[group][index].state!=1)return SSX3_MENU_TEXTURE_WAIT;
 }
 unsigned char seen[256]={0};
 struct ssx3_scene_texture_cache cache;
 memcpy(cache.entries,actor->saved_textures,sizeof cache.entries);
 cache.count=actor->saved_texture_count;
 for(size_t i=0;i<equipment->count;i++) {
  const struct ssx3_menu_asset_identifier *item=&equipment->entries[i];
  struct ssx3_native_scene_lookup_key key;
  if(!texture_key(actor,item,&key))return SSX3_MENU_TEXTURE_FAILED;
  int32_t index=ssx3_native_scene_lookup_secondary(lookup,&key);
  if(index<0)continue;
  if(index>=256)return SSX3_MENU_TEXTURE_FAILED;
  struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
  if(entry->bytes&&!seen[index]) {
   int ok=ssx3_scene_ingest_texture_asset(manager,group,(unsigned)index,
      renderer,&cache,(item->attributes&0x10)!=0,outcome,partial_texture);
   memcpy(actor->saved_textures,cache.entries,sizeof cache.entries);
   actor->saved_texture_count=cache.count;
   if(!ok)return SSX3_MENU_TEXTURE_FAILED;
  }
  seen[index]=1;
  if(ssx3_scene_asset_release(manager,group,(unsigned)index)==SSX3_SCENE_RELEASE_ERROR) {
   /* The release already consumed its use marker; stop must not repeat it. */
   (void)ssx3_native_scene_lookup_set_secondary(lookup,&key,-1);
   return SSX3_MENU_TEXTURE_FAILED;
  }
  if(ssx3_native_scene_lookup_set_secondary(lookup,&key,-1)!=SSX3_SCENE_LOOKUP_OK)
   return SSX3_MENU_TEXTURE_FAILED;
 }
 return SSX3_MENU_TEXTURE_ADMITTED;
}

static int catalog_record(const struct ssx3_bolt_catalog *catalog,unsigned mode,
 int16_t identifier,size_t *record)
{
 struct ssx3_bolt_span span=catalog->primary[mode];
 if(span.first>catalog->record_count||span.count>catalog->record_count-span.first)
  return 0;
 for(size_t i=span.first;i<span.first+span.count;i++)
  if(catalog->records[i].equipment_id==identifier){*record=i;return 1;}
 return 0;
}

/* 81AE0 rebuilds the real visible group selection from active equipment. */
static int publish_equipment(struct ssx3_menu_actor *actor,
 const struct ssx3_bolt_equipment *equipment,const struct ssx3_bolt_catalog *catalog)
{
 struct ssx3_menu_mesh_scene *scene=actor->scene;
 if(!scene||!actor->auxiliary_c74)return 0;
 for(size_t i=0;i<scene->group_count;i++)memset(scene->groups[i].draw_enabled,0,4);
 scene->matrix_mask=0;
 for(size_t i=0;i<equipment->count;i++) {
  const struct ssx3_menu_asset_identifier *item=&equipment->entries[i];
  if(!(item->attributes&0x10))continue;
  size_t record;if(!catalog_record(catalog,(unsigned)actor->asset_group,item->identifier,&record))return 0;
  int group=catalog->details[record].scene_group;
  int variant=catalog->details[record].mesh_variant;
  if(group<0)continue;
  for(size_t g=0;g<scene->group_count;g++)if(scene->groups[g].sort_key==group) {
   if(variant<0||(size_t)variant>=scene->variant_count)return 0;
   scene->groups[g].selected_variant=(size_t)variant;
   memset(scene->groups[g].draw_enabled,1,4);
   scene->matrix_mask|=scene->groups[g].matrix_mask;break;
  }
 }
 ((struct ssx3_menu_particle_actions *)actor->auxiliary_c74)->enabled=1;
 return 1;
}

/* 71FA0 with the actual asynchronous+queued arguments used by 826B0. */
static int request_asset(struct ssx3_scene_asset_manager *manager,unsigned group,
 const char *path,int32_t related,int *error)
{
 int index=-1;
 /* This caller uses 71FA0's reset-age flag and therefore always queues. */
 return ssx3_scene_asset_request(manager,NULL,group,path,related,1,NULL,&index,error)?index:-1;
}

static int start_queue(const struct ssx3_menu_actor_update_inputs *,unsigned,int32_t,int *);
static int ssx3_menu_actor_request_assets(struct ssx3_menu_actor *actor,
 const struct ssx3_bolt_equipment *equipment,const struct ssx3_bolt_catalog *catalog,
 struct ssx3_native_scene_lookup *lookup,struct ssx3_scene_asset_manager *manager,
 const struct ssx3_menu_actor_update_inputs *in,int *error)
{
 if(error)*error=0;
 if(!actor||!equipment||!equipment->admitted||!catalog||!catalog->loaded||
    !lookup||!manager||!in||!error||actor->asset_group<0||actor->asset_group>=10||
    actor->asset_category<0||equipment->count>0x20d){if(error)*error=EINVAL;return 0;}
 unsigned mode=(unsigned)actor->asset_group;
 if(!actor->current_mode)for(size_t i=0;i<equipment->count;i++) {
  const struct ssx3_menu_asset_identifier *item=&equipment->entries[i];
  if(item->attributes&0x10)continue;
  struct ssx3_native_scene_lookup_key key;
  if(!texture_key(actor,item,&key)){*error=EINVAL;return 0;}
  int32_t index=ssx3_native_scene_lookup_asset(lookup,&key);
  if(index<0)continue;
  if(index>=256){*error=EINVAL;return 0;}
  enum ssx3_scene_release released=ssx3_scene_asset_release(manager,mode,(unsigned)index);
  if(ssx3_native_scene_lookup_set_asset(lookup,&key,-1)!=SSX3_SCENE_LOOKUP_OK){*error=EINVAL;return 0;}
  if(released==SSX3_SCENE_RELEASE_ERROR){*error=EIO;return 0;}
 }
 /* 81FB0 requests all models in nonzero mode, otherwise active equipment. */
 for(size_t i=0;i<equipment->count;i++) {
  const struct ssx3_menu_asset_identifier *item=&equipment->entries[i];
  struct ssx3_native_scene_lookup_key key;size_t record;
  if(!texture_key(actor,item,&key)){*error=EINVAL;return 0;}
  if(ssx3_native_scene_lookup_asset(lookup,&key)>=0)continue;
  if(!actor->current_mode&&!(item->attributes&0x10))continue;
  if(!catalog_record(catalog,mode,item->identifier,&record)){*error=EINVAL;return 0;}
  const char *path=catalog->details[record].names[5];if(!path)continue;
  int index=request_asset(manager,mode,path,8,error);if(index<0)return 0;
  actor->unindexed_asset_group=(int32_t)mode;actor->unindexed_asset_index=index;
  if(ssx3_native_scene_lookup_set_asset(lookup,&key,index)!=SSX3_SCENE_LOOKUP_OK){*error=ENOSPC;return 0;}
  actor->unindexed_asset_group=actor->unindexed_asset_index=-1;
 }
 if(!start_queue(in,mode,8,error))return 0;
 /* 81CB0 walks original catalog order and requests only active entries. */
 struct ssx3_bolt_span span=catalog->primary[mode];
 if(span.first>catalog->record_count||span.count>catalog->record_count-span.first){*error=EINVAL;return 0;}
 for(unsigned pass=0;pass<2;pass++) {
 if(pass==1)for(size_t r=span.first;r<span.first+span.count;r++) {
  int16_t id=catalog->records[r].equipment_id;
  if(id<0||(size_t)id>=equipment->reverse_count){*error=EINVAL;return 0;}
  int16_t position=equipment->reverse[id];
  if(position<0||(size_t)position>=equipment->count){*error=EINVAL;return 0;}
  const struct ssx3_menu_asset_identifier *item=&equipment->entries[position];
  struct ssx3_native_scene_lookup_key key;
  if(!texture_key(actor,item,&key)){*error=EINVAL;return 0;}
  int32_t index=ssx3_native_scene_lookup_secondary(lookup,&key);
  if(index<0||catalog->details[r].texture_match==6)continue;
  if(index>=256){*error=EINVAL;return 0;}
  enum ssx3_scene_release released=ssx3_scene_asset_release(manager,mode,(unsigned)index);
  if(ssx3_native_scene_lookup_set_secondary(lookup,&key,-1)!=SSX3_SCENE_LOOKUP_OK){*error=EINVAL;return 0;}
  if(released==SSX3_SCENE_RELEASE_ERROR){*error=EIO;return 0;}
 }
 for(size_t r=span.first;r<span.first+span.count;r++) {
  int16_t id=catalog->records[r].equipment_id;
  if(id<0||(size_t)id>=equipment->reverse_count){*error=EINVAL;return 0;}
  int16_t position=equipment->reverse[id];
  if(position<0||(size_t)position>=equipment->count){*error=EINVAL;return 0;}
  const struct ssx3_menu_asset_identifier *item=&equipment->entries[position];
  struct ssx3_native_scene_lookup_key key;
  if(!texture_key(actor,item,&key)){*error=EINVAL;return 0;}
  if(ssx3_native_scene_lookup_secondary(lookup,&key)>=0)continue;
  if(pass==0) {if(!actor->current_mode||catalog->details[r].texture_match!=6)continue;}
  else if(!(item->attributes&0x10))continue;
  char path[256];int found=ssx3_bolt_equipment_texture_path(equipment,catalog,mode,r,path);
  if(found<0){*error=EINVAL;return 0;}if(!found)continue;
  int index=request_asset(manager,mode,path,11,error);if(index<0)return 0;
  actor->unindexed_asset_group=(int32_t)mode;actor->unindexed_asset_index=index;
  if(ssx3_native_scene_lookup_set_secondary(lookup,&key,index)!=SSX3_SCENE_LOOKUP_OK){*error=ENOSPC;return 0;}
  actor->unindexed_asset_group=actor->unindexed_asset_index=-1;
 }
 }
 return start_queue(in,mode,11,error);
}

/* 81B90 -> 81CB0: retire non-special lookup loans before publishing the
 * new selection's real queued texture requests. Each lookup is cleared after
 * its actual marker decrement, including a consumed-error result. */
int ssx3_menu_actor_refresh_equipment(struct ssx3_menu_actor *actor,const struct ssx3_bolt_equipment *equipment,
 const struct ssx3_menu_actor_update_inputs *in,int *error)
{
 if(!error)return 0;*error=0;
 if(!actor||!equipment||!in||!in->characters||!in->lookup_owner||!*in->lookup_owner||!in->assets||
    !in->files||!in->file_priority||actor->asset_group<0||actor->asset_group>=10||
    actor->asset_category<0||actor->asset_category>=3){*error=EINVAL;return 0;}
 unsigned mode=(unsigned)actor->asset_group;
 const struct ssx3_bolt_catalog *catalog=equipment->catalog;
 if(!equipment->admitted||!catalog||!catalog->loaded){*error=EINVAL;return 0;}
 struct ssx3_bolt_span span=catalog->primary[mode];
 if(span.first>catalog->record_count||span.count>catalog->record_count-span.first){*error=EINVAL;return 0;}
 struct ssx3_native_scene_lookup *lookup=*in->lookup_owner;
 for(size_t n=span.first;n<span.first+span.count;n++){
  int32_t id=catalog->records[n].equipment_id;
  if(id<0||(size_t)id>=equipment->reverse_count){*error=EINVAL;return 0;}
  int16_t slot=equipment->reverse[id];if(slot<0||(size_t)slot>=equipment->count){*error=EINVAL;return 0;}
  struct ssx3_native_scene_lookup_key key;
  if(!texture_key(actor,&equipment->entries[slot],&key)){*error=EINVAL;return 0;}
  int32_t index=ssx3_native_scene_lookup_secondary(lookup,&key);
  if(index<0||catalog->details[n].texture_match==6)continue;
  if(index>=256){*error=EINVAL;return 0;}
  enum ssx3_scene_release released=ssx3_scene_asset_release(in->assets,mode,(unsigned)index);
  if(ssx3_native_scene_lookup_set_secondary(lookup,&key,-1)!=SSX3_SCENE_LOOKUP_OK){*error=EINVAL;return 0;}
  if(released==SSX3_SCENE_RELEASE_ERROR){*error=EIO;return 0;}
 }
 actor->state_flags[1]=0;actor->state_flags[3]=0;
 for(size_t n=span.first;n<span.first+span.count;n++){
  int32_t id=catalog->records[n].equipment_id;
  if(id<0||(size_t)id>=equipment->reverse_count){*error=EINVAL;return 0;}
  int16_t slot=equipment->reverse[id];if(slot<0||(size_t)slot>=equipment->count){*error=EINVAL;return 0;}
  const struct ssx3_menu_asset_identifier *item=&equipment->entries[slot];
  struct ssx3_native_scene_lookup_key key;if(!texture_key(actor,item,&key)){*error=EINVAL;return 0;}
  if(ssx3_native_scene_lookup_secondary(lookup,&key)>=0||!(item->attributes&0x10))continue;
  char path[256];int found=ssx3_bolt_equipment_texture_path(equipment,catalog,mode,n,path);
  if(found<0){*error=EINVAL;return 0;}if(!found)continue;
  int index=request_asset(in->assets,mode,path,11,error);if(index<0)return 0;
  actor->unindexed_asset_group=(int32_t)mode;actor->unindexed_asset_index=index;
  if(ssx3_native_scene_lookup_set_secondary(lookup,&key,index)!=SSX3_SCENE_LOOKUP_OK){*error=ENOSPC;return 0;}
  actor->unindexed_asset_group=actor->unindexed_asset_index=-1;
 }
 return start_queue(in,mode,11,error);
}

static enum ssx3_menu_texture_admission_result ssx3_menu_actor_admit_meshes(
 struct ssx3_menu_actor *actor,const struct ssx3_bolt_equipment *equipment,
 const struct ssx3_bolt_catalog *catalog,struct ssx3_native_scene_lookup *lookup,
 struct ssx3_scene_asset_manager *manager,int *error)
{
 if(error)*error=0;
 if(!actor||!actor->scene||!equipment||!equipment->admitted||!catalog||
    !catalog->loaded||!lookup||!manager||!error||!catalog->records||!catalog->details||
    equipment->count>0x20d||actor->asset_group<0||actor->asset_group>=10||actor->asset_category<0) {
  if(error)*error=EINVAL;return SSX3_MENU_TEXTURE_INVALID;
 }
 unsigned group=(unsigned)actor->asset_group;
 for(size_t i=0;i<equipment->count;i++) {
  struct ssx3_native_scene_lookup_key key;
  if(!texture_key(actor,&equipment->entries[i],&key)){*error=EINVAL;return SSX3_MENU_TEXTURE_INVALID;}
  int32_t index=ssx3_native_scene_lookup_asset(lookup,&key);
  if(index<0)continue;
  if(index>=256){*error=EINVAL;return SSX3_MENU_TEXTURE_INVALID;}
  if(manager->groups[group][index].state!=1)return SSX3_MENU_TEXTURE_WAIT;
 }
 for(size_t i=0;i<equipment->count;i++) {
  struct ssx3_native_scene_lookup_key key;
  if(!texture_key(actor,&equipment->entries[i],&key)){*error=EINVAL;return SSX3_MENU_TEXTURE_FAILED;}
  int32_t index=ssx3_native_scene_lookup_asset(lookup,&key);
  if(index<0)continue;
  if(index>=256){*error=EINVAL;return SSX3_MENU_TEXTURE_FAILED;}
  struct ssx3_scene_asset_entry *entry=&manager->groups[group][index];
  for(size_t j=i;j<equipment->count;j++) {
   const struct ssx3_menu_asset_identifier *item=&equipment->entries[j];
   if(!texture_key(actor,item,&key)){*error=EINVAL;return SSX3_MENU_TEXTURE_FAILED;}
   if(ssx3_native_scene_lookup_asset(lookup,&key)!=index)continue;
   if(entry->bytes) {
    size_t record;
    if(!catalog_record(catalog,group,item->identifier,&record)){*error=EINVAL;return SSX3_MENU_TEXTURE_FAILED;}
    const char *name=catalog->details[record].names[1];
    if(name) {
     int inserted=0;
     if(!ssx3_menu_mesh_builder_insert(actor->scene,entry,name,
       catalog->details[record].mesh_variant,&inserted,error))return SSX3_MENU_TEXTURE_FAILED;
    }
   }
   if(ssx3_scene_asset_release(manager,group,(unsigned)index)==SSX3_SCENE_RELEASE_ERROR) {
    (void)ssx3_native_scene_lookup_set_asset(lookup,&key,-1);
    *error=EIO;return SSX3_MENU_TEXTURE_FAILED;
   }
   if(ssx3_native_scene_lookup_set_asset(lookup,&key,-1)!=SSX3_SCENE_LOOKUP_OK) {
    *error=EINVAL;return SSX3_MENU_TEXTURE_FAILED;
   }
  }
 }
 return SSX3_MENU_TEXTURE_ADMITTED;
}

static int update_one(struct ssx3_menu_actor *,const struct ssx3_menu_actor_update_inputs *,int *);

/* A failed update may report an existing cache selector. Only a newly
 * allocated unpublished selector is a separate actor-owned cleanup loan. */
static void retain_partial_texture(struct ssx3_menu_actor *actor,int32_t selector)
{
 if(selector<0)return;
 for(size_t i=0;i<actor->saved_texture_count;i++)
  if(actor->saved_textures[i].selector==selector)return;
 actor->partial_texture_selector=selector;
}

static int start_queue(const struct ssx3_menu_actor_update_inputs *in,unsigned group,int32_t related,int *error)
{
 return ssx3_scene_asset_queue_start(in->assets,group,related,in->files,
     in->file_worker,in->file_priority,error);
}

static int begin_actor(struct ssx3_menu_actor *actor,const struct ssx3_menu_actor_update_inputs *in,int *error)
{
 static const uint32_t masks[10]={1,4,32,2,8,256,512,128,16,64};
 int32_t group=actor->requested_asset_group,category=actor->asset_category;
 uint8_t mode=actor->requested_mode;
 if(!actor->equipment_changed&&group==actor->asset_group&&mode==actor->current_mode)return 1;
 if(group<0||group>=10||category<0||category>=3){*error=EINVAL;return 0;}
 if(actor->asset_group>=0&&!ssx3_menu_actor_stop(actor,in->renderer)){*error=EIO;return 0;}
 struct ssx3_bolt_equipment *equipment=&in->characters->profiles[category][group].equipment;
 if(!equipment->admitted||!equipment->catalog){*error=EINVAL;return 0;}
 if(actor->catalog_loan){*error=EBUSY;return 0;}
 /* A failed new admission must remain stoppable even after a prior 82390. */
 if(actor->stop_phase==7){
  if(actor->retiring_scene||actor->retiring_auxiliary||actor->animation){*error=EBUSY;return 0;}
  actor->stop_phase=0;actor->loading_started=0;
 }
 if(equipment->catalog->borrowers==UINT_MAX){*error=EOVERFLOW;return 0;}
 actor->catalog_loan=equipment->catalog;++actor->catalog_loan->borrowers;
 actor->asset_group=group;actor->asset_category=category;actor->current_mode=mode;
 actor->draw_visible=0;actor->equipment_changed=0;
 actor->requested_asset_group=-1;actor->requested_mode=0;
 actor->activation_requested=(uint8_t)(actor->activation_requested||actor->effects_visible);
 actor->effects_visible=0;memset(actor->state_flags,0,4);
 memset(&actor->asset_release_storage,0,sizeof actor->asset_release_storage);
 actor->asset_release_storage.manager=in->assets;
 actor->asset_release_storage.lookup_owner=in->lookup_owner;
 actor->asset_release_storage.identifiers=equipment->entries;
 actor->asset_release_storage.count=equipment->count;
 actor->asset_release_storage.live_count=&equipment->count;
 actor->asset_release_storage.live_group=&actor->asset_group;
 actor->asset_release_storage.live_category=&actor->asset_category;
 actor->asset_release=&actor->asset_release_storage;
 if(!ssx3_menu_actor_prepare_particle_scene(actor,in->renderer)){fprintf(stderr,"character particle scene admission failed: group=%d category=%d\n",group,category);*error=EIO;return 0;}
 if(!ssx3_menu_actor_request_assets(actor,equipment,equipment->catalog,*in->lookup_owner,in->assets,in,error)){fprintf(stderr,"character asset request failed: group=%d category=%d error=%d file_status=%d file_native=%d\n",group,category,*error,in->assets->last_failure.status,in->assets->last_failure.native_error);return 0;}
 /* The original immediately performs the first admission attempt, then sets
  * the group-specific animation mask, even when all assets were already ready. */
 if(!update_one(actor,in,error))return 0;
 actor->animation_mask=masks[group];return 1;
}

/*826B0's direct New Game caller has already completed82390. It must
 * begin the actual load immediately, without81330's delayed-frame request. */
int ssx3_menu_actor_begin_after_stop(struct ssx3_menu_actor *actor,int32_t category,
 int32_t group,uint8_t mode,const struct ssx3_menu_actor_update_inputs *in,int *error)
{
 if(!error)return 0;*error=0;
 if(!actor||!in||actor->asset_group>=0||category<0||category>=3||group<0||group>=10){*error=EINVAL;return 0;}
 actor->asset_category=category;actor->requested_asset_group=group;actor->requested_mode=mode;
 return begin_actor(actor,in,error);
}

static int update_one(struct ssx3_menu_actor *actor,const struct ssx3_menu_actor_update_inputs *in,int *error)
{
 if(actor->draw_flags<0&&(actor->asset_group<0||actor->asset_group>=10))return 1;
 if(actor->draw_flags>=0&&in->frame_number<=actor->draw_flags&&!actor->effects_visible)return 1;
 if(!in->characters||!in->lookup_owner||!*in->lookup_owner||!in->assets||
    !in->files||!in->file_priority||!in->renderer||!in->textures||
    !in->environment||!in->zero_vector||!in->animation_catalog||!in->animation_process||
    !in->random){*error=EINVAL;return 0;}
 if(actor->draw_flags>=0) {
  if(in->frame_number>actor->draw_flags) {
   actor->draw_flags=-1;
   if(!begin_actor(actor,in,error))return 0;
  }
  goto continuation;
 }
 if(actor->asset_group<0||actor->asset_group>=10)return 1;
 if(actor->asset_category<0||actor->asset_category>=3){*error=EINVAL;return 0;}
 const struct ssx3_bolt_equipment *equipment=
  &in->characters->profiles[actor->asset_category][actor->asset_group].equipment;
 const struct ssx3_bolt_catalog *catalog=equipment->catalog;
 if(!equipment->admitted||!catalog){*error=EINVAL;return 0;}
 if(!actor->state_flags[2]) {
  enum ssx3_menu_texture_admission_result result=ssx3_menu_actor_admit_meshes(
   actor,equipment,catalog,*in->lookup_owner,in->assets,error);
  if(result==SSX3_MENU_TEXTURE_WAIT)goto continuation;
  if(result!=SSX3_MENU_TEXTURE_ADMITTED){if(!*error)*error=EIO;fprintf(stderr,"character mesh admission: result=%d error=%d group=%d category=%d\n",result,*error,actor->asset_group,actor->asset_category);return 0;}
  actor->state_flags[2]=1;goto continuation;
 }
 if(!actor->state_flags[1]) {
  int32_t partial=-1;
  enum ssx3_menu_texture_admission_result result=ssx3_menu_actor_admit_textures(
   actor,equipment,*in->lookup_owner,in->assets,in->renderer,&actor->texture_failure,&partial);
  if(result==SSX3_MENU_TEXTURE_WAIT)goto continuation;
  if(result!=SSX3_MENU_TEXTURE_ADMITTED){retain_partial_texture(actor,partial);*error=EIO;fprintf(stderr,"character texture admission: result=%d group=%d category=%d partial=%d\n",result,actor->asset_group,actor->asset_category,partial);return 0;}
  actor->state_flags[1]=1;
  if(!actor->state_flags[0]) {
   actor->state_flags[0]=1;actor->scene->separate_variants=1;
   partial=-1;
   enum ssx3_menu_actor_start_result started=ssx3_menu_actor_start(actor,in->renderer,in->textures,
    in->environment,in->zero_vector,in->animation_catalog,in->animation_process,
    in->random,&actor->texture_failure,&partial);
   if(started!=SSX3_MENU_ACTOR_READY){
     fprintf(stderr,"character actor start: result=%d group=%d category=%d partial=%d\n",started,actor->asset_group,actor->asset_category,partial);
     retain_partial_texture(actor,partial);*error=EIO;return 0;
    }
  }
  goto continuation;
 }
 if(actor->state_flags[2]&&actor->state_flags[1]&&actor->state_flags[0]&&!actor->state_flags[3]) {
  if(!publish_equipment(actor,equipment,catalog)){*error=EIO;fprintf(stderr,"character equipment publication: group=%d category=%d\n",actor->asset_group,actor->asset_category);return 0;}
  actor->state_flags[3]=1;
  actor->effects_visible=(uint8_t)(actor->activation_requested||actor->effects_visible);
  actor->activation_requested=0;
 }
continuation:
 if(actor->effects_visible&&!ssx3_menu_actor_update_particle_continuation(actor,in->renderer,
    in->animation_process,in->particles,in->animation_catalog,in->random)){*error=EIO;fprintf(stderr,"character animation/pose continuation: group=%d category=%d\n",actor->asset_group,actor->asset_category);return 0;}
 return 1;
}

int ssx3_menu_actor_pair_update(struct ssx3_menu_actor actors[2],
 const struct ssx3_menu_actor_update_inputs *in,int *error)
{
 if(error)*error=0;
 if(!actors||!in||!error){if(error)*error=EINVAL;return 0;}
 for(unsigned i=0;i<2;i++) {
  if(actors[i].update_failed){*error=EIO;return 0;}
  if(!update_one(&actors[i],in,error)){actors[i].update_failed=1;return 0;}
 }
 return 1;
}
