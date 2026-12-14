#include "scripts/player_script_marker_scene.h"
#include <errno.h>
#include <stdlib.h>

int ssx3_player_script_marker_scene_load(struct ssx3_player_script_marker_load *op,
 struct ssx3_player_script_markers *markers,const struct ssx3_player_track_identifiers *ids,
 struct ssx3_world_resource_collection *collection,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op||!markers||!ids||!collection||!uses||(!bytes&&size))return 0;
 if(!op->pending.active){
  if(op->group||op->published)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(collection,uses,&op->pending,18,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->pending.collection!=collection||op->pending.uses!=uses||op->pending.selector!=selector)return 0;
 if(!op->pending.recorded&&!ssx3_world_resource_begin_publish(&op->pending))return 0;
 if(op->native_error)return 0;
 if(!size)op->empty=1;
 if(!op->group&&!op->empty){
  op->group=calloc(1,sizeof *op->group);if(!op->group){op->native_error=ENOMEM;return 0;}
  int e=ssx3_player_script_marker_group_open(op->group,bytes,size);if(e){op->native_error=e;return 0;}
 }
 if(!op->published){
  int e=ssx3_player_script_markers_publish(markers,ids,(uint8_t)selector,op->group);
  if(e){op->native_error=e;return 0;}op->published=1;
 }
 if(!ssx3_world_resource_finish_publish(&op->pending,op->group,op->empty))return 0;
 op->group=NULL;op->published=0;op->empty=0;op->native_error=0;return 1;
}
int ssx3_player_script_marker_scene_load_close(struct ssx3_player_script_marker_load *op,
 struct ssx3_player_script_markers *markers,const struct ssx3_player_track_identifiers *ids)
{
 if(!op||!markers||!ids)return 0;
 if(op->published){if(ssx3_player_script_markers_unpublish(markers,ids,(uint8_t)op->pending.selector))return 0;op->published=0;}
 if(op->group){ssx3_player_script_marker_group_close(op->group);free(op->group);op->group=NULL;}
 if(op->pending.active){if(op->pending.recorded){if(!ssx3_world_resource_abandon_recorded(&op->pending))return 0;}
  else ssx3_world_resource_abort(&op->pending);}
 op->native_error=0;op->empty=0;return 1;
}
int ssx3_player_script_marker_scene_retire(struct ssx3_player_script_marker_retirement *r,
 struct ssx3_player_script_markers *markers,const struct ssx3_player_track_identifiers *ids,
 struct ssx3_world_resource_collection *collection,struct ssx3_world_resource_uses *uses,unsigned index)
{
 if(!r||!markers||!ids||!collection||!uses)return 0;
 if(!r->active){
  const struct ssx3_world_resource_use *last=ssx3_world_uses_last(uses);
  if(!last||last->kind!=18||last->index!=index)return 0;
  void *removed=NULL;int empty=0;
  if(!ssx3_world_resource_release(collection,18,index,&removed,&empty))return 0;
  r->group=removed;r->uses=uses;r->identifier=last->collection;r->active=1;r->clear_table=(removed!=NULL)||empty;
 }
 if(r->uses!=uses)return 0;
 if(r->clear_table){if(ssx3_player_script_markers_unpublish(markers,ids,r->identifier))return 0;r->clear_table=0;}
 if(r->group){
  ssx3_player_script_marker_group_close(r->group);free(r->group);r->group=NULL;
 }
 if(!ssx3_world_uses_consume_last(uses))return 0;
 *r=(struct ssx3_player_script_marker_retirement){0};return 1;
}
