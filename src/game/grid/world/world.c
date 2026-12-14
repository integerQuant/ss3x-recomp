#include "physics/routes/ai_paths.h"
#include "grid/avalanche/owner.h"
#include "services/game/game_services.h"
#include "player/manager/manager.h"
#include "audio/process/sound_process.h"
#include "grid/world/occlusion_volume.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/process/game_loop.h"
#include "services/process/process_callbacks.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/frames/source.h"
#include <stdatomic.h>
#include <limits.h>
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "grid/world/collision_cache.h"
#include "grid/resources/metadata_parent.h"
#include "grid/world/world.h"
#include "grid/world/course_progress.h"
#include "scene/assets/refpack.h"
#include <errno.h>
#include "scene/settings/setting_actor.h"
#include "scene/patches/tile_registry.h"
#include <stdlib.h>
#include <string.h>

struct ssx3_grid_world_retirement {
 struct ssx3_grid_patch_retirement retirement;
 struct ssx3_player_script_marker_retirement marker_retirement;
 struct ssx3_grid_object * retiring_object;
 void * retiring_setting;
 uint8_t retiring_setting_layer;
 uint8_t retiring_setting_active;
 struct ssx3_patch_tile_asset * retiring_tile;
 uint32_t retiring_tile_selector;
 uint8_t retiring_tile_kind;
 uint8_t retiring_tile_active;
 uint8_t retiring_tile_detached;
 struct ssx3_grid_texture * retiring_texture;
 struct ssx3_grid_path * retiring_path;
 struct ssx3_grid_light * retiring_light;
 struct ssx3_grid_spatial_marker * retiring_spatial_marker;
 struct ssx3_grid_curve_instance * retiring_curve_instance;
 struct ssx3_grid_sound_resource * retiring_sound_resource;
 int sound_retirement_error;
 struct ssx3_grid_property_record * retiring_property;
 struct ssx3_grid_record12 * retiring_record12;
 struct ssx3_world_resource_uses * cleanup_uses;
};
struct setting_allocation {size_t size;unsigned char bytes[];};
struct normal_allocation {struct ssx3_renderer_grid_normals view;float values[][3];};
static uint32_t le32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void operation_error(struct ssx3_grid_world *w,int error)
{if(error&&!w->operation_error)w->operation_error=error;}
static void consumed_retirement_error(struct ssx3_grid_world *w,int error)
{
 if(error&&!w->close_error)w->close_error=error;
 if(error&&!w->consumed_retirement_error)w->consumed_retirement_error=error;
}
static struct ssx3_world_resource_collection *collection(struct ssx3_grid_world *w,uint32_t selector)
{
 unsigned category=(uint8_t)selector;
 if(category==255)return w->shared;
 return category<w->category_count?w->categories[category]:NULL;
}
static int patch_has_readers(const struct ssx3_grid_world *w,const struct ssx3_renderer_grid_patch *patch)
{
 if(!w||!w->world||!w->world->geometry_group||!patch)return 0;
 const struct ssx3_renderer_grid_cache *cache=(const void *)((const char *)w->world->geometry_group-
  offsetof(struct ssx3_renderer_grid_cache,group));
 return ssx3_renderer_grid_cache_key_has_readers(cache,patch->resource_key);
}
struct grid_scene_publish_call {struct ssx3_grid_world *grid;struct ssx3_render_world *world;struct ssx3_scene_spatial_owner *spatial;int result;};
static void grid_scene_publish_source(void *argument)
{
 struct grid_scene_publish_call *call=argument;struct ssx3_render_world *world=call->world;
 if(world->grid_scene||(world->scene_spatial&&world->scene_spatial!=call->spatial))return;
 world->grid_scene=&call->grid->scene;
 if(!world->scene_spatial){world->scene_spatial=call->spatial;call->grid->owns_spatial_publication=1;}
 call->result=1;
}
int ssx3_grid_world_open_borrowed_spatial(struct ssx3_grid_world *w,struct ssx3_render_world *world,
 struct ssx3_scene_spatial_owner *spatial,size_t categories,size_t groups)
{
 if(!w||!world||!spatial||spatial->world_owners==SIZE_MAX||w->world||categories>255||
    categories>SIZE_MAX/sizeof *w->categories||groups>SIZE_MAX/sizeof *w->groups)return 0;
 w->categories=categories?calloc(categories,sizeof *w->categories):NULL;
 if(categories&&!w->categories)return 0;
 w->groups=groups?calloc(groups,sizeof *w->groups):NULL;
 if(groups&&!w->groups){free(w->categories);w->categories=NULL;return 0;}
 w->danger_frame_borrowers=0;w->world=world;w->category_count=categories;w->group_count=groups;
 w->scene.categories=w->categories;w->scene.category_count=categories;
 struct grid_scene_publish_call call={.grid=w,.world=world,.spatial=spatial};int native=0;
 int joined=1;
 if(world->renderer)joined=ssx3_renderer_source_call(world->renderer,grid_scene_publish_source,&call,&native);
 else grid_scene_publish_source(&call);
 if(call.result){++spatial->world_owners;w->spatial_owner=spatial;}
 if(!joined){w->source_error=native?native:EIO;if(call.result)return 0;}
 if(!call.result){
  free(w->groups);free(w->categories);w->groups=NULL;w->categories=NULL;
  w->world=NULL;w->category_count=w->group_count=0;w->scene.categories=NULL;w->scene.category_count=0;return 0;
 }
 return 1;
}
int ssx3_grid_world_open(struct ssx3_grid_world *w,struct ssx3_render_world *world,size_t categories,size_t groups)
{
 if(!w)return 0;return ssx3_grid_world_open_borrowed_spatial(w,world,&w->spatial,categories,groups);
}
static int open_collection(struct ssx3_world_resource_collection **slot,
 const int16_t counts[SSX3_WORLD_RESOURCE_TYPES])
{
 if(!slot||*slot||!counts)return 0;
 struct ssx3_world_resource_collection *c=calloc(1,sizeof *c);if(!c)return 0;
 if(!ssx3_world_collection_open(c,counts)){free(c);return 0;}
 *slot=c;return 1;
}
int ssx3_grid_world_open_category(struct ssx3_grid_world *w,unsigned category,
 const int16_t counts[SSX3_WORLD_RESOURCE_TYPES])
{return w&&w->world&&!w->closing&&category<w->category_count&&open_collection(&w->categories[category],counts);}
int ssx3_grid_world_open_shared(struct ssx3_grid_world *w,const int16_t counts[SSX3_WORLD_RESOURCE_TYPES])
{return w&&w->world&&!w->closing&&open_collection(&w->shared,counts);}
int ssx3_grid_world_open_group(struct ssx3_grid_world *w,size_t group,size_t capacity)
{return w&&w->world&&!w->closing&&group<w->group_count&&ssx3_world_uses_open(&w->groups[group],capacity);}
struct category_publish_call {struct ssx3_grid_world *world;unsigned category;int result;};
static void category_publish_source(void *argument)
{
 struct category_publish_call *call=argument;struct ssx3_grid_world *w=call->world;
 if(!w->world->geometry_group)return;
 struct ssx3_renderer_grid_cache *cache=(void *)((char *)w->world->geometry_group-
  offsetof(struct ssx3_renderer_grid_cache,group));
 call->result=ssx3_renderer_grid_scene_open_category(cache,call->category,w->categories[call->category]);
}
int ssx3_grid_world_category_ready(struct ssx3_grid_world *w,unsigned category)
{
 if(!w||!w->world||w->closing||category>=w->category_count||!w->categories[category])return 0;
 struct category_publish_call call={.world=w,.category=category};int error=0;
 if(w->world->renderer){if(!ssx3_renderer_source_call(w->world->renderer,category_publish_source,&call,&error)){w->source_error=error?error:EIO;return 0;}}
 else category_publish_source(&call);
 return call.result;
}
/* 1A4AB0: return the section's actual blocks before freeing its collection.
 * Native queued readers and resource owners must already have retired. */
int ssx3_grid_world_close_category(struct ssx3_grid_world *w,unsigned category)
{
 if(w&&w->danger_frame_borrowers)return 0;
 if(!w||!w->world||!w->capacity||category>=w->category_count)return 0;
 if(w->cleanup_uses){const struct ssx3_world_resource_use *use=ssx3_world_uses_last(w->cleanup_uses);
  if(!use||use->collection==category)return 0;}
 struct ssx3_world_resource_collection *c=w->categories[category];
 if(c)for(unsigned k=0;k<SSX3_WORLD_RESOURCE_TYPES;k++)for(size_t i=0;i<c->count[k];i++)
  if(c->slots[k][i].references!=(uint8_t)c->slots[k][i].unpublished||c->slots[k][i].object||c->slots[k][i].empty)return 0;
 if(ssx3_grid_capacity_close_section(w->capacity,category))return 0;
 if(c){if(!ssx3_world_collection_close(c))return 0;free(c);w->categories[category]=NULL;}
 return 1;
}
int ssx3_grid_world_bind_settings(struct ssx3_grid_world *w,struct ssx3_scene_setting_actor *settings)
{
 if(!w||!w->world||w->closing||w->settings||!settings||!settings->world)return 0;
 w->settings=settings;return 1;
}
static struct ssx3_patch_tile_registry *tile_registry(struct ssx3_grid_world *w)
{return w&&w->world&&w->world->renderer&&w->world->renderer->owner?
 &w->world->renderer->owner->patch_tiles:NULL;}
static int tile_source_error(struct ssx3_grid_world *w,struct ssx3_patch_tile_registry *r)
{int error=r?r->source_error:0;if(error){if(!w->source_error)w->source_error=error;r->source_error=0;}return error;}
static int tile_publish(struct ssx3_patch_tile_registry *registry,uint8_t kind,uint32_t selector,
 struct ssx3_patch_tile_asset *tile,int *committed)
{return ssx3_patch_tile_publish_attempt(registry,selector,tile,kind!=23,committed);}
static int load_tile(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint8_t kind,uint32_t selector,const void *bytes,size_t size)
{
 struct ssx3_patch_tile_registry *registry=tile_registry(w);
 if(!registry||!registry->slots||!bytes)return 0;
 if(!op->tile.active){
  if(op->tile_owner||op->tile_published)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->tile,kind,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->tile.collection!=c||op->tile.uses!=uses||op->tile.kind!=kind||op->tile.selector!=selector)return 0;
 if(!op->tile.recorded&&!ssx3_world_resource_begin_publish(&op->tile))return 0;
 if(!op->tile_owner){
  struct ssx3_patch_tile_asset *tile=calloc(1,sizeof *tile);if(!tile)return 0;
  enum ssx3_patch_tile_decode_result result=kind==23?ssx3_patch_type23_decode(tile,bytes,size):
   ssx3_patch_type24_decode(tile,bytes,size);
  if(result!=SSX3_PATCH_TILE_OK){free(tile);return 0;}
  tile->owned_heap=1;op->tile_owner=tile;op->tile_selector=selector;op->tile_kind=kind;
  if(kind==23)op->tile_normal_selector=le32((const unsigned char *)bytes+12);
 }
 if(kind==23&&!op->tile_normal_resolved){
   struct ssx3_patch_tile_asset *tile=op->tile_owner;
   uint32_t normal_selector=op->tile_normal_selector;
   struct ssx3_world_resource_collection *normal_collection=collection(w,normal_selector);
   if(normal_collection){
    size_t index=normal_selector>>8;
    if(index>=normal_collection->count[26]||!normal_collection->slots[26]||
       normal_collection->slots[26][index].empty)return 0;
    struct ssx3_renderer_grid_normals *normals=normal_collection->slots[26][index].object;
    if(normals&&!ssx3_renderer_grid_normals_retain(normals))return 0;
    tile->related_normals=normals;
   }
   op->tile_normal_resolved=1;
 }
 if(!op->tile_published){
  int committed=0;int ok=tile_publish(registry,kind,selector,op->tile_owner,&committed);
  if(committed)op->tile_published=1;
  if(!ok){tile_source_error(w,registry);return 0;}
 }
 if(!ssx3_world_resource_finish_publish(&op->tile,op->tile_owner,0))return 0;
 op->tile_owner=NULL;op->tile_published=0;op->tile_normal_resolved=0;return 1;
}
static int load_setting(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!w->settings||(!bytes&&size)||(bytes&&!size)||size>SIZE_MAX-sizeof(struct setting_allocation))return 0;
 if(!op->setting.active){
  if(op->setting_owner||op->setting_published)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->setting,15,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
  op->setting_layer=(uint8_t)selector;op->setting_empty=!bytes;
 }else if(op->setting.collection!=c||op->setting.uses!=uses||
           op->setting.kind!=15||op->setting.selector!=selector||op->setting_empty!=(!bytes))return 0;
 if(!op->setting.recorded&&!ssx3_world_resource_begin_publish(&op->setting))return 0;
 if(!op->setting_empty&&!op->setting_owner){
  struct setting_allocation *owner=malloc(sizeof *owner+size);if(!owner)return 0;
  owner->size=size;memcpy(owner->bytes,bytes,size);op->setting_owner=owner;
 }
 if(!op->setting_published){
  struct setting_allocation *owner=op->setting_owner;
  if(!ssx3_scene_setting_actor_transfer(w->settings,op->setting_layer,
      owner?owner->bytes:NULL,owner?owner->size:0))return 0;
  op->setting_published=1;
 }
 if(!ssx3_world_resource_finish_publish(&op->setting,op->setting_owner,op->setting_empty))return 0;
 op->setting_owner=NULL;op->setting_published=0;op->setting_empty=0;return 1;
}
static int load_normals(struct ssx3_grid_world_load *op,struct ssx3_world_resource_collection *c,
 struct ssx3_world_resource_uses *uses,uint32_t selector,const void *bytes,size_t size)
{
 if(!op->normals.active){
  if(op->normal_owner)return 0;
  enum ssx3_world_claim_result result=ssx3_world_resource_claim(c,uses,&op->normals,26,selector);
  if(result==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(result!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->normals.collection!=c||op->normals.uses!=uses||op->normals.selector!=selector)return 0;
 if(!op->normals.recorded&&!ssx3_world_resource_begin_publish(&op->normals))return 0;
 if(!op->normal_owner){
  if((size%sizeof(float[3]))||(!bytes&&size)||size>SIZE_MAX-sizeof(struct normal_allocation))return 0;
  struct normal_allocation *a=malloc(sizeof *a+size);if(!a)return 0;
  if(size)memcpy(a->values,bytes,size);
  a->view.vectors=a->values;a->view.count=size/sizeof(float[3]);a->view.references=1;op->normal_owner=&a->view;
 }
 if(!ssx3_world_resource_finish_publish(&op->normals,op->normal_owner,0))return 0;
 op->normal_owner=NULL;return 1;
}
static int load_material(struct ssx3_grid_world_load *op,struct ssx3_world_resource_collection *c,
 struct ssx3_world_resource_uses *uses,uint32_t selector,const void *bytes,size_t size)
{
 if(!op->material.active){
  if(op->material_owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->material,0,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->material.collection!=c||op->material.uses!=uses||op->material.selector!=selector)return 0;
 if(!op->material.recorded&&!ssx3_world_resource_begin_publish(&op->material))return 0;
 if(!op->material_owner){
  struct ssx3_patch_material *m=calloc(1,sizeof *m);if(!m)return 0;
  if(!ssx3_patch_material_open(m,bytes,size)){free(m);return 0;}op->material_owner=m;
 }
 if(!ssx3_world_resource_finish_publish(&op->material,&op->material_owner->binding,0))return 0;
 op->material_owner->published=1;op->material_owner=NULL;return 1;
}
static int load_texture(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint8_t kind,uint32_t selector,const void *bytes,size_t size,uint16_t texture_base)
{
 if(!op->texture.active){
  if(op->texture_owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->texture,kind,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->texture.collection!=c||op->texture.uses!=uses||
          op->texture.kind!=kind||op->texture.selector!=selector)return 0;
 if(!op->texture.recorded&&!ssx3_world_resource_begin_publish(&op->texture))return 0;
 if(!op->texture_owner){
  struct ssx3_grid_texture *o=calloc(1,sizeof *o);if(!o)return 0;
  op->texture_owner=o;
  if(!ssx3_grid_texture_open(o,w->world->renderer,kind,selector,texture_base,bytes,size))return 0;
 }
 if(!op->texture_owner->ready)return 0;
 if(!ssx3_world_resource_finish_publish(&op->texture,op->texture_owner,0))return 0;
 op->texture_owner=NULL;return 1;
}
static struct ssx3_patch_material *find_material(struct ssx3_grid_world *w,const struct ssx3_patch_binding *binding)
{
 for(size_t k=0;k<=w->category_count;k++){
  struct ssx3_world_resource_collection *c=k==w->category_count?w->shared:w->categories[k];
  if(!c||!c->slots[0])continue;
  for(size_t i=0;i<c->count[0];i++)if(c->slots[0][i].object==binding)return (void *)binding;
 }
 return NULL;
}
static int load_model(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op->model.active){
  if(op->model_owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->model,2,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->model.collection!=c||op->model.uses!=uses||op->model.selector!=selector)return 0;
 if(!op->model.recorded&&!ssx3_world_resource_begin_publish(&op->model))return 0;
 if(!op->model_owner){
  struct ssx3_patch_model_asset *m=calloc(1,sizeof *m);if(!m)return 0;
  struct ssx3_patch_world_sections sections={0};
  for(size_t i=0;i<w->category_count;i++)sections.section[i]=w->categories[i];
  sections.section[255]=w->shared;
  if(ssx3_patch_model_decode(m,bytes,size,&sections,tile_registry(w),w->world->identity_matrix)!=SSX3_PATCH_MODEL_OK){free(m);return 0;}
  if(m->binding_count){m->material_owners=calloc(m->binding_count,sizeof *m->material_owners);
   if(!m->material_owners){ssx3_patch_model_close(m);free(m);return 0;}}
  for(size_t i=0;i<m->binding_count;i++)if(m->bindings[i]){
   struct ssx3_patch_material *a=find_material(w,m->bindings[i]);
   if(!a||a->model_references==SIZE_MAX){ssx3_patch_model_close(m);free(m);return 0;}
   ++a->model_references;m->material_owners[m->material_owner_count++]=a;
  }
  m->model.asset_owner=m;op->model_owner=m;
 }
 if(!ssx3_world_resource_finish_publish(&op->model,op->model_owner,0))return 0;
 op->model_owner=NULL;return 1;
}
int ssx3_grid_world_bind_backend(struct ssx3_grid_world *w,struct ssx3_grid_backend_context *backend)
{if(!w||!w->world||w->closing||!backend||w->backend_context)return 0;w->backend_context=backend;return 1;}
static int load_object(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op->object.active){
  if(op->object_owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->object,3,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->object.collection!=c||op->object.uses!=uses||op->object.selector!=selector)return 0;
 if(!op->object.recorded&&!ssx3_world_resource_begin_publish(&op->object))return 0;
 if(!w->backend_context||!bytes||size<160)return 0;
 if(!op->object_owner){
  uint32_t model_selector=le32((const unsigned char *)bytes+0x80);
  unsigned category=(uint8_t)model_selector;size_t index=model_selector>>8;
  if(category>=w->category_count||!w->categories[category]||
     index>=w->categories[category]->count[2]||!w->categories[category]->slots[2])return 0;
  struct ssx3_patch_model_asset *model=w->categories[category]->slots[2][index].object;
  if(!model)return 0;
  op->object_owner=calloc(1,sizeof *op->object_owner);if(!op->object_owner)return 0;
  if(!ssx3_grid_object_open(op->object_owner,bytes,size,model,w->backend_context,tile_registry(w),w->spatial_owner))return 0;
 }
 if(!op->object_owner->registered)return 0;
 if(!ssx3_world_resource_finish_publish(&op->object,op->object_owner,0))return 0;
 op->object_owner=NULL;return 1;
}
int ssx3_grid_world_bind_course_progress(struct ssx3_grid_world *w,struct ssx3_course_progress *owner)
{if(!w||!w->world||w->closing||!owner||w->course_progress)return 0;w->course_progress=owner;return 1;}
int ssx3_grid_world_bind_script_markers(struct ssx3_grid_world *w,struct ssx3_player_script_markers *markers,
 const struct ssx3_player_track_identifiers *identifiers)
{if(!w||!w->world||w->closing||!markers||!identifiers||w->script_markers)return 0;
 w->script_markers=markers;w->script_identifiers=identifiers;return 1;}
int ssx3_grid_world_unbind_script_markers(struct ssx3_grid_world *w)
{
 if(!w||!w->world||!w->script_markers)return EINVAL;
 if(w->close_retirements||w->marker_retirement.active||(w->stream_load&&w->stream_load->marker.pending.active))return EBUSY;
 for(size_t i=0;i<=w->category_count;i++){
  struct ssx3_world_resource_collection *c=i==w->category_count?w->shared:w->categories[i];
  if(!c||!c->slots[18])continue;
  for(size_t j=0;j<c->count[18];j++)if(c->slots[18][j].references)return EBUSY;
 }
 w->script_markers=NULL;w->script_identifiers=NULL;return 0;
}

int ssx3_grid_world_bind_metadata_parent(struct ssx3_grid_world *w,struct ssx3_grid_metadata_parent *parent)
{if(!w||!w->world||w->closing||!parent||parent->world!=w||w->metadata_parent)return 0;w->metadata_parent=parent;return 1;}
static int load_record16(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op->record16.active){
  if(op->record16_owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->record16,16,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->record16.collection!=c||op->record16.uses!=uses||op->record16.selector!=selector)return 0;
 if(!op->record16.recorded&&!ssx3_world_resource_begin_publish(&op->record16))return 0;
 if(op->record16_error)return 0;
 if(!w->metadata_parent){op->record16_error=ENODEV;return 0;}
 if(!op->record16_owner){op->record16_owner=calloc(1,sizeof *op->record16_owner);if(!op->record16_owner){op->record16_error=ENOMEM;return 0;}}
 if(!op->record16_owner->ready){int e=ssx3_grid_record16_open(op->record16_owner,w->metadata_parent,(uint8_t)selector,bytes,size);
  if(e){op->record16_error=e;return 0;}}
 if(!op->record16_owner->size){
  if(!ssx3_world_resource_finish_publish(&op->record16,NULL,1))return 0;
  ssx3_grid_record16_close(op->record16_owner);free(op->record16_owner);
 }else if(!ssx3_world_resource_finish_publish(&op->record16,op->record16_owner,0))return 0;
 op->record16_owner=NULL;op->record16_error=0;return 1;
}
int ssx3_grid_world_bind_collision_cache(struct ssx3_grid_world *w,struct ssx3_grid_collision_cache *cache)
{
 if(!w||!w->world||w->closing||!cache||!cache->ready||w->collision_cache||cache->world_borrowers==SIZE_MAX)return 0;
 ++cache->world_borrowers;w->collision_cache=cache;return 1;
}
static int load_record12(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op->record12.active){
  if(op->record12_owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->record12,12,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->record12.collection!=c||op->record12.uses!=uses||op->record12.selector!=selector)return 0;
 if(!op->record12.recorded&&!ssx3_world_resource_begin_publish(&op->record12))return 0;
 if(!bytes||size<16)return 0;
 if(!op->record12_owner){
  op->record12_owner=calloc(1,sizeof *op->record12_owner);if(!op->record12_owner)return 0;
  int e=ssx3_grid_record12_open_with_context(op->record12_owner,selector,w->collision_cache,bytes,size);
  if(e){op->record12_error=e;return 0;}
 }
 if(!op->record12_owner->ready)return 0;
 if(!ssx3_world_resource_finish_publish(&op->record12,op->record12_owner,0))return 0;
 op->record12_owner->published=1;op->record12_owner=NULL;op->record12_error=0;return 1;
}
static int load_path(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op->path.active){
  if(op->path_owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->path,8,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->path.collection!=c||op->path.uses!=uses||op->path.selector!=selector)return 0;
 if(!op->path.recorded&&!ssx3_world_resource_begin_publish(&op->path))return 0;
 if(!bytes||size<0x30)return 0;
 if(!op->path_owner){
  op->path_owner=calloc(1,sizeof *op->path_owner);if(!op->path_owner)return 0;
  ssx3_grid_path_initialize_owned(op->path_owner);
  if(!ssx3_grid_path_open(op->path_owner,bytes,size,w->spatial_owner))return 0;
 }
 if(!op->path_owner->ready)return 0;
 if(!ssx3_world_resource_finish_publish(&op->path,op->path_owner,0))return 0;
 op->path_owner=NULL;return 1;
}
/* 12B30 borrows the process singleton and real section/category owner. */
int ssx3_grid_world_bind_ai_paths(struct ssx3_grid_world *w,struct ssx3_native_game_process_context *p,
 struct ssx3_game_services_owner *services,const struct ssx3_player_track_identifiers *ids,struct ssx3_player_manager *manager)
{
 if(!w||!w->world||w->closing||w->ai_paths||!p||!p->bound||!services||!ids)return EINVAL;
 if(p->ai_paths.retiring)return EBUSY;
 if(p->ai_paths.world_borrowers==UINT_MAX)return EOVERFLOW;
 if(manager&&(!manager->constructed||!p->gameplay||p->gameplay->players!=manager))return EINVAL;
 if(manager&&manager->ai_paths_world_borrowers==UINT_MAX)return EOVERFLOW;
 if(manager)++manager->ai_paths_world_borrowers;
 ++p->ai_paths.world_borrowers;w->ai_paths=&p->ai_paths;w->track_process=p;w->track_services=services;
 w->track_identifiers=ids;w->track_manager=manager;return 0;
}
int ssx3_grid_world_attach_track_manager(struct ssx3_grid_world *w,struct ssx3_player_manager *m)
{
 if(!w||!w->world||w->closing||!w->ai_paths||!w->track_process||!m||!m->constructed||
    !w->track_process->gameplay||w->track_process->gameplay->players!=m)return EINVAL;
 if(!w->track_process->callbacks||!ssx3_process_callbacks_is_actor(w->track_process->callbacks))return EPERM;
 if(w->track_pending||w->ai_paths->replacing||w->ai_paths->retiring||w->track_manager||w->ai_paths->manager||m->ai_paths)return EBUSY;
 if(m->ai_paths_world_borrowers==UINT_MAX)return EOVERFLOW;
 w->track_manager=m;w->ai_paths->manager=m;m->ai_paths=w->ai_paths;++m->ai_paths_world_borrowers;return 0;
}
int ssx3_grid_world_detach_track_manager(struct ssx3_grid_world *w,struct ssx3_player_manager *m)
{
 if(!w||!m||!w->ai_paths||w->track_manager!=m||m->ai_paths!=w->ai_paths||
    w->ai_paths->manager!=m||!m->ai_paths_world_borrowers)return EINVAL;
 if(!w->track_process||!w->track_process->callbacks||!ssx3_process_callbacks_is_actor(w->track_process->callbacks))return EPERM;
 if(w->track_pending||w->ai_paths->replacing||m->player_count||m->populated_init.stage)return EBUSY;
 int e=ssx3_ai_paths_detach_manager(w->ai_paths,m);if(e)return e;
 --m->ai_paths_world_borrowers;w->track_manager=NULL;return 0;
}
int ssx3_grid_world_unbind_ai_paths(struct ssx3_grid_world *w)
{
 if(!w||!w->ai_paths)return EINVAL;
 if(w->close_retirements||w->track_pending||w->ai_paths->replacing)return EBUSY;
 for(size_t i=0;i<=w->category_count;i++){
  struct ssx3_world_resource_collection *c=i==w->category_count?w->shared:w->categories[i];
  if(!c||!c->slots[14])continue;
  for(size_t j=0;j<c->count[14];j++)if(c->slots[14][j].references)return EBUSY;
 }
 if(!w->ai_paths->world_borrowers)return EINVAL;
 if(w->track_manager){if(!w->track_manager->ai_paths_world_borrowers)return EINVAL;--w->track_manager->ai_paths_world_borrowers;}
 --w->ai_paths->world_borrowers;w->ai_paths=NULL;w->track_process=NULL;w->track_services=NULL;
 w->track_identifiers=NULL;w->track_manager=NULL;return 0;
}
struct ssx3_grid_ai_path_record {unsigned accepted;};
static int load_ai_paths(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 /* An unpublished partial Human is not included in Manager player_count;
  * do not free its track backing during its serialized constructor. */
 if(w->track_manager&&w->track_manager->populated_init.stage){op->track_error=EBUSY;return 0;}
 if(!op->track.active){
  if(op->track_record)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->track,14,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->track.collection!=c||op->track.uses!=uses||op->track.selector!=selector)return 0;
 if(!op->track_counted){if(w->track_pending==SIZE_MAX){op->track_error=EOVERFLOW;return 0;}++w->track_pending;op->track_counted=1;}
 if(!op->track.recorded&&!ssx3_world_resource_begin_publish(&op->track))return 0;
 if(!w->ai_paths||!w->track_process||!w->track_services||!w->track_identifiers){op->track_error=ENODEV;return 0;}
 if(!op->track_started){
  int accepted=0;op->track_error=ssx3_ai_paths_select(w->track_identifiers,w->track_services,
   &w->track_process->game_mode.selection,selector,&accepted);if(op->track_error)return 0;
  if(accepted&&!size){op->track_error=EOPNOTSUPP;return 0;}
  if(size){struct ssx3_grid_ai_path_record *r=calloc(1,sizeof *r);if(!r){op->track_error=ENOMEM;return 0;}
   r->accepted=accepted;op->track_record=r;}
  if(accepted){
   if(!bytes){op->track_error=EINVAL;return 0;}
   unsigned char *copy=malloc(size);if(!copy){op->track_error=ENOMEM;return 0;}memcpy(copy,bytes,size);
   op->track_started=2;op->track_error=ssx3_ai_paths_replace(w->ai_paths,w->track_manager,
    &w->track_process->player,&copy,size);free(copy);
   if(op->track_error)return 0;
  }
  op->track_started=3;
 }else if(op->track_started==2){
  if(!w->ai_paths->replacing)return 0;
  op->track_error=ssx3_ai_paths_continue(w->ai_paths);if(op->track_error)return 0;op->track_started=3;
 }
 if(!ssx3_world_resource_finish_publish(&op->track,op->track_record,!size))return 0;
 op->track_record=NULL;op->track_started=op->track_counted=0;--w->track_pending;op->track_error=0;return 1;
}
int ssx3_grid_world_bind_sound(struct ssx3_grid_world *w,struct ssx3_native_sound_process *sound)
{
 if(!w||!w->world||w->closing||w->sound_process||!sound)return EINVAL;
 if(sound->world&&sound->world!=w->world)return EINVAL;
 int committed=0;int e=ssx3_native_sound_process_acquire_world_resource_attempt(sound,&committed);
 if(committed)w->sound_process=sound;return e;
}
int ssx3_grid_world_unbind_sound(struct ssx3_grid_world *w)
{
 if(!w||!w->world||!w->sound_process)return EINVAL;
 if(w->close_retirements||w->retiring_sound_resource||w->sound_pending||(w->stream_load&&w->stream_load->sound.active))return EBUSY;
 for(size_t i=0;i<=w->category_count;i++){
  struct ssx3_world_resource_collection *c=i==w->category_count?w->shared:w->categories[i];
  if(!c||!c->slots[20])continue;
  for(size_t j=0;j<c->count[20];j++)if(c->slots[20][j].references)return EBUSY;
 }
 int committed=0;int e=ssx3_native_sound_process_release_world_resource_attempt(w->sound_process,&committed);
 if(committed){w->sound_process=NULL;consumed_retirement_error(w,e);}return e;
}
static int load_sound_resource(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op->sound.active){if(op->sound_owner)return 0;enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->sound,20,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->sound.collection!=c||op->sound.uses!=uses||op->sound.selector!=selector)return 0;
 if(!op->sound_counted){if(w->sound_pending==SIZE_MAX){op->sound_error=EOVERFLOW;return 0;}++w->sound_pending;op->sound_counted=1;}
 if(!op->sound.recorded&&!ssx3_world_resource_begin_publish(&op->sound))return 0;
 if(op->sound_error)return 0;if(!w->sound_process){op->sound_error=ENODEV;return 0;}
 if(!op->sound_owner){op->sound_error=ssx3_grid_sound_resource_open(&op->sound_owner,w->sound_process,selector,bytes,size);if(op->sound_error)return 0;}
 if(!op->sound_owner->ready||!ssx3_world_resource_finish_publish(&op->sound,op->sound_owner,0))return 0;
 op->sound_owner=NULL;--w->sound_pending;op->sound_counted=0;return 1;
}
static int load_curve(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op->curve.active){if(op->curve_owner)return 0;enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->curve,4,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->curve.collection!=c||op->curve.uses!=uses||op->curve.selector!=selector)return 0;
 if(!op->curve.recorded&&!ssx3_world_resource_begin_publish(&op->curve))return 0;
 if(!op->curve_owner&&!ssx3_grid_curve_resource_open(&op->curve_owner,bytes,size,w->world->identity_matrix))return 0;
 if(!op->curve_owner->ready||!ssx3_world_resource_finish_publish(&op->curve,op->curve_owner,0))return 0;op->curve_owner=NULL;return 1;
}
static int load_curve_instance(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op->curve_instance.active){if(op->curve_instance_owner)return 0;enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->curve_instance,5,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->curve_instance.collection!=c||op->curve_instance.uses!=uses||op->curve_instance.selector!=selector)return 0;
 if(!op->curve_instance.recorded&&!ssx3_world_resource_begin_publish(&op->curve_instance))return 0;
 if(!op->curve_instance_owner){if(!bytes||size<0x90)return 0;const unsigned char *p=bytes;
  uint32_t key=(uint32_t)p[0x64]|(uint32_t)p[0x65]<<8|(uint32_t)p[0x66]<<16|(uint32_t)p[0x67]<<24;
  struct ssx3_world_resource_collection *target=collection(w,key);size_t index=key>>8;struct ssx3_grid_curve_resource *curve=NULL;
  if(target){if(!target->slots[4]||index>=target->count[4]||target->slots[4][index].empty)return 0;curve=target->slots[4][index].object;}
  if(!ssx3_grid_curve_instance_open(&op->curve_instance_owner,bytes,size,curve,w->spatial_owner))return 0;
 }
 if(!op->curve_instance_owner->ready||!ssx3_world_resource_finish_publish(&op->curve_instance,op->curve_instance_owner,0))return 0;op->curve_instance_owner=NULL;return 1;
}
static int load_spatial_marker(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op->spatial_marker.active){if(op->spatial_marker_owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->spatial_marker,7,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->spatial_marker.collection!=c||op->spatial_marker.uses!=uses||op->spatial_marker.selector!=selector)return 0;
 if(!op->spatial_marker.recorded&&!ssx3_world_resource_begin_publish(&op->spatial_marker))return 0;
 if(!op->spatial_marker_owner&&!ssx3_grid_spatial_marker_open(&op->spatial_marker_owner,bytes,size,w->spatial_owner))return 0;
 if(!op->spatial_marker_owner->ready)return 0;
 if(!ssx3_world_resource_finish_publish(&op->spatial_marker,op->spatial_marker_owner,0))return 0;
 op->spatial_marker_owner=NULL;return 1;
}
static int load_light(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op->light.active){
  if(op->light_owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->light,6,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;
  if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->light.collection!=c||op->light.uses!=uses||op->light.selector!=selector)return 0;
 if(!op->light.recorded&&!ssx3_world_resource_begin_publish(&op->light))return 0;
 if(!op->light_owner&&!ssx3_grid_light_open(&op->light_owner,bytes,size,w->spatial_owner))return 0;
 if(!op->light_owner->ready)return 0;
 if(!ssx3_world_resource_finish_publish(&op->light,op->light_owner,0))return 0;
 op->light_owner=NULL;return 1;
}
int ssx3_grid_world_bind_property_caches(struct ssx3_grid_world *w,struct ssx3_grid_property_caches *c)
{if(!w||!w->world||w->closing||!c||w->property_caches)return 0;w->property_caches=c;return 1;}
static int load_property(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 if(!op->property.active){
  if(op->property_owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->property,13,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->property.collection!=c||op->property.uses!=uses||op->property.selector!=selector)return 0;
 if(!op->property.recorded&&!ssx3_world_resource_begin_publish(&op->property))return 0;
 if(op->property_error)return 0;
 if(!bytes)return ssx3_world_resource_finish_publish(&op->property,NULL,1);
 if(!w->property_caches){op->property_error=ENODEV;return 0;}
 if(!op->property_owner){int e=ssx3_grid_property_open(&op->property_owner,w,w->property_caches,bytes,size);
  if(e){op->property_error=e;return 0;}}
 if(!op->property_owner->ready)return 0;
 if(!ssx3_world_resource_finish_publish(&op->property,op->property_owner,0))return 0;
 op->property_owner=NULL;op->property_error=0;return 1;
}
static struct ssx3_grid_occlusion_owner *world_occlusion(struct ssx3_grid_world *w)
{
 struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
 struct ssx3_native_gameplay_state *g=p?p->gameplay:NULL;
 if(!g||!g->world||&g->world->parent.grid.world!=w)return NULL;
 return g->occlusion;
}
static int load_occlusion(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 struct ssx3_world_resource_collection *c,struct ssx3_world_resource_uses *uses,
 uint32_t selector,const void *bytes,size_t size)
{
 struct ssx3_grid_occlusion_owner *owner=world_occlusion(w);if(!owner)return 0;
 if(!op->occlusion.active){if(op->occlusion_owner)return 0;
  enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,uses,&op->occlusion,11,selector);
  if(claim==SSX3_WORLD_CLAIM_EXISTING)return 1;if(claim!=SSX3_WORLD_CLAIM_NEW)return 0;
 }else if(op->occlusion.collection!=c||op->occlusion.uses!=uses||op->occlusion.selector!=selector)return 0;
 if(!op->occlusion.recorded&&!ssx3_world_resource_begin_publish(&op->occlusion))return 0;
 if(!op->occlusion_owner&&ssx3_grid_occlusion_open(owner,&op->occlusion_owner,bytes,size))return 0;
 if(!ssx3_world_resource_finish_publish(&op->occlusion,op->occlusion_owner,0))return 0;
 op->occlusion_owner=NULL;return 1;
}
int ssx3_grid_world_load(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op,
 size_t group,uint8_t kind,uint32_t selector,const void *bytes,size_t size,uint16_t texture_base)
{
 if(!w||!w->world||w->closing||!op||group>=w->group_count)return 0;
 struct ssx3_world_resource_collection *c=collection(w,selector);if(!c)return 0;
 if(kind!=14&&(op->track.active||op->track_record))return 0;
 if(kind==14){
  if(op->avalanche.pending.active||op->avalanche.owner||op->trigger.pending.active||op->trigger.owner||
     op->marker.pending.active||op->marker.group||op->marker.published||op->course.pending.active||op->course.record||
     op->property.active||op->property_owner||op->light.active||op->light_owner||op->spatial_marker.active||op->spatial_marker_owner||
     op->curve.active||op->curve_owner||op->curve_instance.active||op->curve_instance_owner||op->sound.active||op->sound_owner||
     op->occlusion.active||op->occlusion_owner||op->record16.active||op->record16_owner||op->record12.active||op->record12_owner||
     op->path.active||op->path_owner||op->object.active||op->object_owner||op->material.active||op->material_owner||
     op->model.active||op->model_owner||op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||
     op->normals.active||op->normal_owner||op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return load_ai_paths(w,op,c,&w->groups[group],selector,bytes,size);
 }
 if(kind!=7&&(op->spatial_marker.active||op->spatial_marker_owner))return 0;
 if(kind!=20&&(op->sound.active||op->sound_owner))return 0;
 if(kind!=4&&(op->curve.active||op->curve_owner))return 0;
 if(kind!=5&&(op->curve_instance.active||op->curve_instance_owner))return 0;
 if(kind!=11&&(op->occlusion.active||op->occlusion_owner))return 0;
 if(kind==11){
  if(op->avalanche.pending.active||op->avalanche.owner||op->trigger.pending.active||op->trigger.owner||op->marker.pending.active||op->marker.group||op->marker.published||
     op->course.pending.active||op->course.record||op->property.active||op->property_owner||op->light.active||op->light_owner||
     op->record16.active||op->record16_owner||op->record12.active||op->record12_owner||op->path.active||op->path_owner||
     op->object.active||op->object_owner||op->material.active||op->material_owner||op->model.active||op->model_owner||
     op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner||
     op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return load_occlusion(w,op,c,&w->groups[group],selector,bytes,size);
 }


 if(kind!=22&&(op->avalanche.pending.active||op->avalanche.owner))return 0;
 if(kind==22){
  struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
  struct ssx3_native_gameplay_state *game=process?process->gameplay:NULL;
  if(!game||!game->world||&game->world->parent.grid.world!=w||
    (w->avalanche&&w->avalanche!=&process->avalanche)||
    op->trigger.pending.active||op->trigger.owner||op->marker.pending.active||op->marker.group||op->marker.published||
    op->course.pending.active||op->course.record||op->property.active||op->property_owner||op->light.active||op->light_owner||
    op->record16.active||op->record16_owner||op->record12.active||op->record12_owner||op->path.active||op->path_owner||
    op->object.active||op->object_owner||op->material.active||op->material_owner||op->model.active||op->model_owner||
    op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner||
    op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  w->avalanche=&process->avalanche;
  return ssx3_grid_avalanche_resource_load(&op->avalanche,w->avalanche,c,&w->groups[group],selector,bytes,size);
 }
 if(kind!=17&&(op->trigger.pending.active||op->trigger.owner))return 0;
 if(kind==17){
  struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
  struct ssx3_native_gameplay_state *game=process?process->gameplay:NULL;
  if(!game||!game->world||&game->world->parent.grid.world!=w||!process->player.course_triggers.constructed||op->marker.pending.active||op->marker.group||op->marker.published||
    op->course.pending.active||op->course.record||op->property.active||op->property_owner||op->light.active||op->light_owner||
    op->record16.active||op->record16_owner||op->record12.active||op->record12_owner||op->path.active||op->path_owner||
    op->object.active||op->object_owner||op->material.active||op->material_owner||op->model.active||op->model_owner||
    op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner||
    op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return ssx3_grid_trigger_resource_load(&op->trigger,&process->player.course_triggers,game->world,c,&w->groups[group],selector,bytes,size);
 }
 if(kind!=18&&(op->marker.pending.active||op->marker.group||op->marker.published))return 0;
 if(kind==18){
  if(!w->script_markers||!w->script_identifiers||op->course.pending.active||op->course.record||
     op->property.active||op->property_owner||op->light.active||op->light_owner||
     op->record16.active||op->record16_owner||op->record12.active||op->record12_owner||op->path.active||op->path_owner||
     op->object.active||op->object_owner||op->material.active||op->material_owner||op->model.active||op->model_owner||
     op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner||
     op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return ssx3_player_script_marker_scene_load(&op->marker,w->script_markers,w->script_identifiers,c,&w->groups[group],selector,bytes,size);
 }
 if(kind!=21&&(op->course.pending.active||op->course.record))return 0;
 if(kind==21){
  if(!w->course_progress||op->property.active||op->property_owner||op->light.active||op->light_owner||
     op->record16.active||op->record16_owner||op->record12.active||op->record12_owner||op->path.active||op->path_owner||
     op->object.active||op->object_owner||op->material.active||op->material_owner||op->model.active||op->model_owner||
     op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner||
     op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return ssx3_course_scene_load(&op->course,w->course_progress,c,&w->groups[group],selector,bytes,size);
 }
 if(kind!=13&&(op->property.active||op->property_owner))return 0;
 if(kind==13){
  if(op->light.active||op->light_owner||op->record16.active||op->record16_owner||op->record12.active||op->record12_owner||
     op->path.active||op->path_owner||op->object.active||op->object_owner||op->material.active||op->material_owner||
     op->model.active||op->model_owner||op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||
     op->normals.active||op->normal_owner||op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return load_property(w,op,c,&w->groups[group],selector,bytes,size);
 }
 if(kind!=6&&(op->light.active||op->light_owner))return 0;
 if(kind==6){
  if(op->record16.active||op->record16_owner||op->record12.active||op->record12_owner||
     op->path.active||op->path_owner||op->object.active||op->object_owner||
     op->material.active||op->material_owner||op->model.active||op->model_owner||
     op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||
     op->normals.active||op->normal_owner||op->setting.active||op->setting_owner||
     op->tile.active||op->tile_owner)return 0;
  return load_light(w,op,c,&w->groups[group],selector,bytes,size);
 }
 if(kind==7){
  if(op->light.active||op->light_owner||op->record16.active||op->record16_owner||op->record12.active||op->record12_owner||
     op->path.active||op->path_owner||op->object.active||op->object_owner||op->material.active||op->material_owner||
     op->model.active||op->model_owner||op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||
     op->normals.active||op->normal_owner||op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return load_spatial_marker(w,op,c,&w->groups[group],selector,bytes,size);
 }
 if(kind==4||kind==5){
  if((kind==4&&(op->curve_instance.active||op->curve_instance_owner))||(kind==5&&(op->curve.active||op->curve_owner))||
     op->spatial_marker.active||op->spatial_marker_owner||op->light.active||op->light_owner||op->record16.active||op->record16_owner||
     op->record12.active||op->record12_owner||op->path.active||op->path_owner||op->object.active||op->object_owner||
     op->material.active||op->material_owner||op->model.active||op->model_owner||op->texture.active||op->texture_owner||
     op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner||op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return kind==4?load_curve(w,op,c,&w->groups[group],selector,bytes,size):load_curve_instance(w,op,c,&w->groups[group],selector,bytes,size);
 }
 if(kind==20){
  if(op->curve.active||op->curve_owner||op->curve_instance.active||op->curve_instance_owner||op->spatial_marker.active||op->spatial_marker_owner||
     op->light.active||op->light_owner||op->record16.active||op->record16_owner||op->record12.active||op->record12_owner||
     op->path.active||op->path_owner||op->object.active||op->object_owner||op->material.active||op->material_owner||
     op->model.active||op->model_owner||op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||
     op->normals.active||op->normal_owner||op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return load_sound_resource(w,op,c,&w->groups[group],selector,bytes,size);
 }
 if(kind!=16&&(op->record16.active||op->record16_owner))return 0;
 if(kind==16){
  if(op->record12.active||op->record12_owner||op->path.active||op->path_owner||
     op->object.active||op->object_owner||op->material.active||op->material_owner||
     op->model.active||op->model_owner||op->texture.active||op->texture_owner||
     op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner||
     op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return load_record16(w,op,c,&w->groups[group],selector,bytes,size);
 }
 if(kind!=12&&(op->record12.active||op->record12_owner))return 0;
 if(kind==12){
  if(op->path.active||op->path_owner||op->object.active||op->object_owner||
     op->material.active||op->material_owner||op->model.active||op->model_owner||
     op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||
     op->normals.active||op->normal_owner||op->setting.active||op->setting_owner||
     op->tile.active||op->tile_owner)return 0;
  return load_record12(w,op,c,&w->groups[group],selector,bytes,size);
 }
 if(kind!=8&&(op->path.active||op->path_owner))return 0;
 if(kind==8){
  if(op->object.active||op->object_owner||op->material.active||op->material_owner||
     op->model.active||op->model_owner||op->texture.active||op->texture_owner||
     op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner||
     op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return load_path(w,op,c,&w->groups[group],selector,bytes,size);
 }
 if(kind!=3&&(op->object.active||op->object_owner))return 0;
 if(kind==3){
  if(op->material.active||op->material_owner||op->model.active||op->model_owner||
     op->texture.active||op->texture_owner||op->patch.pending.active||op->patch.patch||
     op->normals.active||op->normal_owner||op->setting.active||op->setting_owner||
     op->tile.active||op->tile_owner)return 0;
  int ok=load_object(w,op,c,&w->groups[group],selector,bytes,size);
  if(!ok)tile_source_error(w,tile_registry(w));return ok;
 }
 if(kind!=9&&kind!=10&&(op->texture.active||op->texture_owner))return 0;
 if(kind==9||kind==10){
  if(op->material.active||op->material_owner||op->model.active||op->model_owner||
     op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner||
     op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  return load_texture(w,op,c,&w->groups[group],kind,selector,bytes,size,texture_base);
 }
 if(kind!=0&&(op->material.active||op->material_owner))return 0;
 if(kind!=2&&(op->model.active||op->model_owner))return 0;
 if(kind==0||kind==2){
  if(op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner||
     op->setting.active||op->setting_owner||op->tile.active||op->tile_owner)return 0;
  int ok=kind==0?load_material(op,c,&w->groups[group],selector,bytes,size):
   load_model(w,op,c,&w->groups[group],selector,bytes,size);
  if(!ok)tile_source_error(w,tile_registry(w));return ok;
 }

 if(kind!=23&&kind!=24&&(op->tile.active||op->tile_owner))return 0;
 if(kind==23||kind==24){
  if(op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner||
     op->setting.active||op->setting_owner||op->setting_published)return 0;
  return load_tile(w,op,c,&w->groups[group],kind,selector,bytes,size);
 }
 if(kind!=15&&(op->setting.active||op->setting_owner))return 0;
 if(kind==15){if(op->patch.pending.active||op->patch.patch||op->normals.active||op->normal_owner)return 0;
  return load_setting(w,op,c,&w->groups[group],selector,bytes,size);}
 if(kind==1){if(op->normals.active||op->normal_owner)return 0;
  return ssx3_grid_patch_load(&op->patch,c,&w->groups[group],w->spatial_owner,selector,bytes,size,texture_base);}
 if(kind==26){if(op->patch.pending.active||op->patch.patch)return 0;
  return load_normals(op,c,&w->groups[group],selector,bytes,size);}
 return 0;
}
int ssx3_grid_world_load_close(struct ssx3_grid_world *w,struct ssx3_grid_world_load *op)
{
 if(!w||!op)return 0;
 if(op->track_started==2&&w->ai_paths&&w->ai_paths->replacing){
  op->track_error=ssx3_ai_paths_continue(w->ai_paths);if(op->track_error)return 0;
 }
 free(op->track_record);op->track_record=NULL;
 if(op->track.active){if(op->track.recorded){if(!ssx3_world_resource_abandon_recorded(&op->track))return 0;}else ssx3_world_resource_abort(&op->track);}
 if(op->track_counted){if(!w->track_pending)return 0;--w->track_pending;op->track_counted=0;}
 op->track_started=0;op->track_error=0;
 if(op->avalanche.pending.active||op->avalanche.owner){
  if(!w->avalanche)return 0;
  int closed=ssx3_grid_avalanche_resource_load_close(&op->avalanche,w->avalanche);
  consumed_retirement_error(w,op->avalanche.retire_error);if(!closed)return 0;
 }
 if(!ssx3_grid_trigger_resource_load_close(&op->trigger))return 0;
 if(op->marker.pending.active||op->marker.group||op->marker.published){
  if(!w->script_markers||!w->script_identifiers||!ssx3_player_script_marker_scene_load_close(&op->marker,w->script_markers,w->script_identifiers))return 0;
 }
 if(op->course.pending.active||op->course.record){
  if(!w->course_progress||!ssx3_course_scene_load_close(&op->course,w->course_progress))return 0;
 }
 if(op->property_owner&&ssx3_grid_property_close(&op->property_owner))return 0;
 if(op->property.active){if(op->property.recorded){if(!ssx3_world_resource_abandon_recorded(&op->property))return 0;}else ssx3_world_resource_abort(&op->property);}
 op->property_error=0;
 if(op->sound_owner){int error=ssx3_grid_sound_resource_close(&op->sound_owner);
  if(error&&op->sound_owner){consumed_retirement_error(w,op->sound_owner->retire_error);op->sound_error=error;return 0;}
  consumed_retirement_error(w,error);
 }
 if(op->sound.active){if(op->sound.recorded){if(!ssx3_world_resource_abandon_recorded(&op->sound))return 0;}else ssx3_world_resource_abort(&op->sound);}
 if(op->sound_counted){if(!w->sound_pending)return 0;--w->sound_pending;op->sound_counted=0;}op->sound_error=0;
 if(op->curve_instance_owner&&!ssx3_grid_curve_instance_close(&op->curve_instance_owner,w->spatial_owner))return 0;
 if(op->curve_instance.active){if(op->curve_instance.recorded){if(!ssx3_world_resource_abandon_recorded(&op->curve_instance))return 0;}else ssx3_world_resource_abort(&op->curve_instance);}
 if(op->curve_owner)ssx3_grid_curve_resource_close(&op->curve_owner);
 if(op->curve.active){if(op->curve.recorded){if(!ssx3_world_resource_abandon_recorded(&op->curve))return 0;}else ssx3_world_resource_abort(&op->curve);}
 if(op->spatial_marker_owner&&!ssx3_grid_spatial_marker_close(&op->spatial_marker_owner,w->spatial_owner))return 0;
 if(op->spatial_marker.active){if(op->spatial_marker.recorded){if(!ssx3_world_resource_abandon_recorded(&op->spatial_marker))return 0;}else ssx3_world_resource_abort(&op->spatial_marker);}
 if(op->light_owner&&!ssx3_grid_light_close(&op->light_owner,w->spatial_owner))return 0;
 if(op->light.active){if(op->light.recorded){if(!ssx3_world_resource_abandon_recorded(&op->light))return 0;}else ssx3_world_resource_abort(&op->light);}
 if(op->occlusion_owner){struct ssx3_grid_occlusion_owner *owner=world_occlusion(w);if(!owner)return 0;ssx3_grid_occlusion_close(owner,&op->occlusion_owner);}
 if(op->occlusion.active){if(op->occlusion.recorded){if(!ssx3_world_resource_abandon_recorded(&op->occlusion))return 0;}else ssx3_world_resource_abort(&op->occlusion);}
 if(op->record16_owner){ssx3_grid_record16_close(op->record16_owner);free(op->record16_owner);op->record16_owner=NULL;}
 if(op->record16.active){if(op->record16.recorded){if(!ssx3_world_resource_abandon_recorded(&op->record16))return 0;}else ssx3_world_resource_abort(&op->record16);}
 op->record16_error=0;
 if(op->record12_owner){if(!ssx3_grid_record12_close(op->record12_owner))return 0;free(op->record12_owner);op->record12_owner=NULL;}
 if(op->record12.active){if(op->record12.recorded){if(!ssx3_world_resource_abandon_recorded(&op->record12))return 0;}else ssx3_world_resource_abort(&op->record12);}
 op->record12_error=0;
 if(op->path_owner&&!ssx3_grid_path_close(&op->path_owner,w->spatial_owner))return 0;
 if(op->path.active){if(op->path.recorded){if(!ssx3_world_resource_abandon_recorded(&op->path))return 0;}else ssx3_world_resource_abort(&op->path);}
 if(op->object_owner&&!ssx3_grid_object_retire(&op->object_owner,w->spatial_owner))return 0;
 if(op->object.active){if(op->object.recorded){if(!ssx3_world_resource_abandon_recorded(&op->object))return 0;}else ssx3_world_resource_abort(&op->object);}
 if(op->texture_owner){
  if(op->texture_owner->attempted&&!ssx3_grid_texture_close(op->texture_owner))return 0;
  free(op->texture_owner);op->texture_owner=NULL;
 }
 if(op->texture.active){
  if(op->texture.recorded){if(!ssx3_world_resource_abandon_recorded(&op->texture))return 0;}
  else ssx3_world_resource_abort(&op->texture);
 }
 if(op->model_owner){if(op->model_owner->queued_readers)return 0;ssx3_patch_model_close(op->model_owner);free(op->model_owner);op->model_owner=NULL;}
 if(op->model.active){if(op->model.recorded){if(!ssx3_world_resource_abandon_recorded(&op->model))return 0;}else ssx3_world_resource_abort(&op->model);}
 if(op->material_owner){if(!ssx3_patch_material_close(op->material_owner))return 0;free(op->material_owner);op->material_owner=NULL;}
 if(op->material.active){if(op->material.recorded){if(!ssx3_world_resource_abandon_recorded(&op->material))return 0;}else ssx3_world_resource_abort(&op->material);}

 if(patch_has_readers(w,op->patch.patch))return 0;
 if(!ssx3_grid_patch_load_close(&op->patch,w->spatial_owner))return 0;
 if(op->tile_owner){
  if(op->tile_published){
   struct ssx3_patch_tile_registry *registry=tile_registry(w);
   int committed=0;int ok=registry&&tile_publish(registry,op->tile_kind,op->tile_selector,NULL,&committed);
   if(committed)op->tile_published=0;
   if(!ok){tile_source_error(w,registry);return 0;}
  }
  if(!ssx3_patch_tile_retire(&op->tile_owner))return 0;
  op->tile_normal_resolved=0;
 }
 if(op->tile.active){
  if(op->tile.recorded){if(!ssx3_world_resource_abandon_recorded(&op->tile))return 0;}
  else ssx3_world_resource_abort(&op->tile);
 }
 if(op->setting_published){
  if(!w->settings||!ssx3_scene_setting_actor_remove(w->settings,op->setting_layer))return 0;
  op->setting_published=0;
 }
 if(op->setting_owner){
  free(op->setting_owner);op->setting_owner=NULL;
 }
 if(op->setting.active){
  if(op->setting.recorded){if(!ssx3_world_resource_abandon_recorded(&op->setting))return 0;}
  else ssx3_world_resource_abort(&op->setting);
 }
 ssx3_renderer_grid_normals_release(&op->normal_owner);
 if(op->normals.active){
  if(op->normals.recorded){if(!ssx3_world_resource_abandon_recorded(&op->normals))return 0;}
  else ssx3_world_resource_abort(&op->normals);
 }
 return 1;
}
static int retire_group(struct ssx3_grid_world *w,struct ssx3_world_resource_uses *uses,int *native_error)
{
 if(native_error)*native_error=0;
 if(w&&w->danger_frame_borrowers)return 0;
 /* A transferred last owner belongs to this exact operation until its real
  * cleanup finishes. Another group must never consume that partial cleanup. */
 if(w->cleanup_uses&&w->cleanup_uses!=uses)return 0;
 if(!uses->retiring&&!ssx3_world_uses_begin_retire(uses))return 0;
 const struct ssx3_world_resource_use *use;
 while((use=ssx3_world_uses_last(uses))!=NULL){
  if(use->kind==0||use->kind==2){
   struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
   if(!c||!c->slots[use->kind]||use->index>=c->count[use->kind])return 0;
   struct ssx3_world_resource_slot *slot=&c->slots[use->kind][use->index];
   if(slot->references==1&&slot->object){
    if(use->kind==2&&(((struct ssx3_patch_model_asset *)slot->object)->queued_readers||
       ((struct ssx3_patch_model_asset *)slot->object)->dependent_readers))return 0;
   }
   void *removed=NULL;int empty=0;
   if(!ssx3_world_resource_release(c,use->kind,use->index,&removed,&empty))return 0;
   if(removed){if(use->kind==0){struct ssx3_patch_material *m=removed;m->published=0;if(!m->model_references){if(!ssx3_patch_material_close(m))return 0;free(m);}}
    else {struct ssx3_patch_model_asset *m=removed;ssx3_patch_model_close(m);free(m);}}
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==3){
   if(!w->retiring_object){
    struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
    void *removed=NULL;int empty=0;
    if(!c||!ssx3_world_resource_release(c,3,use->index,&removed,&empty))return 0;
    w->retiring_object=removed;if(removed)w->cleanup_uses=uses;
   }
   if(w->retiring_object&&!ssx3_grid_object_retire(&w->retiring_object,w->spatial_owner))return 0;
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==13){
   if(!w->retiring_property){
    struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
    void *removed=NULL;int empty=0;
    if(!c||!ssx3_world_resource_release(c,13,use->index,&removed,&empty))return 0;
    w->retiring_property=removed;if(removed)w->cleanup_uses=uses;
   }
   if(w->retiring_property){int error=ssx3_grid_property_close(&w->retiring_property);
    if(error){if(native_error)*native_error=error;return 0;}}
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==6){
   if(!w->retiring_light){
    struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
    void *removed=NULL;int empty=0;
    if(!c||!ssx3_world_resource_release(c,6,use->index,&removed,&empty))return 0;
    w->retiring_light=removed;if(removed)w->cleanup_uses=uses;
   }
   if(w->retiring_light&&!ssx3_grid_light_close(&w->retiring_light,w->spatial_owner))return 0;
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==14){
   struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);void *removed=NULL;int empty=0;
   if(!c||!ssx3_world_resource_release(c,14,use->index,&removed,&empty))return 0;
   free(removed);if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==20){
   if(!w->retiring_sound_resource){struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);void *removed=NULL;int empty=0;
    if(!c||!ssx3_world_resource_release(c,20,use->index,&removed,&empty))return 0;
    w->retiring_sound_resource=removed;if(removed)w->cleanup_uses=uses;}
   if(w->retiring_sound_resource){int error=ssx3_grid_sound_resource_close(&w->retiring_sound_resource);
    if(error&&w->retiring_sound_resource){consumed_retirement_error(w,w->retiring_sound_resource->retire_error);w->sound_retirement_error=error;if(native_error)*native_error=error;return 0;}
    consumed_retirement_error(w,error);
    if(error&&native_error&&!*native_error)*native_error=error;w->sound_retirement_error=0;
   }
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==4){
   struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);void *removed=NULL;int empty=0;
   if(!c||!ssx3_world_resource_release(c,4,use->index,&removed,&empty))return 0;
   if(removed){struct ssx3_grid_curve_resource *curve=removed;ssx3_grid_curve_resource_close(&curve);}if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==5){
   if(!w->retiring_curve_instance){struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);void *removed=NULL;int empty=0;
    if(!c||!ssx3_world_resource_release(c,5,use->index,&removed,&empty))return 0;
    w->retiring_curve_instance=removed;if(removed)w->cleanup_uses=uses;}
   if(w->retiring_curve_instance&&!ssx3_grid_curve_instance_close(&w->retiring_curve_instance,w->spatial_owner))return 0;
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==7){
   if(!w->retiring_spatial_marker){struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);void *removed=NULL;int empty=0;
    if(!c||!ssx3_world_resource_release(c,7,use->index,&removed,&empty))return 0;
    w->retiring_spatial_marker=removed;if(removed)w->cleanup_uses=uses;}
   if(w->retiring_spatial_marker&&!ssx3_grid_spatial_marker_close(&w->retiring_spatial_marker,w->spatial_owner))return 0;
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==11){
   struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
   struct ssx3_grid_occlusion_owner *owner=world_occlusion(w);void *removed=NULL;int empty=0;
   if(!c||!owner||!ssx3_world_resource_release(c,11,use->index,&removed,&empty))return 0;
   if(removed){struct ssx3_grid_occlusion_volume *volume=removed;ssx3_grid_occlusion_close(owner,&volume);}
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==17){
   struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
   if(!c||!ssx3_grid_trigger_resource_retire(c,uses,use->index))return 0;
  } else if(use->kind==18){
   struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
   if(!w->script_markers||!w->script_identifiers||!c)return 0;
   if(!ssx3_player_script_marker_scene_retire(&w->marker_retirement,w->script_markers,w->script_identifiers,c,uses,use->index)){
    if(w->marker_retirement.active)w->cleanup_uses=uses;return 0;
   }
  } else if(use->kind==22){
   struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
   if(!w->avalanche||!c)return 0;
   int done=0,error=ssx3_grid_avalanche_resource_retire_continue(w->avalanche,c,uses,use->index,&done);
   if(!done){
    if(c->slots[22]&&use->index<c->count[22]){
     struct ssx3_grid_avalanche_resource *resource=c->slots[22][use->index].object;
     if(resource)consumed_retirement_error(w,resource->retire_error);
    }
    if(native_error)*native_error=error;return 0;
   }
   consumed_retirement_error(w,error);if(error&&native_error&&!*native_error)*native_error=error;
  } else if(use->kind==21){
   struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
   if(!w->course_progress||!c||!ssx3_course_scene_retire(w->course_progress,c,uses,use->index))return 0;
  } else if(use->kind==16){
   struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
   void *removed=NULL;int empty=0;
   if(!c||!ssx3_world_resource_release(c,16,use->index,&removed,&empty))return 0;
   if(removed){ssx3_grid_record16_close(removed);free(removed);}
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==12){
   if(!w->retiring_record12){
    struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
    if(!c||use->index>=c->count[12]||!c->slots[12])return 0;
    void *removed=NULL;int empty=0;
    if(!ssx3_world_resource_release(c,12,use->index,&removed,&empty))return 0;
    w->retiring_record12=removed;if(removed)w->cleanup_uses=uses;
   }
   if(w->retiring_record12){
    struct ssx3_grid_record12 *record=w->retiring_record12;record->published=0;
    if(!record->metadata_readers){if(!ssx3_grid_record12_close(record))return 0;free(record);}
    w->retiring_record12=NULL;}
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==8){
   if(!w->retiring_path){
    struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
    void *removed=NULL;int empty=0;
    if(!c||!ssx3_world_resource_release(c,8,use->index,&removed,&empty))return 0;
    w->retiring_path=removed;if(removed)w->cleanup_uses=uses;
   }
   if(w->retiring_path&&!ssx3_grid_path_close(&w->retiring_path,w->spatial_owner))return 0;
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==9||use->kind==10){
   if(!w->retiring_texture){
    struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
    if(!c||use->index>=c->count[use->kind]||!c->slots[use->kind])return 0;
    struct ssx3_world_resource_slot *slot=&c->slots[use->kind][use->index];
    if(slot->references==1&&slot->object){
     struct ssx3_grid_texture *texture=slot->object;
    if(texture->id>=0){
     struct ssx3_game_texture *image=texture->renderer->textures.entry[texture->id];
     if(!image||image->queued_readers)return 0;
    }
    }
    void *removed=NULL;int empty=0;
    if(!ssx3_world_resource_release(c,use->kind,use->index,&removed,&empty))return 0;
    w->retiring_texture=removed;
    if(removed)w->cleanup_uses=uses;
   }
   if(w->retiring_texture){
    if(!ssx3_grid_texture_close(w->retiring_texture))return 0;
    free(w->retiring_texture);w->retiring_texture=NULL;
   }
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==1){
   const struct ssx3_renderer_grid_patch *patch=w->retirement.patch;
   if(!patch){
    struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
    if(!c||use->index>=c->count[1]||!c->slots[1])return 0;
    if(c->slots[1][use->index].references==1)patch=c->slots[1][use->index].object;
   }
   if(patch_has_readers(w,patch))return 0;
   if(!ssx3_grid_patch_retire_last_use(uses,&w->scene,w->shared,w->spatial_owner,&w->retirement)){
    if(w->retirement.patch)w->cleanup_uses=uses;
    return 0;
   }
  } else if(use->kind==23||use->kind==24){
   if(!w->retiring_tile_active){
    struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
    void *removed=NULL;int empty=0;
    if(!c||!ssx3_world_resource_release(c,use->kind,use->index,&removed,&empty))return 0;
    if(removed||empty){
     w->retiring_tile=removed;w->retiring_tile_kind=use->kind;
     w->retiring_tile_selector=((uint32_t)use->index<<8)|use->collection;
     w->retiring_tile_active=1;w->retiring_tile_detached=0;
     w->cleanup_uses=uses;
    }
   }
   if(w->retiring_tile_active){
    if(!w->retiring_tile_detached){
     struct ssx3_patch_tile_registry *registry=tile_registry(w);
     int committed=0;int ok=registry&&tile_publish(registry,w->retiring_tile_kind,w->retiring_tile_selector,NULL,&committed);
     if(committed)w->retiring_tile_detached=1;
     if(!ok){int error=registry?registry->source_error:0;if(registry)registry->source_error=0;
      if(committed)consumed_retirement_error(w,error);if(native_error)*native_error=error;return 0;}
    }
    if(w->retiring_tile_kind==23&&!(w->retiring_tile_selector>>8)){
     if(!w->world->geometry_group)return 0;
     struct ssx3_renderer_grid_cache *cache=(void *)((char *)w->world->geometry_group-
      offsetof(struct ssx3_renderer_grid_cache,group));
     if(!ssx3_renderer_grid_category_close(cache,w->retiring_tile_selector&255u))return 0;
    }
    if(w->retiring_tile&&!ssx3_patch_tile_retire(&w->retiring_tile))return 0;
    w->retiring_tile_active=0;
   }
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==15){
   if(!w->retiring_setting_active){
    struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
    void *removed=NULL;int empty=0;
    if(!c||!ssx3_world_resource_release(c,15,use->index,&removed,&empty))return 0;
    if(removed||empty){w->retiring_setting=removed;w->retiring_setting_layer=use->collection;w->retiring_setting_active=1;w->cleanup_uses=uses;}
   }
   if(w->retiring_setting_active){
    if(!w->settings||!ssx3_scene_setting_actor_remove(w->settings,w->retiring_setting_layer))return 0;
    free(w->retiring_setting);w->retiring_setting=NULL;w->retiring_setting_active=0;
   }
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else if(use->kind==26){
   struct ssx3_world_resource_collection *c=collection(w,(uint32_t)use->collection);
   void *removed=NULL;int empty=0;
   if(!c||!ssx3_world_resource_release(c,26,use->index,&removed,&empty))return 0;
   struct ssx3_renderer_grid_normals *normals=removed;
   ssx3_renderer_grid_normals_release(&normals);
   if(!ssx3_world_uses_consume_last(uses))return 0;
  } else return 0;
  w->cleanup_uses=NULL;
 }
 return ssx3_world_uses_close(uses);
}
static int group_render_readers(struct ssx3_grid_world *w,const struct ssx3_world_resource_uses *uses,int *readers)
{
 *readers=0;
 if(w->world->geometry_group){
  const struct ssx3_renderer_grid_cache *cache=(const void *)((const char *)w->world->geometry_group-
   offsetof(struct ssx3_renderer_grid_cache,group));
  if(cache->group.entry_count>cache->queue_capacity||(cache->group.entry_count&&!cache->queue_entries))return EINVAL;
  if(cache->group.entry_count){*readers=1;return 0;}
 }
 size_t count=uses->retiring?uses->remaining:uses->count;
 if(count>uses->count||uses->count>uses->capacity||(count&&!uses->entries))return EINVAL;
 for(size_t i=0;i<count;i++){
  const struct ssx3_world_resource_use *use=&uses->entries[i];
  if(use->kind!=1&&use->kind!=2&&use->kind!=9&&use->kind!=10&&!(use->kind==23&&!use->index))continue;
  struct ssx3_world_resource_collection *c=collection(w,use->collection);
  if(!c||!c->slots[use->kind]||use->index>=c->count[use->kind])return EINVAL;
  const struct ssx3_world_resource_slot *slot=&c->slots[use->kind][use->index];
  if(!slot->references)continue;
  int held=0;
  if(use->kind==23){
   if(!w->world->geometry_group||use->collection>=64)return ENODATA;
   const struct ssx3_renderer_grid_cache *cache=(const void *)((const char *)w->world->geometry_group-
    offsetof(struct ssx3_renderer_grid_cache,group));
   held=ssx3_renderer_grid_category_has_readers(cache,use->collection);
  }else if(slot->object){
   if(use->kind==1)held=patch_has_readers(w,slot->object);
   else if(use->kind==2)held=((const struct ssx3_patch_model_asset *)slot->object)->queued_readers!=0;
   else {
    const struct ssx3_grid_texture *texture=slot->object;
    if(texture->id>=0){
     if(!texture->renderer||(size_t)texture->id>=sizeof texture->renderer->textures.entry/sizeof *texture->renderer->textures.entry||
        !texture->renderer->textures.entry[texture->id])return ENODATA;
     held=texture->renderer->textures.entry[texture->id]->queued_readers!=0;
    }
   }
  }
  if(held){
   unsigned loans=0;
   for(size_t j=0;j<count;j++){
    const struct ssx3_world_resource_use *other=&uses->entries[j];
    if(other->kind==use->kind&&other->collection==use->collection&&other->index==use->index&&++loans>=slot->references){
     *readers=1;return 0;
    }
   }
  }
 }
 return 0;
}
int ssx3_grid_world_retire_group_continue(struct ssx3_grid_world *w,size_t group,int *completed)
{
 if(!completed)return EINVAL;*completed=0;
 if(!w||!w->world||w->closing||group>=w->group_count)return EINVAL;
 if(w->stream_request&&w->stream_group==group)return EBUSY;
 if(w->consumed_retirement_error){w->group_retirement_error=w->consumed_retirement_error;return w->group_retirement_error;}
 int readers=0,error=group_render_readers(w,&w->groups[group],&readers);if(error)return error;if(readers)return 0;
 int consumed=retire_group(w,&w->groups[group],&w->group_retirement_error);
 if(consumed)*completed=1;
 return w->group_retirement_error?w->group_retirement_error:consumed?0:w->source_error?w->source_error:EBUSY;
}
int ssx3_grid_world_retire_group(struct ssx3_grid_world *w,size_t group)
{
 int completed=0,error=ssx3_grid_world_retire_group_continue(w,group,&completed);return !error&&completed;
}
/* A failed insert may leave empty allocated branches. Their real owner frees
 * them only after every remaining list member has been removed. */
static int close_spatial_node(struct ssx3_scene_spatial_node **slot)
{
 struct ssx3_scene_spatial_node *node=*slot;if(!node)return 1;
 for(unsigned i=0;i<3;i++)if(node->items[i])return 0;
 for(unsigned i=0;i<8;i++)if(!close_spatial_node(&node->children[i]))return 0;
 free(node);*slot=NULL;return 1;
}
int ssx3_grid_spatial_owner_close(struct ssx3_scene_spatial_owner *spatial)
{
 if(!spatial||spatial->query_owners||spatial->world_owners)return 0;
 for(unsigned i=0;i<8;i++)if(!close_spatial_node(&spatial->roots[i].node))return 0;
 memset(spatial,0,sizeof *spatial);return 1;
}
static int uses_closed(const struct ssx3_world_resource_uses *uses)
{return !uses->entries&&!uses->count&&!uses->capacity&&!uses->remaining&&!uses->pending&&!uses->retiring;}
static void swap_retirement(struct ssx3_grid_world *w,struct ssx3_grid_world_retirement *o)
{
 { struct ssx3_grid_patch_retirement temporary=w->retirement;w->retirement=o->retirement;o->retirement=temporary; }
 { struct ssx3_player_script_marker_retirement temporary=w->marker_retirement;w->marker_retirement=o->marker_retirement;o->marker_retirement=temporary; }
 { struct ssx3_grid_object * temporary=w->retiring_object;w->retiring_object=o->retiring_object;o->retiring_object=temporary; }
 { void * temporary=w->retiring_setting;w->retiring_setting=o->retiring_setting;o->retiring_setting=temporary; }
 { uint8_t temporary=w->retiring_setting_layer;w->retiring_setting_layer=o->retiring_setting_layer;o->retiring_setting_layer=temporary; }
 { uint8_t temporary=w->retiring_setting_active;w->retiring_setting_active=o->retiring_setting_active;o->retiring_setting_active=temporary; }
 { struct ssx3_patch_tile_asset * temporary=w->retiring_tile;w->retiring_tile=o->retiring_tile;o->retiring_tile=temporary; }
 { uint32_t temporary=w->retiring_tile_selector;w->retiring_tile_selector=o->retiring_tile_selector;o->retiring_tile_selector=temporary; }
 { uint8_t temporary=w->retiring_tile_kind;w->retiring_tile_kind=o->retiring_tile_kind;o->retiring_tile_kind=temporary; }
 { uint8_t temporary=w->retiring_tile_active;w->retiring_tile_active=o->retiring_tile_active;o->retiring_tile_active=temporary; }
 { uint8_t temporary=w->retiring_tile_detached;w->retiring_tile_detached=o->retiring_tile_detached;o->retiring_tile_detached=temporary; }
 { struct ssx3_grid_texture * temporary=w->retiring_texture;w->retiring_texture=o->retiring_texture;o->retiring_texture=temporary; }
 { struct ssx3_grid_path * temporary=w->retiring_path;w->retiring_path=o->retiring_path;o->retiring_path=temporary; }
 { struct ssx3_grid_light * temporary=w->retiring_light;w->retiring_light=o->retiring_light;o->retiring_light=temporary; }
 { struct ssx3_grid_spatial_marker * temporary=w->retiring_spatial_marker;w->retiring_spatial_marker=o->retiring_spatial_marker;o->retiring_spatial_marker=temporary; }
 { struct ssx3_grid_curve_instance * temporary=w->retiring_curve_instance;w->retiring_curve_instance=o->retiring_curve_instance;o->retiring_curve_instance=temporary; }
 { struct ssx3_grid_sound_resource * temporary=w->retiring_sound_resource;w->retiring_sound_resource=o->retiring_sound_resource;o->retiring_sound_resource=temporary; }
 { int temporary=w->sound_retirement_error;w->sound_retirement_error=o->sound_retirement_error;o->sound_retirement_error=temporary; }
 { struct ssx3_grid_property_record * temporary=w->retiring_property;w->retiring_property=o->retiring_property;o->retiring_property=temporary; }
 { struct ssx3_grid_record12 * temporary=w->retiring_record12;w->retiring_record12=o->retiring_record12;o->retiring_record12=temporary; }
 { struct ssx3_world_resource_uses * temporary=w->cleanup_uses;w->cleanup_uses=o->cleanup_uses;o->cleanup_uses=temporary; }
}
static int prepare_close_dependents(struct ssx3_grid_world *w)
{
 if(w->close_dependents_ready)return 0;
 for(size_t i=0;i<=w->category_count;i++){
  struct ssx3_world_resource_collection *c=i==w->category_count?w->shared:w->categories[i];
  if(!c||!c->slots[22])continue;
  for(size_t j=0;j<c->count[22];j++)if(c->slots[22][j].references&&c->slots[22][j].object){
   if(!w->avalanche)return ENODEV;
   int done=0,error=ssx3_avalanche_clear_definitions_continue(w->avalanche,&done);
   consumed_retirement_error(w,w->avalanche->clear_error);
   if(!done)return error?error:EBUSY;
   consumed_retirement_error(w,error);w->close_dependents_ready=1;return 0;
  }
 }
 w->close_dependents_ready=1;return 0;
}
static int close_groups(struct ssx3_grid_world *w,int *retired_error)
{
 if(w->stream_request){
  int error=ssx3_grid_world_stream_cancel(w);
  if(error){*retired_error=error;return 0;}
 }
 int dependent_error=prepare_close_dependents(w);
 if(dependent_error){*retired_error=dependent_error;return 0;}
 if(w->group_count&&!w->close_retirements){
  if(w->group_count>SIZE_MAX/sizeof *w->close_retirements){*retired_error=EOVERFLOW;return 0;}
  w->close_retirements=calloc(w->group_count,sizeof *w->close_retirements);
  if(!w->close_retirements){*retired_error=ENOMEM;return 0;}
  if(w->cleanup_uses){
   size_t group=0;while(group<w->group_count&&w->cleanup_uses!=&w->groups[group])++group;
   if(group==w->group_count){free(w->close_retirements);w->close_retirements=NULL;*retired_error=EINVAL;return 0;}
   swap_retirement(w,&w->close_retirements[group]);
  }
 }
 for(;;){
  unsigned progressed=0;int pending=0;
  for(size_t i=w->close_group;i<w->group_count;i++){
   struct ssx3_world_resource_uses *uses=&w->groups[i];
   if(uses_closed(uses))continue;
   size_t before=uses->retiring?uses->remaining:uses->count;
   swap_retirement(w,&w->close_retirements[i]);
   int error=0,consumed=retire_group(w,uses,&error);
   swap_retirement(w,&w->close_retirements[i]);
   if(consumed)progressed=1;
   else {
    size_t after=uses->retiring?uses->remaining:uses->count;
    if(after<before)progressed=1;
    if(error&&error!=EAGAIN&&error!=EBUSY){*retired_error=error;return 0;}
    if(!pending)pending=error?error:EAGAIN;
   }
  }
  while(w->close_group<w->group_count&&uses_closed(&w->groups[w->close_group]))++w->close_group;
  if(w->close_group==w->group_count){free(w->close_retirements);w->close_retirements=NULL;return 1;}
  if(!progressed){*retired_error=pending?pending:EAGAIN;return 0;}
 }
}
static int close_world(struct ssx3_grid_world *w,struct ssx3_native_strm **keep,
 unsigned char **scratch,int *retired_error,struct ssx3_grid_retirement_outcome *out)
{
 if(w&&w->danger_frame_borrowers)return 0;
 if(!w||!w->world||!retired_error||(keep&&(!scratch||
    (w->stream&&*keep)||(w->stream_scratch&&*scratch))))return 0;
 *retired_error=0;
 /* The embedded scene address must outlive every actual query owner. An
  * unload keeps the enclosing actor for reuse; final close does not. */
 if(!keep&&w->spatial_owner==&w->spatial&&w->spatial.query_owners){*retired_error=EBUSY;return 0;}
 w->closing=1;
 if(!w->cache_reset){
  if(!w->world->renderer||!ssx3_renderer_reset_grid_cache(w->world->renderer)||
     !ssx3_renderer_grid_scene_release(w->world->renderer))return 0;
  w->cache_reset=1;
 }
 operation_error(w,w->source_error);operation_error(w,w->stream_error);
 if(!close_groups(w,retired_error))return 0;
 if(w->stream_request){*retired_error=EBUSY;return 0;}
 if(w->shared){if(!ssx3_world_collection_close(w->shared))return 0;free(w->shared);w->shared=NULL;}
 while(w->close_category<w->category_count){
  struct ssx3_world_resource_collection *c=w->categories[w->close_category];
  if(c){if(!ssx3_world_collection_close(c))return 0;free(c);w->categories[w->close_category]=NULL;}
  ++w->close_category;
 }
 if(w->stream&&keep){struct ssx3_native_strm_retirement child={0};int error=ssx3_native_strm_reset_continue(w->stream,&child);
  operation_error(w,child.operation_error);consumed_retirement_error(w,child.cleanup_error);
  if(!child.completed){*retired_error=error?error:EAGAIN;return 0;}
 }
 if(w->stream&&!keep){struct ssx3_native_strm_retirement child={0};int error=ssx3_native_strm_close_continue(&w->stream,&w->stream_result,&child);
  operation_error(w,child.operation_error);consumed_retirement_error(w,child.cleanup_error);
  if(!child.completed){if(child.pending_io){bool joined=false;int e=ssx3_native_strm_join_cleanup(w->stream,&joined);
    if(e){*retired_error=e;return 0;}}
   *retired_error=error?error:EBUSY;return 0;}
 }
 if(w->spatial_owner==&w->spatial)for(unsigned i=0;i<8;i++)if(!close_spatial_node(&w->spatial.roots[i].node))return 0;
 if(w->sound_process){int e=ssx3_grid_world_unbind_sound(w);if(e){*retired_error=e;return 0;}}
 if(w->ai_paths){int e=ssx3_grid_world_unbind_ai_paths(w);if(e){*retired_error=e;return 0;}}
 if(w->stream&&keep){*keep=w->stream;w->stream=NULL;*scratch=w->stream_scratch;w->stream_scratch=NULL;}
 w->stream_pacing=NULL;
 free(w->stream_scratch);free(w->stream_load);if(w->record_heap)free(w->record_bytes);
 if(w->collision_cache){--w->collision_cache->world_borrowers;w->collision_cache=NULL;}
 w->world->grid_scene=NULL;if(w->owns_spatial_publication)w->world->scene_spatial=NULL;--w->spatial_owner->world_owners;free(w->groups);free(w->categories);*retired_error=w->close_error;
 out->operation_error=w->operation_error;out->cleanup_error=w->close_error;out->completed=1;
 size_t query_owners=w->spatial.query_owners;uint32_t revision=w->spatial.revision;
 memset(w,0,sizeof *w);w->spatial.query_owners=query_owners;w->spatial.revision=revision;return 1;
}

static int retire_world(struct ssx3_grid_world *w,struct ssx3_native_strm **keep,unsigned char **scratch,
 struct ssx3_grid_retirement_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_grid_retirement_outcome){0};if(!w)return EINVAL;
 operation_error(w,w->source_error);operation_error(w,w->stream_error);int current=0;
 int completed=close_world(w,keep,scratch,&current,out);
 if(!completed){out->operation_error=w->operation_error;out->cleanup_error=w->close_error;return current?current:EBUSY;}
 return out->cleanup_error;
}
int ssx3_grid_world_close_continue(struct ssx3_grid_world *w,struct ssx3_grid_retirement_outcome *out)
{return retire_world(w,NULL,NULL,out);}
int ssx3_grid_world_unload_continue(struct ssx3_grid_world *w,struct ssx3_native_strm **keep,unsigned char **scratch,
 struct ssx3_grid_retirement_outcome *out)
{return retire_world(w,keep,scratch,out);}
int ssx3_grid_world_close(struct ssx3_grid_world *w,int *retired_error)
{
 if(!retired_error)return 0;struct ssx3_grid_retirement_outcome out={0};int error=ssx3_grid_world_close_continue(w,&out);
 *retired_error=out.operation_error?out.operation_error:error;return out.completed;
}
int ssx3_grid_world_unload(struct ssx3_grid_world *w,struct ssx3_native_strm **keep,unsigned char **scratch,int *retired_error)
{
 if(!retired_error)return 0;struct ssx3_grid_retirement_outcome out={0};int error=ssx3_grid_world_unload_continue(w,keep,scratch,&out);
 *retired_error=out.operation_error?out.operation_error:error;return out.completed;
}

/* 1A52B0: each x87 intermediate has its original F32 store. The numeric
 * helpers provide PC24 behavior and the thread's native FP environment. */
int ssx3_grid_stream_pacing_set_rate(struct ssx3_grid_stream_pacing *p,int32_t rate)
{
 if(!p||!p->process)return EINVAL;
 int32_t frequency;int e=ssx3_native_game_process_frequency(p->process,&frequency);if(e)return e;
 if(rate<32768)rate=32768;
 p->bytes_per_second=rate;
 float a=ssx3_native_original_i32_f32(rate);
 float interval_denominator=ssx3_native_original_div_f32(a,32768.0f);
 float freq=ssx3_native_original_i32_f32(frequency);
 p->interval=ssx3_native_original_div_f32(freq,interval_denominator);
 return 0;
}
int ssx3_grid_stream_pacing_open(struct ssx3_grid_stream_pacing *p,struct ssx3_native_game_process_context *process)
{
 if(!p||!process||p->process||!process->bound||!process->frontend||!process->frontend->game_loop||!process->callbacks)return EINVAL;
 if(process->stream_clock_borrowers==UINT_MAX)return EOVERFLOW;
 memset(p,0,sizeof *p);p->process=process;p->enabled=1;++process->stream_clock_borrowers;
 int e=ssx3_grid_stream_pacing_set_rate(p,0x19000);
 if(e){--process->stream_clock_borrowers;memset(p,0,sizeof *p);}return e;
}
int ssx3_grid_stream_pacing_close(struct ssx3_grid_stream_pacing *p)
{
 if(!p||!p->process||!p->process->stream_clock_borrowers)return EINVAL;
 --p->process->stream_clock_borrowers;memset(p,0,sizeof *p);return 0;
}
int ssx3_grid_world_set_stream_rate(struct ssx3_grid_world *w,int32_t rate)
{
 if(!w||!w->world||w->closing||!w->stream_pacing)return EINVAL;
 return ssx3_grid_stream_pacing_set_rate(w->stream_pacing,rate);
}
int ssx3_grid_world_set_stream_pacing(struct ssx3_grid_world *w,int enabled)
{
 if(!w||!w->world||w->closing||!w->stream_pacing)return EINVAL;
 w->stream_pacing->enabled=(uint8_t)enabled;return 0;
}
/* 1A57C9: the process counter is a wrapping 32-bit word; FILD reads the
 * signed subtraction result. A positive countdown delays segment admission. */
static int stream_pacing_ready(struct ssx3_grid_stream_pacing *p)
{
 uint32_t now=atomic_load_explicit(&p->process->callbacks->elapsed_ticks,memory_order_relaxed);
 if(now!=p->previous_update){
  uint32_t bits=now-p->previous_update;int32_t delta;memcpy(&delta,&bits,sizeof delta);
  p->previous_update=now;
  p->remaining=ssx3_native_original_sub_f32(p->remaining,ssx3_native_original_i32_f32(delta));
 }
 return ssx3_native_original_compare_f32(p->remaining,0.0f)!=SSX3_NUM_GREATER;
}
int ssx3_grid_world_stream_open(struct ssx3_grid_world *w,struct ssx3_native_file_channel *channel)
{
 if(!w||!w->world||w->closing||w->stream||!channel)return EINVAL;
 const struct ssx3_native_strm_route route={.mask=0,.value=0,.target=1};
 /* 177A20(2,1,1) contributes 1140 bytes. With the native owner's
  * 128-byte-aligned backing, 177A50's aligned payload begins at 1024. */
 int error=ssx3_native_strm_open(&w->stream,channel,0x56074,2,&route,1,1);
 if(error)return error;
 w->stream_scratch=malloc(0x14000);w->stream_load=calloc(1,sizeof *w->stream_load);
 if(!w->stream_scratch||!w->stream_load)return ENOMEM; /* real owner retained for close */
 return 0;
}
int ssx3_grid_world_stream_begin(struct ssx3_grid_world *w,size_t group,const char *path,int32_t offset,uint32_t count,uint16_t texture_base)
{
 if(!w||!w->world||w->closing||!w->stream||!w->stream_scratch||!w->stream_load||w->stream_request||group>=w->group_count)return EINVAL;
 if(w->operation_error)return w->operation_error;if(w->consumed_retirement_error)return w->consumed_retirement_error;
 int error=ssx3_native_strm_enqueue_owned(w->stream,path,offset,UINT32_C(0x444e4543),&w->stream_request);
 if(w->stream_request){
  /* 1A51D0 clears the preceding final-header state on a real new request. */
  w->header_used=w->record_admitted=w->record_existing=0;w->record_size=w->record_read=0;
  if(w->stream_pacing){w->stream_pacing->previous_update=0;w->stream_pacing->remaining=0.0f;}
  w->stream_group=group;w->records_remaining=count;w->texture_base=texture_base;w->stream_error=error;
 }
 if(error)return error;
 /* The queued file remains owned on an actual start failure. */
 error=ssx3_native_strm_start(w->stream);if(error)w->stream_error=error;return error;
}
/* Retain the actual handed-out segment until return and unpin have committed,
 * including native failures after a return effect. */
static int return_segment(struct ssx3_grid_world *w)
{
 struct ssx3_native_strm_segment *s=w->stream_segment;if(!s)return 0;
 int error=0,first=0;bool committed=false;
 if(!w->segment_pinned){error=ssx3_native_strm_segment_pin_attempt(s,&committed);if(committed)w->segment_pinned=1;if(error)return error;}
 if(!w->segment_returned){struct ssx3_native_strm_retirement child={0};error=ssx3_native_strm_segment_return_continue(s,&child);
  operation_error(w,child.operation_error);consumed_retirement_error(w,child.cleanup_error);
  if(!child.completed)return error?error:EBUSY;w->segment_returned=1;first=child.cleanup_error?child.cleanup_error:child.operation_error;
 }
 committed=false;error=ssx3_native_strm_segment_unpin_attempt(s,&committed);
 if(committed){w->stream_segment=NULL;w->segment_pinned=w->segment_returned=w->segment_decoded=0;consumed_retirement_error(w,error);}
 return first?first:error;
}

int ssx3_grid_world_stream_cancel(struct ssx3_grid_world *w)
{
 if(!w||!w->stream)return EINVAL;operation_error(w,w->stream_error);
 if(!w->stream_request)return 0;
 int error=return_segment(w);if(error)return error;
 struct ssx3_native_strm_retirement child={0};error=ssx3_native_strm_cancel_owned_continue(w->stream,w->stream_request,&child);
 operation_error(w,child.operation_error);consumed_retirement_error(w,child.cleanup_error);
 if(!child.completed)return error?error:EBUSY;
 if(w->stream_load&&!ssx3_grid_world_load_close(w,w->stream_load))return EBUSY;
 error=ssx3_native_strm_release_owned(w->stream,&w->stream_request);
 if(error&&w->stream_request)return error;
 consumed_retirement_error(w,error);
 if(w->record_heap)free(w->record_bytes);w->record_heap=0;w->record_bytes=NULL;w->record_size=w->record_read=0;
 w->scratch_size=w->scratch_cursor=0;w->header_used=0;w->record_admitted=0;w->records_remaining=0;w->stream_error=0;return 0;
}

static uint32_t grid_le32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
/* 1A5370 preserves a split eight-byte descriptor and a partially copied
 * resource across the real decompressed stream segments. */
static int feed_records(struct ssx3_grid_world *w)
{
 while(w->records_remaining&&(w->scratch_cursor<w->scratch_size||
       (w->header_used==8&&!w->record_admitted))){
  if(w->header_used<8){
   while(w->header_used<8&&w->scratch_cursor<w->scratch_size)
    w->header[w->header_used++]=w->stream_scratch[w->scratch_cursor++];
   if(w->header_used<8)break;
   uint32_t header=grid_le32(w->header);w->record_kind=(uint8_t)header;
   w->record_size=header>>8;w->record_selector=grid_le32(w->header+4);w->record_read=0;
  }
  if(!w->record_admitted){
   struct ssx3_world_resource_collection *c=collection(w,w->record_selector);
   if(!c)return EINVAL;
   struct ssx3_world_resource_pending *pending=NULL;
   switch(w->record_kind){
    case 0:pending=&w->stream_load->material;break;
    case 1:pending=&w->stream_load->patch.pending;break;
    case 2:pending=&w->stream_load->model;break;
    case 3:pending=&w->stream_load->object;break;
    case 4:pending=&w->stream_load->curve;break;
    case 5:pending=&w->stream_load->curve_instance;break;
    case 6:pending=&w->stream_load->light;break;
    case 7:pending=&w->stream_load->spatial_marker;break;
    case 8:pending=&w->stream_load->path;break;
    case 9:case 10:pending=&w->stream_load->texture;break;
    case 11:pending=&w->stream_load->occlusion;break;
    case 12:pending=&w->stream_load->record12;break;
    case 13:pending=&w->stream_load->property;break;
    case 14:pending=&w->stream_load->track;break;
    case 15:pending=&w->stream_load->setting;break;
    case 16:pending=&w->stream_load->record16;break;
    case 17:pending=&w->stream_load->trigger.pending;break;
    case 18:pending=&w->stream_load->marker.pending;break;
    case 20:pending=&w->stream_load->sound;break;
    case 21:pending=&w->stream_load->course.pending;break;
    case 22:pending=&w->stream_load->avalanche.pending;break;
    case 23:case 24:pending=&w->stream_load->tile;break;
    case 26:pending=&w->stream_load->normals;break;
    default:return EOPNOTSUPP;
   }
   if(!w->record_size){
    uint32_t index=w->record_selector>>8;
    if(index>=c->count[w->record_kind]||!c->slots[w->record_kind])return EINVAL;
    if(c->slots[w->record_kind][index].references)return EOPNOTSUPP; /* Source cached-zero records publish a second use. */
   }
   enum ssx3_world_claim_result claim=ssx3_world_resource_claim(c,&w->groups[w->stream_group],
    pending,w->record_kind,w->record_selector);
   if(claim==SSX3_WORLD_CLAIM_INVALID)return EINVAL;
   w->record_existing=claim==SSX3_WORLD_CLAIM_EXISTING;
   if(!w->record_existing&&w->record_kind==15){
    w->stream_load->setting_layer=(uint8_t)w->record_selector;
    w->stream_load->setting_empty=!w->record_size;
   }
   if(!w->record_existing){
    if(w->record_size){
     unsigned category=(uint8_t)w->record_selector;
     if(category==255||w->record_kind==14){w->record_bytes=malloc(w->record_size);w->record_heap=1;}
     else {
      if(!w->capacity||!w->capacity->sections[category].pool){ssx3_world_resource_abort(pending);return ENODEV;}
      if(w->record_size>w->capacity->sections[category].pool->block_size){ssx3_world_resource_abort(pending);return EOVERFLOW;}
      unsigned shift=(w->record_kind==1||w->record_kind==2||w->record_kind==3||
        w->record_kind==11||w->record_kind==12)?2:
       (w->record_kind==9||w->record_kind==10)?5:0;
      w->record_bytes=ssx3_grid_capacity_allocate(w->capacity,category,w->record_size,shift);
     }
     if(!w->record_bytes){
      int result=w->record_heap?EAGAIN:ENOSPC;
      ssx3_world_resource_abort(pending);w->record_heap=0;return result;
     }
    }
   }
   w->record_admitted=1;
  }
  /* 1A5560 consumes a zero record only while a byte of actual input remains.
   * With the final header at CEND, the claim stays unpublished at EOF. */
  if(!w->record_size){
   if(w->scratch_cursor==w->scratch_size)break;
   if(!w->record_existing){
    struct ssx3_world_resource_pending *pending=NULL;
    switch(w->record_kind){case 13:pending=&w->stream_load->property;break;
     case 14:pending=&w->stream_load->track;break;case 15:pending=&w->stream_load->setting;break;
     case 16:pending=&w->stream_load->record16;break;case 18:pending=&w->stream_load->marker.pending;break;
     case 20:pending=&w->stream_load->sound;break;
     case 26:pending=&w->stream_load->normals;break;default:return EOPNOTSUPP;}
    if(w->record_kind==26){if(!ssx3_world_resource_begin_publish(pending)||
       !ssx3_world_resource_finish_publish(pending,NULL,1))return EIO;}
    else if(!ssx3_grid_world_load(w,w->stream_load,w->stream_group,w->record_kind,w->record_selector,NULL,0,w->texture_base))
     return w->source_error?w->source_error:w->record_kind==14&&w->stream_load->track_error?w->stream_load->track_error:
      w->record_kind==20&&w->stream_load->sound_error?w->stream_load->sound_error:
      w->record_kind==18&&w->stream_load->marker.native_error?w->stream_load->marker.native_error:
      w->record_kind==13&&w->stream_load->property_error?w->stream_load->property_error:
      w->record_kind==16&&w->stream_load->record16_error?w->stream_load->record16_error:EIO;
    w->record_existing=1;
   }
  }
  size_t amount=w->scratch_size-w->scratch_cursor;
  if(amount>w->record_size-w->record_read)amount=w->record_size-w->record_read;
  if(!w->record_existing&&amount)
   memcpy(w->record_bytes+w->record_read,w->stream_scratch+w->scratch_cursor,amount);
  w->scratch_cursor+=amount;w->record_read+=amount;
  if(w->record_read==w->record_size){
   if(!w->record_existing&&!ssx3_grid_world_load(w,w->stream_load,w->stream_group,
      w->record_kind,w->record_selector,w->record_bytes,w->record_size,w->texture_base))
    return w->source_error?w->source_error:w->record_kind==14&&w->stream_load->track_error?w->stream_load->track_error:
     w->record_kind==20&&w->stream_load->sound_error?w->stream_load->sound_error:
     w->record_kind==18&&w->stream_load->marker.native_error?w->stream_load->marker.native_error:
     w->record_kind==21&&w->stream_load->course.native_error?w->stream_load->course.native_error:
     w->record_kind==22&&w->stream_load->avalanche.error?w->stream_load->avalanche.error:
     w->record_kind==13&&w->stream_load->property_error?w->stream_load->property_error:
     (w->record_kind==17&&w->stream_load->trigger.error?w->stream_load->trigger.error:
     (w->record_kind==16&&w->stream_load->record16_error?w->stream_load->record16_error:
     (w->record_kind==12&&w->stream_load->record12_error?w->stream_load->record12_error:EIO)));
   if(w->record_heap)free(w->record_bytes);w->record_heap=0;w->record_bytes=NULL;w->record_read=w->record_size=0;
   w->record_existing=0;w->record_admitted=0;w->header_used=0;--w->records_remaining;
  }
 }
 if(!w->records_remaining)w->scratch_cursor=w->scratch_size;
 return 0;
}
int ssx3_grid_world_stream_pump(struct ssx3_grid_world *w)
{
 if(!w||!w->stream||!w->stream_request||w->closing)return EINVAL;
 if(!w->stream_pacing||!w->stream_pacing->process)return ENODATA;
 if(w->stream_error)return w->stream_error;
 int error=feed_records(w);if(error){if(error!=EAGAIN)w->stream_error=error;return error;}
 if(w->scratch_cursor<w->scratch_size)return EAGAIN;
 w->scratch_cursor=w->scratch_size=0;
next_segment:
 if(!w->stream_segment){
  if(w->stream_pacing->enabled&&!stream_pacing_ready(w->stream_pacing))return EAGAIN;
  error=ssx3_native_strm_take(w->stream,0,&w->stream_segment);
  if(error){if(!w->stream_error)w->stream_error=error;return error;}
  if(w->stream_segment)w->stream_pacing->remaining=w->stream_pacing->interval;
 }
 if(w->stream_segment){
  struct ssx3_native_strm_segment *segment=w->stream_segment;
  if(!w->segment_decoded){
   bool committed=false;
   if(!w->segment_pinned){error=ssx3_native_strm_segment_pin_attempt(segment,&committed);if(committed)w->segment_pinned=1;if(error){w->stream_error=error;return error;}}
   if(segment->extent<8){w->stream_error=EINVAL;return EINVAL;}
   size_t allocation=0,written=0;
   enum ssx3_scene_expand_status status=ssx3_scene_refpack_allocation(segment->bytes+8,segment->extent-8,&allocation);
   if(status==SSX3_SCENE_EXPAND_OK&&allocation<=0x14000)
    status=ssx3_scene_refpack_decode(segment->bytes+8,segment->extent-8,w->stream_scratch,0x14000,&written);
   if(status!=SSX3_SCENE_EXPAND_OK||allocation>0x14000){w->stream_error=EOPNOTSUPP;return w->stream_error;}
   w->scratch_size=written;w->scratch_cursor=0;w->segment_decoded=1;
  }
  error=return_segment(w);if(error){w->stream_error=error;return error;}
  error=feed_records(w);if(error){if(error!=EAGAIN)w->stream_error=error;return error;}
  if(!w->stream_pacing->enabled&&w->scratch_cursor==w->scratch_size){w->scratch_cursor=w->scratch_size=0;goto next_segment;}
 }
 bool finished=false;error=ssx3_native_strm_finished(w->stream,0,&finished);if(error){w->stream_error=error;return error;}
 if(!finished)return EAGAIN;
 if(w->records_remaining||w->header_used||w->record_bytes){
  /* Observed group2/group33 CEND: the last kind22 header ends at the
   * exact end of decompressed input. 1A5790 publishes state3 after the real
   * STRM finish without calling its NULL dispatcher or decrementing count. */
  if(w->records_remaining!=1||w->header_used!=8||!w->record_admitted||
     w->record_existing||w->record_kind!=22||w->record_size||w->record_bytes||
     !ssx3_world_resource_detach_unpublished(&w->stream_load->avalanche.pending)){
   w->stream_error=EINVAL;return EINVAL;
  }
 }
 error=ssx3_native_strm_release_owned(w->stream,&w->stream_request);
 if(error){w->stream_error=error;if(!w->stream_request)operation_error(w,error);}
 return error;
}
