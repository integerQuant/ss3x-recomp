#include "frontend/scenes/asset_release.h"
static int key(struct ssx3_menu_asset_release *a,struct ssx3_native_scene_lookup_key *out)
{
 if(!a->live_category||*a->live_category<0)return 0;
 int32_t id=a->identifiers[a->cursor].identifier;
 return ssx3_native_scene_lookup_key_admit(out,(uint32_t)*a->live_category,
                                          (uint32_t)id)==SSX3_SCENE_LOOKUP_OK;
}
static int release_entry(struct ssx3_menu_asset_release *a,int32_t index)
{
 if(!a->live_group||*a->live_group<0||*a->live_group>=10||index<0||index>=256)return 0;
 enum ssx3_scene_release result=ssx3_scene_asset_release(a->manager,
                                      (unsigned)*a->live_group,(unsigned)index);
 /* Source 72A30 returns immediately if a still-loading child is pending.
  * Its use-marker decrement already happened and 81550 continues. */
 return result!=SSX3_SCENE_RELEASE_ERROR;
}
enum ssx3_menu_asset_release_result ssx3_menu_asset_release_run(struct ssx3_menu_asset_release *a)
{
 if(!a||!a->live_group||!a->live_category)return SSX3_MENU_ASSETS_INVALID;
 if(a->failed)return SSX3_MENU_ASSETS_RELEASE_FAILED;
 /*81553–81561 return before resolving the manager, lookup or descriptor. */
 if(*a->live_group<0||*a->live_category<0)return SSX3_MENU_ASSETS_DONE;
 /* 81594 captures the descriptor's current count at release, after any
  * live profile reset. Keep it for a partially retired native operation. */
 if(a->live_count&&!a->cursor&&!a->phase&&!a->failed)a->count=*a->live_count;
 if(!a->manager||!a->lookup_owner||!*a->lookup_owner||
    (a->count&&!a->identifiers)||a->cursor>a->count||a->phase<0||a->phase>3)
  return SSX3_MENU_ASSETS_INVALID;
 while(a->cursor<a->count) {
  struct ssx3_native_scene_lookup_key k;
  if(!key(a,&k))return SSX3_MENU_ASSETS_INVALID;
  if(a->phase==0) {
   struct ssx3_native_scene_lookup *lookup=*a->lookup_owner;
   if(!lookup)return SSX3_MENU_ASSETS_INVALID;
   int32_t index=ssx3_native_scene_lookup_asset(lookup,&k);
   if(index>=0) {
    /* A native failure may occur after the real decrement. Do not retry it. */
    if(!release_entry(a,index)){a->failed=1;return SSX3_MENU_ASSETS_RELEASE_FAILED;}
    a->phase=1;
   } else a->phase=2;
  }
  if(a->phase==1) {
   if(!key(a,&k))return SSX3_MENU_ASSETS_INVALID;
   struct ssx3_native_scene_lookup *lookup=*a->lookup_owner;
   if(!lookup)return SSX3_MENU_ASSETS_INVALID;
   if(ssx3_native_scene_lookup_set_asset(lookup,&k,-1)!=SSX3_SCENE_LOOKUP_OK)
    return SSX3_MENU_ASSETS_INVALID;
   a->phase=2;
  }
  if(a->phase==2) {
   if(!key(a,&k))return SSX3_MENU_ASSETS_INVALID;
   struct ssx3_native_scene_lookup *lookup=*a->lookup_owner;
   if(!lookup)return SSX3_MENU_ASSETS_INVALID;
   int32_t index=ssx3_native_scene_lookup_secondary(lookup,&k);
   if(index>=0) {
    if(!release_entry(a,index)){a->failed=1;return SSX3_MENU_ASSETS_RELEASE_FAILED;}
    a->phase=3;
   } else {++a->cursor;a->phase=0;continue;}
  }
  if(!key(a,&k))return SSX3_MENU_ASSETS_INVALID;
  struct ssx3_native_scene_lookup *lookup=*a->lookup_owner;
  if(!lookup)return SSX3_MENU_ASSETS_INVALID;
  if(ssx3_native_scene_lookup_set_secondary(lookup,&k,-1)!=SSX3_SCENE_LOOKUP_OK)
   return SSX3_MENU_ASSETS_INVALID;
  ++a->cursor;a->phase=0;
 }
 return SSX3_MENU_ASSETS_DONE;
}
