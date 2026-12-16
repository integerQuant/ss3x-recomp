#include "grid/resources/descriptor.h"
#include "scene/particles/curve.h"
#include "scene/settings/setting_actor.h"
#include "rendering/startup/process.h"
#include "rendering/renderer/grid_cache.h"
#include "rendering/renderer/owner.h"
#include "rendering/textures/texture_table.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/frames/source.h"
#include "rendering/frames/drain.h"
#include "rendering/frames/frame.h"
#include "scene/patches/tile_registry.h"
#include "scene/patches/tile_asset.h"
#include "scene/patches/model_asset.h"
#include "scene/patches/model_submit.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int ssx3_test_grid_emitters(void)
{
 struct ssx3_render_world world={0};
 ssx3_render_world_initialize(&world);
 const float scale=world.globals.effect_size_scale;
 const struct {
  float center,spread,end,origin,variation,delta;
 } cases[]={
  {25.0f,15.0f,100.0f,1250.0f,7500.0f,37500.0f},
  {67.6f,25.0f,0.0f,15049.9990234375f,12500.0f,-33800.0f}
 };
 for(unsigned i=0;i<sizeof cases/sizeof cases[0];i++){
  struct ssx3_particle_emitter_parameters p={0};
  struct ssx3_particle_emitter emitter={0};
  float words[56]={0};
  words[2]=0.5f;words[3]=1.5f;words[4]=cases[i].center;words[5]=1.5f;
  words[6]=cases[i].spread;words[8]=0.012f;words[51]=cases[i].end;
  memcpy(&p,words,sizeof p);p.count=150;
  if(ssx3_particle_emitter_configure(&emitter,&p,world.identity_matrix,world.zero_vector,&world.random))return 0;
  if(scale*emitter.curve.radius_origin!=cases[i].origin||
     scale*emitter.curve.radius!=cases[i].variation||
     scale*emitter.curve.radius_delta!=cases[i].delta)return 0;
 }
 return 1;
}

int ssx3_test_grid_edges(void)
{
 struct ssx3_render_world world={0};
 struct ssx3_renderer_grid_cache cache={0};
 struct ssx3_renderer_grid_patch patch={0};
 world.grid_basis_dirty=1;
 int ok=0;
 if(!ssx3_renderer_grid_cache_publish_storage(&cache,&world,3)||
    !ssx3_renderer_grid_category_open(&cache,0,1,NULL,0)||
    !ssx3_renderer_grid_category_open(&cache,1,3,NULL,0))goto done;
 patch.coefficients[3][2][0]=64.0f;
 patch.coefficients[2][3][1]=64.0f;
 struct ssx3_renderer_grid_cache_entry *first=ssx3_renderer_grid_cache_resolve(&cache,0,&patch,patch.texture_selector);
 if(!first||!ssx3_renderer_grid_cache_retain_reader(&cache,first))goto done;
 const unsigned char *base=cache.vertices.bytes+first->range.first_vertex*36u;
 unsigned char original[64*36];memcpy(original,base,sizeof original);
 patch.coefficients[3][3][0]=64.03125f;
 patch.coefficients[2][3][1]=-64.0f;
 patch.coefficients[3][3][1]=64.0f;
 patch.uv.corner[0][0]=0.75f;
 struct ssx3_renderer_grid_cache_entry *next=ssx3_renderer_grid_cache_resolve(&cache,1,&patch,patch.texture_selector);
 ssx3_renderer_grid_cache_release_reader(&cache,first);
 if(!next||memcmp(original,base,sizeof original))goto done;
 const unsigned char *second=cache.vertices.bytes+next->range.first_vertex*36u;
 for(unsigned i=0;i<8;i++)
  if(memcmp(base+(i*8+7)*36,second+(7-i)*8*36,12))goto done;
 if(memcmp(second+12,&patch.uv.corner[0][0],4))goto done;
 unsigned char raw[64*36];
 ssx3_renderer_grid_evaluate_positions(&world,raw,patch.coefficients);
 if(!memcmp(second,raw,12)||memcmp(second+36,raw+36,12))goto done;
 patch.coefficients[3][2][0]=128.0f;
 patch.coefficients[2][3][2]=2.0f;
 patch.coefficients[1][3][2]=-2.0f;
 next=ssx3_renderer_grid_cache_resolve(&cache,257,&patch,patch.texture_selector);
 if(!next||memcmp(cache.vertices.bytes+next->range.first_vertex*36u,raw,12))goto done;
 if(!ssx3_renderer_grid_cache_reset(&cache)||!ssx3_renderer_grid_category_open(&cache,1,1,NULL,0))goto done;
 patch.coefficients[2][3][2]=patch.coefficients[1][3][2]=0.0f;
 next=ssx3_renderer_grid_cache_resolve(&cache,1,&patch,patch.texture_selector);
 ok=next&&!memcmp(cache.vertices.bytes+next->range.first_vertex*36u,raw,12);
done:
 return ssx3_renderer_grid_cache_close(&cache)&&ok;
}

static int tile_slots_empty(const struct ssx3_patch_tile_key *key)
{
 struct ssx3_patch_tile_asset *primary=ssx3_patch_tile_acquire_primary(key);
 struct ssx3_patch_tile_asset *secondary=ssx3_patch_tile_acquire_secondary(key);
 int empty=!primary&&!secondary;
 if(primary)ssx3_patch_tile_release(primary);
 if(secondary)ssx3_patch_tile_release(secondary);
 return empty;
}

/* Caller supplies the real decoded BAM XDB and its group-2 kind-15 record,
 * while the renderer world is live and has no queued world readers. */
int ssx3_test_grid_setting(struct ssx3_renderer_process *process,
 const void *xdb,size_t xdb_size,const void *record,size_t record_size,
 const void *patch,size_t patch_size,const void *normals,size_t normals_size,
 const void *texture0,size_t texture0_size,const void *texture11,size_t texture11_size,
 const void *tile23,size_t tile23_size,const void *tile24,size_t tile24_size,
 const void *model_bytes,size_t model_size,const void *material_bytes,size_t material_size,
 const void *model_tile_bytes,size_t model_tile_size,const void *texture35,size_t texture35_size,
 const void *texture10,size_t texture10_size,
 const void *object_model,size_t object_model_size,const void *object_record,size_t object_record_size,
 const void *object_material,size_t object_material_size,const void *texture17,size_t texture17_size)
{
 struct ssx3_grid_descriptor descriptor={0};
 struct ssx3_grid_world grid={0};
 struct ssx3_grid_world_load load={0};
 struct ssx3_scene_setting_world setting_world={0};
 struct ssx3_scene_setting_actor settings={0};
 struct ssx3_patch_tile_asset *primary=NULL,*secondary=NULL;
 struct ssx3_patch_tile_asset *primary_reuse=NULL,*secondary_reuse=NULL;
 struct ssx3_patch_tile_asset *model_tile=NULL;
 struct ssx3_patch_tile_key *key=NULL;
 struct ssx3_patch_model_asset *model=NULL;
 struct ssx3_patch_binding *material=NULL;
 struct ssx3_grid_backend_context backend={0};
 int error=0;const char *stage="descriptor admission";
 if(!process||!process->world||!process->renderer||!process->geometry||
    !xdb||!record||!patch||!normals||!texture0||!texture11||!tile23||!tile24||
    !model_bytes||!material_bytes||!model_tile_bytes||!texture35||!texture10||
    !object_model||!object_record||!object_material||!texture17)return EINVAL;
 struct ssx3_render_world *renderer_world=process->world;
 struct ssx3_renderer *r=&process->renderer->renderer;
 struct ssx3_command_banks *banks=&process->renderer->commands;
 struct ssx3_renderer_grid_cache *cache=process->geometry;
 if(!ssx3_renderer_is_source(r)||banks->bank[0].used||banks->bank[1].used||
    r->textures.entry[0]||r->textures.entry[11]||r->textures.entry[35])return EBUSY;
 unsigned char ready=0;
 if(!ssx3_renderer_frame_ready(process->renderer,&ready)||!ready)return EBUSY;
 ssx3_native_renderer_frame(r,banks);
 if(ssx3_renderer_has_error(r))return EIO;
 if(banks->bank[0].used||banks->bank[1].used)return EBUSY;
 if(!ssx3_grid_descriptor_decode(&descriptor,xdb,xdb_size))return EINVAL;
 if(descriptor.section_count!=49||descriptor.group_count<=2||
    descriptor.groups[2].records!=1214||!descriptor.groups[1].records||record_size!=4356||
    tile23_size!=116546||tile24_size!=127284||model_size!=192||
    material_size!=20||model_tile_size!=35626){error=EINVAL;goto done;}
 uint16_t texture_base=(uint16_t)descriptor.shared_counts[9];
 if(texture_base!=788||texture10_size!=262272){error=EINVAL;goto done;}
 stage="setting actor";
 ssx3_scene_setting_actor_initialize(&settings,&setting_world);
 if(!ssx3_scene_setting_actor_resize(&settings,descriptor.section_count)){error=ENOMEM;goto done;}
 if(!ssx3_grid_world_open_descriptor(&grid,renderer_world,&descriptor)){error=EIO;goto done;}
 ssx3_grid_backend_context_initialize(&backend);
 if(!ssx3_grid_world_bind_backend(&grid,&backend)||!ssx3_grid_world_bind_settings(&grid,&settings)||
    !ssx3_grid_world_open_category(&grid,0,descriptor.sections[0].resource_counts)||
    !ssx3_grid_world_open_group(&grid,0,descriptor.groups[0].records)||
    !ssx3_grid_world_open_category(&grid,1,descriptor.sections[1].resource_counts)||
    !ssx3_grid_world_open_group(&grid,1,descriptor.groups[1].records)||
    !ssx3_grid_world_open_group(&grid,2,descriptor.groups[2].records)){error=EIO;goto done;}
 /* The source's true empty sentinel still invokes the setting consumer. */
 if(!ssx3_grid_world_load(&grid,&load,0,15,0,NULL,0,0)||
    !settings.slots[0].opened||setting_world.layers[0].kind!=3||
    setting_world.layers[0].entry_count!=0||!grid.categories[0]->slots[15][0].empty||
    !ssx3_grid_world_retire_group(&grid,0)||settings.slots[0].opened){error=EIO;goto done;}
 stage="patch and normals";
 if(!ssx3_grid_world_load(&grid,&load,2,26,1,normals,normals_size,0)||
    !ssx3_grid_world_load(&grid,&load,2,1,1,patch,patch_size,texture_base)||
    !ssx3_grid_world_load(&grid,&load,2,23,1,tile23,tile23_size,0)||
    !ssx3_grid_world_load(&grid,&load,2,23,257,model_tile_bytes,model_tile_size,0)||
    !ssx3_grid_world_load(&grid,&load,2,24,1,tile24,tile24_size,0)||
    cache->category[1].admitted||!ssx3_grid_world_category_ready(&grid,1)){error=EIO;goto done;}
 key=ssx3_patch_tile_key_admit(&process->renderer->patch_tiles,1);
 primary=ssx3_patch_tile_acquire_primary(key);secondary=ssx3_patch_tile_acquire_secondary(key);
 if(!primary||!secondary||!primary->tile.position_count||!primary->tile.normal_color_count||
    !primary->tile.texcoord_count||!secondary->tile.normal_color_count||
    primary->related_normals!=grid.categories[1]->slots[26][0].object){error=EIO;goto done;}
 stage="setting publication";
 if(!ssx3_grid_world_load(&grid,&load,2,15,1,record,record_size,0)){error=EIO;goto done;}
 if(setting_world.layers[1].entry_count!=14||
    !setting_world.layers[1].channels||!setting_world.layers[1].channels[0]||
    !setting_world.layers[1].channels[0]->opened||!settings.slots[1].opened||
    !setting_world.layers[1].channels[11]||!setting_world.layers[1].channels[11]->opened){error=EIO;goto done;}
 if(!ssx3_scene_setting_actor_select(&settings,1)||setting_world.current_layer!=1){error=EIO;goto done;}
 struct ssx3_scene_setting_asset *channel=setting_world.layers[1].channels[11];
 if(!channel->layer.map){error=EIO;goto done;}
 struct ssx3_scene_setting_query query;
 ssx3_scene_setting_query_initialize(&query,&setting_world.default_name);
 if(!ssx3_scene_setting_query_update(&query,&channel->layer,&setting_world.default_name,
     channel->layer.map->origin[0],channel->layer.map->origin[1],-1.0f)){error=EIO;goto done;}
 stage="model and material admission";
 if(!ssx3_grid_world_open_group(&grid,0,descriptor.groups[0].records)||
    !ssx3_grid_world_load(&grid,&load,0,0,4609,material_bytes,material_size,0)||
    !ssx3_grid_world_load(&grid,&load,1,2,35841,model_bytes,model_size,0)){error=EIO;goto done;}
 material=grid.categories[1]->slots[0][18].object;
 model=grid.categories[1]->slots[2][140].object;
 if(!material||material->texture[0]!=35||material->texture[1]!=-1||material->flags!=0x00030001u||
    !model||model->model.part_count!=1||model->binding_count!=1||model->bindings[0]!=material||
    !ssx3_grid_world_retire_group(&grid,0)||grid.categories[1]->slots[0][18].object||
    model->bindings[0]->texture[0]!=35){error=EIO;goto done;}
 if(!ssx3_grid_world_open_group(&grid,0,descriptor.groups[0].records)||
    !ssx3_grid_world_load(&grid,&load,0,0,4609,material_bytes,material_size,0)||
    grid.categories[1]->slots[0][18].object==material||model->bindings[0]!=material||
    !ssx3_grid_world_retire_group(&grid,0)||model->bindings[0]->texture[0]!=35){error=EIO;goto done;}
 stage="real model pose";
 float pose_matrix[1][16],cached_matrix[16];
 struct ssx3_scene_pose pose={.root_transform=renderer_world->identity_matrix};
 struct ssx3_scene_light_subject pose_subject={.pose=&pose};
 if(model->model.parts[0].parent!=-1||
    !ssx3_scene_pose_world_transform(&pose_subject,&model->model,1.0f,0,pose_matrix[0])){error=EIO;goto done;}
 for(unsigned i=0;i<16;i++)if(pose_matrix[0][i]!=renderer_world->identity_matrix[i]){error=EIO;goto done;}
 pose.world_matrices=pose_matrix;pose.world_matrix_count=1;pose.world_matrices_ready=1;
 if(!ssx3_scene_pose_world_transform(&pose_subject,&model->model,1.0f,0,cached_matrix)||
    memcmp(cached_matrix,pose_matrix[0],sizeof cached_matrix)){error=EIO;goto done;}
 stage="pose hierarchy and backing";
 const float child[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 1,0,0,1};
 const float parent[16]={0,1,0,0, -1,0,0,0, 0,0,1,0, 0,2,0,1};
 const float root[16]={2,0,0,0, 0,3,0,0, 0,0,1,0, 4,0,0,1};
 const float expected[16]={0,3,0,0, -2,0,0,0, 0,0,1,0, 4,18,0,1};
 struct ssx3_patch_model_part hierarchy[2]={{.parent=1,.transform=child},{.parent=-1,.transform=parent}};
 struct ssx3_patch_model hierarchy_model={.parts=hierarchy,.part_count=2,.part_capacity=2};
 struct ssx3_scene_pose hierarchy_pose={.root_transform=root};
 struct ssx3_scene_light_subject hierarchy_subject={.pose=&hierarchy_pose};
 float composed[16];
 if(!ssx3_scene_pose_world_transform(&hierarchy_subject,&hierarchy_model,2.0f,0,composed)||
    memcmp(composed,expected,sizeof expected)){error=EIO;goto done;}
 hierarchy_pose.root_transform=NULL;
 if(ssx3_scene_pose_world_transform(&hierarchy_subject,&hierarchy_model,2.0f,0,composed)){error=EIO;goto done;}
 hierarchy_pose.root_transform=root;hierarchy[1].parent=0;
 if(ssx3_scene_pose_world_transform(&hierarchy_subject,&hierarchy_model,2.0f,0,composed)){error=EIO;goto done;}
 hierarchy[1].parent=-1;hierarchy[1].transform=NULL;
 if(ssx3_scene_pose_world_transform(&hierarchy_subject,&hierarchy_model,2.0f,0,composed)){error=EIO;goto done;}
 model_tile=ssx3_patch_tile_acquire_primary(model->model.descriptor.primary_tile);
 if(!model_tile||!model_tile->tile.position_count){error=EIO;goto done;}
 stage="texture publication";
 if(!ssx3_grid_world_open_group(&grid,3,descriptor.groups[3].records)||
    !ssx3_grid_world_load(&grid,&load,3,9,255,texture0,texture0_size,texture_base)||
    !ssx3_grid_world_load(&grid,&load,3,9,3071,texture11,texture11_size,texture_base)||
    !ssx3_grid_world_load(&grid,&load,3,9,9215,texture35,texture35_size,texture_base)||
    !ssx3_grid_world_load(&grid,&load,3,9,4607,texture17,texture17_size,texture_base)||
    !ssx3_grid_world_load(&grid,&load,3,10,255,texture10,texture10_size,texture_base)||
    !r->textures.entry[0]||!r->textures.entry[11]||!r->textures.entry[35]||!r->textures.entry[17]||
    !r->textures.entry[texture_base]){error=EIO;goto done;}
 struct ssx3_grid_texture *lightmap=grid.shared->slots[10][0].object;
 if(!lightmap||lightmap->id!=texture_base||!lightmap->ready){error=EIO;goto done;}
 stage="real model patch queue";
 struct ssx3_patch_source_world patch_world={0};
 /* Real record 236 refers to model and material selector 1. Each group is
  * a real native owner, and model retirement must wait for the object. */
 stage="real kind-3 publication and draw";
 if(!ssx3_grid_world_open_group(&grid,0,descriptor.groups[0].records)||
    !ssx3_grid_world_open_group(&grid,4,descriptor.groups[4].records)||
    !ssx3_grid_world_load(&grid,&load,0,0,1,object_material,object_material_size,0)||
    !ssx3_grid_world_load(&grid,&load,4,2,1,object_model,object_model_size,0)||
    !ssx3_grid_world_load(&grid,&load,0,3,1,object_record,object_record_size,0)){error=EIO;goto done;}
 struct ssx3_grid_object *grid_object=grid.categories[1]->slots[3][0].object;
 struct ssx3_patch_model_asset *grid_model=grid.categories[1]->slots[2][0].object;
 if(!grid_object||!grid_model||grid_object->model!=grid_model||!grid_model->dependent_readers||
    ssx3_grid_world_retire_group(&grid,4)||!ssx3_grid_object_draw(grid_object,r,&patch_world,NULL,0,NULL,0,NULL)||
    !r->previous_patch_record){error=EIO;goto done;}
 ssx3_command_bank_sort(r,banks);ssx3_command_bank_execute_before(banks,r,64);
 if(ssx3_renderer_has_error(r)||!r->graphics->packet_count||!ssx3_graphics_flush(r->graphics)||
    ssx3_grid_world_retire_group(&grid,4)||!ssx3_command_bank_reset(banks,(unsigned)r->frame_number%2)||
    !ssx3_grid_world_retire_group(&grid,0)||grid_model->dependent_readers||
    !ssx3_grid_world_retire_group(&grid,4)){error=EIO;goto done;}
 ssx3_native_renderer_frame(r,banks);
 if(ssx3_renderer_has_error(r)){error=EIO;goto done;}
 stage="real model patch queue";
 struct ssx3_patch_source_object patch_object={.model=&model->model,.secondary_tile=key,.scale=1.0f,.variant=0};
 struct ssx3_patch_model_request request={.object=&patch_object,.bindings=model->bindings,
  .binding_count=model->binding_count,.transform=renderer_world->identity_matrix,.blend=1.0f};
 ssx3_renderer_restore_standard_transform(r);
 /* The original high-selector branch binds slot0. This inherited stage is
  * consumed before the patch's independent material texture35. */
 r->current_draw_state->texture_id[2]=4096;
 if(!ssx3_renderer_submit_patch_model(r,&patch_world,&request)||!r->previous_patch_record||
    ssx3_patch_tile_publish_primary(&process->renderer->patch_tiles,257,NULL)||
    ssx3_patch_tile_publish_secondary(&process->renderer->patch_tiles,1,NULL)||
    !model->queued_readers||ssx3_grid_world_retire_group(&grid,1)||
    ssx3_renderer_texture_remove(r,35)||!r->textures.entry[0]->queued_readers||
    ssx3_renderer_texture_remove(r,0)){error=EIO;goto done;}
 struct ssx3_command_record *patch_record=r->previous_patch_record;
 if(!ssx3_renderer_submit_patch_model(r,&patch_world,&request)||r->previous_patch_record!=patch_record){error=EIO;goto done;}
 ssx3_command_bank_sort(r,banks);ssx3_command_bank_execute_before(banks,r,64);
 if(ssx3_renderer_has_error(r)||!r->graphics->packet_count||!ssx3_graphics_flush(r->graphics)||
    !ssx3_patch_tile_publish_primary(&process->renderer->patch_tiles,257,NULL)||
    !ssx3_patch_tile_publish_primary(&process->renderer->patch_tiles,257,model_tile)||
    !ssx3_patch_tile_publish_secondary(&process->renderer->patch_tiles,1,NULL)||
    !ssx3_patch_tile_publish_secondary(&process->renderer->patch_tiles,1,secondary)){error=EIO;goto done;}
 if(!model->queued_readers||ssx3_grid_world_retire_group(&grid,1)){error=EIO;goto done;}
 /* This helper explicitly consumed the whole bank above. Retire that real
  * root before a frame sorts its current bank; never re-sort consumed work. */
 if(!ssx3_command_bank_reset(banks,(unsigned)r->frame_number%2)){error=EIO;goto done;}
 /* A real frame rotates the source command bank and chain state. */
 ssx3_native_renderer_frame(r,banks);
 if(ssx3_renderer_has_error(r)||
    !ssx3_renderer_submit_patch_model(r,&patch_world,&request)||
    ssx3_patch_tile_publish_primary(&process->renderer->patch_tiles,257,NULL)||
    ssx3_patch_tile_publish_secondary(&process->renderer->patch_tiles,1,NULL)||
    !ssx3_command_bank_reset(banks,(unsigned)r->frame_number%2)||
    !ssx3_patch_tile_publish_primary(&process->renderer->patch_tiles,257,NULL)||
    !ssx3_patch_tile_publish_primary(&process->renderer->patch_tiles,257,model_tile)||
    !ssx3_patch_tile_publish_secondary(&process->renderer->patch_tiles,1,NULL)||
    !ssx3_patch_tile_publish_secondary(&process->renderer->patch_tiles,1,secondary)){error=EIO;goto done;}
 stage="queue admission";
 struct ssx3_renderer_grid_patch *object=grid.categories[1]->slots[1][0].object;
 if(!object||!ssx3_renderer_grid_cache_bind(cache,r)||
    !ssx3_renderer_grid_enqueue(cache,r,object,0)||
    !ssx3_renderer_grid_scene_submit(cache,&grid.scene,r,banks)||!cache->queued_readers||
    ssx3_grid_world_retire_group(&grid,2)||ssx3_renderer_process_close(process)!=EBUSY){error=EIO;goto done;}
 if(!tile_slots_empty(key)||!primary->tile.position_count||!secondary->tile.normal_color_count||
    !r->textures.entry[11]->queued_readers||!r->textures.entry[texture_base]->queued_readers||
    ssx3_grid_world_retire_group(&grid,3)||ssx3_renderer_texture_remove(r,11)||
    !r->textures.entry[texture_base]){error=EIO;goto done;}
 ssx3_renderer_restore_standard_transform(r);
 stage="command consumption";
 ssx3_command_bank_sort(r,banks);
 ssx3_command_bank_execute_before(banks,r,64);
 if(ssx3_renderer_has_error(r)||cache->queued_readers||!r->graphics->packet_count||
    !ssx3_graphics_flush(r->graphics)){error=EIO;goto done;}
 stage="unexecuted bank retirement";
 if(!ssx3_renderer_grid_enqueue(cache,r,object,0)||
    !ssx3_renderer_grid_scene_submit(cache,&grid.scene,r,banks)||!cache->queued_readers||
    !ssx3_command_bank_reset(banks,(unsigned)r->frame_number%2)||cache->queued_readers){error=EIO;goto done;}
 stage="world group retirement";
 if(model->queued_readers&&ssx3_grid_world_retire_group(&grid,1)){error=EIO;goto done;}
 if(!ssx3_command_bank_reset(banks,0)||!ssx3_command_bank_reset(banks,1)||model->queued_readers){error=EIO;goto done;}
 if(!ssx3_grid_world_retire_group(&grid,2)||!ssx3_grid_world_retire_group(&grid,1)||
    !ssx3_grid_world_retire_group(&grid,3)||r->textures.entry[0]||r->textures.entry[11]||
    r->textures.entry[35]||r->textures.entry[17]||r->textures.entry[texture_base]){error=EIO;goto done;}
 if(cache->category[1].admitted){error=EIO;goto done;}
 if(settings.slots[1].opened||setting_world.layers[1].channels){error=EIO;goto done;}
 if(!cache->normal_owner||!cache->normal_table){error=EIO;goto done;}
 stage="category and tile reuse";
 if(!ssx3_grid_world_open_group(&grid,0,descriptor.groups[0].records)||
    !ssx3_grid_world_open_group(&grid,1,descriptor.groups[1].records)||
    !ssx3_grid_world_open_group(&grid,2,descriptor.groups[2].records)||
    !ssx3_grid_world_open_group(&grid,3,descriptor.groups[3].records)||
    !ssx3_grid_world_load(&grid,&load,3,9,255,texture0,texture0_size,texture_base)||
    !ssx3_grid_world_load(&grid,&load,3,9,3071,texture11,texture11_size,texture_base)||
    !ssx3_grid_world_load(&grid,&load,3,9,9215,texture35,texture35_size,texture_base)||
    !ssx3_grid_world_load(&grid,&load,3,9,4607,texture17,texture17_size,texture_base)||
    !ssx3_grid_world_load(&grid,&load,3,10,255,texture10,texture10_size,texture_base)||
    !ssx3_grid_world_load(&grid,&load,0,0,4609,material_bytes,material_size,0)||
    !ssx3_grid_world_load(&grid,&load,1,2,35841,model_bytes,model_size,0)||
    !ssx3_grid_world_load(&grid,&load,2,26,1,normals,normals_size,0)||
    !ssx3_grid_world_load(&grid,&load,2,1,1,patch,patch_size,texture_base)||
    !ssx3_grid_world_load(&grid,&load,2,23,1,tile23,tile23_size,0)||
    !ssx3_grid_world_load(&grid,&load,2,24,1,tile24,tile24_size,0)||
    !ssx3_grid_world_category_ready(&grid,1)){error=EIO;goto done;}
 primary_reuse=ssx3_patch_tile_acquire_primary(key);secondary_reuse=ssx3_patch_tile_acquire_secondary(key);
 if(!primary_reuse||!secondary_reuse||primary_reuse==primary||secondary_reuse==secondary||
    !ssx3_grid_world_retire_group(&grid,1)||!ssx3_grid_world_retire_group(&grid,2)||
    !ssx3_grid_world_retire_group(&grid,0)||!ssx3_grid_world_retire_group(&grid,3)||
    cache->category[1].admitted||!tile_slots_empty(key)){
  error=EIO;goto done;
 }
done:
 if(error)fprintf(stderr,"grid fixture: stage=%s error=%d renderer=%d readers=%zu packets=%u\n",stage,error,r->native_error,cache->queued_readers,r->graphics->packet_count);
 if(error&&!ssx3_command_banks_abandon(banks)){
  fprintf(stderr,"grid fixture retained command readers\n");abort();
 }
 if(!error){
  if(banks->traversal_depth||!ssx3_command_bank_reset(banks,0)||!ssx3_command_bank_reset(banks,1)){
   fprintf(stderr,"grid fixture retained bank roots\n");abort();
  }
  ssx3_command_bank_select(banks,(unsigned)r->frame_number%2);
 }
 if(grid.world){
  int retired_error=0;
  if(!ssx3_grid_world_load_close(&grid,&load)||
     !ssx3_grid_world_close(&grid,&retired_error)||retired_error){
   /* No owner may outlive the stack on this fixture failure path. */
   fprintf(stderr,"grid fixture retained world after error %d\n",error);abort();
  }
 }
 if(primary)ssx3_patch_tile_release(primary);
 if(secondary)ssx3_patch_tile_release(secondary);
 if(primary_reuse)ssx3_patch_tile_release(primary_reuse);
 if(secondary_reuse)ssx3_patch_tile_release(secondary_reuse);
 if(model_tile)ssx3_patch_tile_release(model_tile);
 ssx3_scene_setting_actor_close(&settings);
 ssx3_grid_descriptor_close(&descriptor);
 return error;
}
