#include "scene/patches/geometry.h"
#include "scene/patches/group_asset.h"
#include "scene/patches/model_asset.h"
#include "scene/patches/tile_asset.h"
#include "runtime/render/geometry_cache.h"
#include "runtime/render/frame_version.h"
#include "scene/mesh/shader.h"
#include "scene/mesh/secondary_shader.h"
#include "rendering/frames/gameplay_scene_draw.h"
#include "rendering/renderer/renderer.h"
#include "runtime/vulkan/surface.h"
#include "runtime/vulkan/antialias.h"
#include "platform/common/render_limits.h"
#include "platform/common/graphics_factory.h"
#include "rendering/textures/images.h"
#include "rendering/textures/texture_decode.h"
#include "rendering/renderer/clear.h"
#include "runtime/render/frame_replay.h"
#include <assert.h>
#include <math.h>
/* Real immutable GPU ownership, mutation and reuse. This is a component test,
 * not a title startup or evidence of independent display redraw. */
static void version_pixels(struct ssx3_vk_context *c,struct ssx3_vk_image *image,
 const unsigned char expected[4])
{
 unsigned char pixels[4*4*4];struct ssx3_vk_transfer transfer={0};
 assert(image);
 assert(ssx3_vk_images_readback(c,&transfer,image,NULL,pixels,sizeof pixels,NULL,0)==SSX3_VK_OK);
 assert(ssx3_vk_transfer_close(c,&transfer)==SSX3_VK_OK);
 for(unsigned i=0;i<sizeof pixels;i++)assert(pixels[i]==expected[i%4]);
}
static void version_clear(struct ssx3_vk_context *c,
 struct ssx3_native_render_frame_version *frame,struct ssx3_vk_image *image,
 const unsigned char rgba[4])
{
 struct ssx3_vk_runtime_draw_target target={.color=image};
 struct ssx3_native_render_frame_clear captured={.aspects=SSX3_CLEAR_COLOR};
 memcpy(captured.rgba,rgba,4);
 assert(ssx3_native_render_frame_capture_clear(frame,&target,&captured)==SSX3_VK_OK);
 ssx3_native_graphics_clear clear={.aspects=SSX3_CLEAR_COLOR};memcpy(clear.rgba,rgba,4);
 struct ssx3_native_image_clear work={0};
 assert(ssx3_native_image_clear_begin(c,&work,image,0,NULL,&clear)==SSX3_VK_OK);
 assert(ssx3_native_image_clear_finish(&work)==SSX3_VK_OK);
 assert(ssx3_native_image_clear_close(&work)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_capture_commit(frame,0)==SSX3_VK_OK);
}
static void check_target_changes(struct ssx3_vk_context *context)
{
 struct ssx3_native_texture *color=NULL,*shadow=NULL;
 assert(ssx3_native_texture_create(context,&color,4,4,1,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,NULL)==SSX3_VK_OK);
 assert(ssx3_native_texture_create(context,&shadow,2,2,1,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,NULL)==SSX3_VK_OK);
 struct ssx3_native_surface *front=NULL;
 assert(ssx3_native_texture_level_acquire(color,0,&front)==SSX3_VK_OK);
 struct ssx3_native_target_change q={.color=front,.texture=shadow};
 assert(ssx3_native_targets_change(context,&q)==SSX3_VK_ARGUMENT&&!q.acquired&&!q.switched);
 q.texture=NULL;
 assert(!ssx3_native_targets_change(context,&q)&&q.switched&&q.next_color==front&&q.width==4&&q.height==4&&q.samples==1);
 assert(q.acquired==1&&!q.released&&ssx3_native_texture_references(color)==3);
 for(unsigned i=0;i<24;i++){
  q=(struct ssx3_native_target_change){.previous_color=q.next_color,.texture=shadow};
  assert(!ssx3_native_targets_change(context,&q)&&q.switched&&q.acquired==1&&q.released==1&&!q.previous_color);
  assert(q.width==2&&q.height==2&&ssx3_native_texture_references(color)==2&&ssx3_native_texture_references(shadow)==2);
  q=(struct ssx3_native_target_change){.previous_color=q.next_color,.color=front};
  assert(!ssx3_native_targets_change(context,&q)&&q.next_color==front&&q.acquired==1&&q.released==1);
  q=(struct ssx3_native_target_change){.previous_color=q.next_color,.color=front};
  assert(!ssx3_native_targets_change(context,&q)&&q.next_color==front&&ssx3_native_texture_references(color)==3);
 }
 q=(struct ssx3_native_target_change){.previous_color=q.next_color};
 assert(!ssx3_native_targets_change(context,&q)&&!q.acquired&&q.released==1&&!q.next_color&&!q.width);
 assert(!ssx3_native_surface_release(&front)&&ssx3_native_texture_references(color)==1);
 assert(!ssx3_native_texture_release(&color)&&!color);
 assert(!ssx3_native_texture_release(&shadow)&&!shadow);
}
static void check_geometry_pages(void)
{
 struct ssx3_geometry_cache *cache=calloc(1,sizeof *cache);
 unsigned char *source=calloc(1,SSX3_GEOMETRY_PAGE_BYTES);
 assert(cache&&source);
 int hit=0;
 for(unsigned i=0;i<SSX3_GEOMETRY_PAGES;i++){
  source[0]=(unsigned char)(i+1);
  assert(!ssx3_geometry_lookup(cache,source,SSX3_GEOMETRY_PAGE_BYTES,16,&hit)&&!hit);
  struct ssx3_geometry_entry *e=ssx3_geometry_lookup(cache,source,SSX3_GEOMETRY_PAGE_BYTES,16,&hit);
  assert(e&&!hit&&e->offset==i*SSX3_GEOMETRY_PAGE_BYTES);
 }
 source[42]=1;
 assert(!ssx3_geometry_lookup(cache,source,SSX3_GEOMETRY_PAGE_BYTES,16,&hit)&&!hit);
 source[42]=0;source[0]=99;
 for(unsigned i=0;i<2;i++)assert(!ssx3_geometry_lookup(cache,source,SSX3_GEOMETRY_PAGE_BYTES,16,&hit));
 assert(!cache->evictions);
 ssx3_geometry_retire(cache);
 source[0]=1;
 assert(ssx3_geometry_lookup(cache,source,SSX3_GEOMETRY_PAGE_BYTES,16,&hit)&&hit);
 source[0]=99;
 assert(!ssx3_geometry_lookup(cache,source,SSX3_GEOMETRY_PAGE_BYTES,16,&hit));
 struct ssx3_geometry_entry *e=ssx3_geometry_lookup(cache,source,SSX3_GEOMETRY_PAGE_BYTES,16,&hit);
 assert(e&&!hit&&e->offset==SSX3_GEOMETRY_PAGE_BYTES&&cache->evictions==1);
 assert(cache->data[0]==1&&cache->data[e->offset]==99);
 source[0]=2;
 assert(!ssx3_geometry_lookup(cache,source,SSX3_GEOMETRY_PAGE_BYTES,16,&hit)&&!hit);
 free(source);free(cache);
}
static void check_model_strip_range(void)
{
 const unsigned char model[64]={[28]=1,[32]=36,[36]=40,[44]=8,[50]=6,
  [52]=2,[54]=4,[56]=3,[58]=3,[60]=5,[62]=2};
 struct ssx3_patch_group_asset group={0};
 assert(ssx3_patch_group_decode(&group,model,sizeof model,0,1)==SSX3_PATCH_GROUP_OK);
 const struct ssx3_patch_strip *strip=group.source.draw.strips[0];
 struct ssx3_patch_position positions[7]={0};
 struct ssx3_patch_texcoord uv[7]={0};
 struct ssx3_patch_normal_color colors[8]={0};
 for(unsigned i=0;i<7;i++){positions[i].xyz[0]=(float)i;uv[i].uv[1]=(float)(10+i);}
 for(unsigned i=0;i<8;i++){colors[i].normal[2]=(float)(20+i);colors[i].rgba[3]=(float)(30+i);}
 struct ssx3_patch_tile primary={.positions=positions,.position_count=7,.texcoords=uv,.texcoord_count=7,
  .normal_colors=colors,.normal_color_count=7,.generation=1};
 struct ssx3_patch_tile secondary={.normal_colors=colors,.normal_color_count=8,.generation=2};
 struct ssx3_patch_stream_selection streams={&primary,&secondary};
 struct ssx3_native_frame_packet_arena arena={0};
 struct ssx3_patch_command command={.first_vertex=1,.variant=2};
 struct ssx3_native_patch_geometry original={0},packed={0};
 for(unsigned i=0;i<6;i++){
  command.vertex_material=i<2?SSX3_PATCH_COLOR_REFLECTED:i<4?SSX3_PATCH_LIT_DETAIL:SSX3_PATCH_SHADOW;
  if(i==4){command.variant=-1;streams.normal_color=&primary;}
  if(i==5)primary.generation=0;
  assert(ssx3_native_patch_geometry_copy(&original,&command,strip,&streams));
  assert(ssx3_native_patch_geometry_prepare(&packed,&arena,NULL,NULL,&command,strip,&streams));
  assert(original.vertex_count==6&&packed.vertex_count==4&&packed.skipped_vertices==2);
  for(unsigned j=0;j<strip->index_count;j++){
   assert(original.indices[j]==model[52+j*2]&&packed.indices[j]+2==original.indices[j]);
   assert(!memcmp(&packed.vertices[packed.indices[j]],&original.vertices[original.indices[j]],sizeof *packed.vertices));
  }
  ssx3_native_patch_geometry_close(&original);ssx3_native_patch_geometry_close(&packed);
 }
 assert(arena.patch_reused==8*sizeof *packed.vertices);
 primary.position_count=6;
 assert(!ssx3_native_patch_geometry_prepare(&packed,&arena,NULL,NULL,&command,strip,&streams));
 primary.position_count=7;primary.normal_color_count=6;
 assert(!ssx3_native_patch_geometry_prepare(&packed,&arena,NULL,NULL,&command,strip,&streams));
 ssx3_native_frame_packet_arena_close(&arena);
 ssx3_patch_group_close(&group);
}
static void check_patch_clipping(void)
{
 const struct ssx3_patch_bounds box={{-1,-1,-1,1},{1,1,1,1}};
 struct ssx3_vk_patch_uniforms u={.clip_rows={{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}}};
 struct ssx3_vk_shader_viewport viewport={{320,-180,1,0},{320,240,0,0}};
 struct ssx3_vk_runtime_draw_request q={.logical_width=640,.logical_height=480,.width=3840,.height=2160,
  .viewport={0,0,3840,2160,0,1},.scissor_width=3840,.scissor_y=270,.scissor_height=1620,
  .shader_viewport=&viewport,.patch_uniforms=&u};
 assert(!ssx3_patch_outside_view(&box,&q));
 u.clip_rows[0][3]=2.0f;assert(!ssx3_patch_outside_view(&box,&q));
 u.clip_rows[0][3]=2.1f;assert(ssx3_patch_outside_view(&box,&q));
 q.projection_x_scale=.75f;assert(!ssx3_patch_outside_view(&box,&q));
 u.clip_rows[0][3]=-3.0f;assert(ssx3_patch_outside_view(&box,&q));
 u.clip_rows[3][2]=2.0f;assert(!ssx3_patch_outside_view(&box,&q));
 u.clip_rows[3][2]=0;u.clip_rows[0][3]=0;
 u.clip_rows[1][3]=2.1f;assert(ssx3_patch_outside_view(&box,&q));
 q.scissor_y=0;q.scissor_height=2160;assert(!ssx3_patch_outside_view(&box,&q));
 u.clip_rows[3][3]=-1;assert(ssx3_patch_outside_view(&box,&q));
 assert(!ssx3_patch_outside_view(NULL,&q));
}
static void check_packet_reuse(void)
{
 check_patch_clipping();
 struct ssx3_native_frame_packet_arena arena={0};
 struct ssx3_patch_tile_asset tile={0};
 unsigned char positions[24]={0},normal[16]={0},uv[16]={0};
 uint16_t indices[3]={0,1,2};
 struct ssx3_patch_strip strip={.indices=indices,.index_count=3,.admitted_index_count=3};
 struct ssx3_patch_command command={.variant=-1,.vertex_material=SSX3_PATCH_COLOR};
 struct ssx3_patch_stream_selection streams={&tile.tile,&tile.tile};
 struct ssx3_vk_patch_vertex *scratch=NULL;
 uint32_t capacity=0;
 struct ssx3_vk_patch_uniforms uniforms={0};
 struct ssx3_vk_shader_viewport viewport={0};
 struct ssx3_vk_runtime_draw_request q={.indices=indices,.index_count=3,.vertex_layout=SSX3_VK_VERTEX_PATCH,
  .patch_uniforms=&uniforms,.shader_viewport=&viewport};
 struct ssx3_native_frame_packet *packets[6]={0};
 const struct ssx3_vk_runtime_draw_request *copy[6];
 for(unsigned i=0;i<6;i++){
  if(i==0||i==2){
   if(i){assert(ssx3_patch_tile_close(&tile));positions[0]=127;}
   assert(ssx3_patch_tile_decode(&tile,positions,sizeof positions,normal,sizeof normal,uv,sizeof uv)==SSX3_PATCH_TILE_OK);
  }
  if(i==3)command.variant=1;
  if(i==4)command.vertex_material=SSX3_PATCH_LIT_DETAIL;
  if(i==5)command.first_vertex=1;
  struct ssx3_native_patch_geometry owned={0},cached={0};
  assert(ssx3_native_patch_geometry_copy(&owned,&command,&strip,&streams));
  assert(ssx3_native_patch_geometry_prepare(&cached,&arena,&scratch,&capacity,&command,&strip,&streams));
  assert(cached.bounds&&cached.bounds->low[3]==1.0f);
  assert((cached.bounds->high[0]>0)==(i>=2&&i<5));
  q.vertices=cached.vertices;q.vertex_count=cached.vertex_count;
  assert(!ssx3_native_frame_packet_create_arena(&arena,&packets[i],&q));
  copy[i]=ssx3_native_frame_packet_request(packets[i]);
  assert(copy[i]->vertices==cached.vertices&&owned.vertex_count==cached.vertex_count);
  assert(!memcmp(copy[i]->vertices,owned.vertices,owned.vertex_count*sizeof *owned.vertices));
  ssx3_native_patch_geometry_close(&owned);ssx3_native_patch_geometry_close(&cached);
 }
 assert(ssx3_patch_tile_close(&tile));
 assert(copy[0]->vertices==copy[1]->vertices);
 for(unsigned i=2;i<6;i++)assert(copy[i]->vertices!=copy[i-1]->vertices);
 assert(((const struct ssx3_vk_patch_vertex *)copy[0]->vertices)[0].position[0]==0);
 assert(((const struct ssx3_vk_patch_vertex *)copy[2]->vertices)[0].position[0]>0);
 assert(arena.patch_reused==3*sizeof *scratch&&arena.reused_bytes==arena.patch_bytes);
 indices[0]=1;
 for(unsigned i=0;i<6;i++){
  assert(!copy[i]->indices[0]);
  ssx3_native_frame_packet_destroy(&packets[i]);
 }
 ssx3_native_frame_packet_arena_reset(&arena);
 ssx3_native_frame_packet_arena_close(&arena);
 assert(!arena.geometry&&!arena.head&&!arena.geometry_initialized);
 free(scratch);
}
static enum ssx3_vk_status close_test_depth(void *parent)
{
 struct ssx3_vk_image *image=parent;
 return ssx3_vk_image_close(image->owner,image);
}
static void check_shadow_passes(struct ssx3_vk_context *context,ssx3_gpu_gl_surface *surface,
 const struct ssx3_vk_runtime_draw_request *plain,const struct ssx3_vk_runtime_draw_request *query)
{
 struct ssx3_native_texture *textures[3]={0};
 struct ssx3_native_surface *targets[3]={0};
 struct ssx3_native_shadow_pass passes[3]={0};
 struct ssx3_vk_mesh_vertex vertices[3]={
  {.position={-1,-1,0}},{.position={10,-1,0}},{.position={-1,10,0}}};
 struct ssx3_vk_mesh_secondary_uniforms uniforms={.viewport_scale={1,1,1,1},.color_rgba={1,0,0,1}};
 for(unsigned i=0;i<4;i++)uniforms.palette_rows[i][i]=uniforms.final_transform[i][i]=1;
 struct ssx3_vk_runtime_draw_request mesh=*plain;
 mesh.vertex_layout=SSX3_VK_VERTEX_MESH_SECONDARY;mesh.fragment_kind=SSX3_VK_FRAGMENT_MESH_SECONDARY;
 mesh.mesh_secondary_uniforms=&uniforms;mesh.vertices=vertices;mesh.scissor_width=2;
 const struct ssx3_vk_runtime_draw_request *requests[]={&mesh,&mesh,&mesh,&mesh};
 unsigned char expected[3][64];
 for(unsigned i=0;i<3;i++){
  assert(!ssx3_native_texture_create(context,&textures[i],4,4,1,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,NULL));
  assert(!ssx3_native_texture_level_acquire(textures[i],0,&targets[i]));
  struct ssx3_native_image_clear work={0};
  ssx3_native_graphics_clear clear={.aspects=SSX3_CLEAR_COLOR};
  assert(!ssx3_native_image_clear_begin(context,&work,ssx3_native_surface_image(targets[i]),0,NULL,&clear));
  assert(!ssx3_native_image_clear_finish(&work)&&!ssx3_native_image_clear_close(&work));
  passes[i].surface=targets[i];passes[i].end=i+2;passes[i].rgba[1]=40+i*60;
  struct ssx3_native_image_call draw={.operation=SSX3_IMAGE_BATCH_DRAW,.color_surface=targets[i],
   .batch_requests=requests,.batch_count=i?1:2,.clear.aspects=SSX3_CLEAR_COLOR};
  memcpy(draw.clear.rgba,passes[i].rgba,4);
  assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&draw)&&!draw.batch_active);
  struct ssx3_vk_transfer transfer={0};
  assert(!ssx3_vk_images_readback(context,&transfer,ssx3_native_surface_image(targets[i]),NULL,expected[i],64,NULL,0));
  assert(!ssx3_vk_transfer_close(context,&transfer));
  assert(expected[i][0]==255&&expected[i][13]==passes[i].rgba[1]);
 }
 for(unsigned run=0;run<2;run++){
  for(unsigned i=0;i<3;i++){
   assert(!ssx3_native_surface_retain(targets[i]));passes[i].surface=targets[i];
   struct ssx3_native_image_clear work={0};
   ssx3_native_graphics_clear clear={.aspects=SSX3_CLEAR_COLOR};
   assert(!ssx3_native_image_clear_begin(context,&work,ssx3_native_surface_image(targets[i]),0,NULL,&clear));
   assert(!ssx3_native_image_clear_finish(&work)&&!ssx3_native_image_clear_close(&work));
  }
  uint64_t before=context->submitted;
  struct ssx3_native_image_call draw={.operation=SSX3_IMAGE_BATCH_DRAW,.batch_requests=requests,
   .batch_count=4,.shadow_count=3,.shadows=passes};
  passes[1].surface=targets[0];
  assert(ssx3_gpu_gl_surface_native_image(surface,NULL,&draw)==SSX3_VK_ARGUMENT);
  assert(!draw.batch_active&&!draw.shadow_released&&context->submitted==before);
  passes[1].surface=targets[1];
  if(!run){
   requests[2]=plain;
   assert(ssx3_gpu_gl_surface_native_image(surface,NULL,&draw)==SSX3_VK_ARGUMENT);
   assert(!draw.batch_active&&!draw.shadow_released&&context->completed==before+2);
   version_pixels(context,ssx3_native_surface_image(targets[1]),passes[1].rgba);
   before=context->submitted;requests[2]=&mesh;
  }
  assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&draw));
  assert(!draw.batch_active&&!draw.batch_pending&&draw.shadow_released==3&&context->completed==before+1);
  for(unsigned i=0;i<3;i++){
   assert(!passes[i].surface&&ssx3_native_texture_references(textures[i])==2);
   struct ssx3_vk_transfer transfer={0};unsigned char pixels[64];
   assert(!ssx3_vk_images_readback(context,&transfer,ssx3_native_surface_image(targets[i]),NULL,pixels,64,NULL,0));
   assert(!ssx3_vk_transfer_close(context,&transfer)&&!memcmp(expected[i],pixels,64));
  }
 }
 struct ssx3_vk_image depth={0};
 struct ssx3_native_texture *z=NULL,*color=NULL;
 struct ssx3_native_surface *zs=NULL,*front=NULL;
 assert(!ssx3_vk_image_open(context,&depth,4,4,1,VK_FORMAT_D32_SFLOAT_S8_UINT,
  VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
  VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT,SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32));
 assert(!ssx3_native_texture_adopt_image(context,&z,&depth,&depth,close_test_depth));
 assert(!ssx3_native_texture_level_acquire(z,0,&zs));
 assert(!ssx3_native_texture_create(context,&color,4,4,1,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,NULL));
 assert(!ssx3_native_texture_level_acquire(color,0,&front));
 struct ssx3_native_image_clear work={0};
 ssx3_native_graphics_clear clear={.aspects=SSX3_CLEAR_COLOR|SSX3_CLEAR_DEPTH|SSX3_CLEAR_STENCIL,.depth=1.0f};
 assert(!ssx3_native_image_clear_begin(context,&work,ssx3_native_surface_image(front),0,&depth,&clear));
 assert(!ssx3_native_image_clear_close(&work));
 struct ssx3_vk_blit_vertex quad[]={{{0,0},{0,0}},{{4,0},{4,0}},{{0,4},{0,4}},{{4,4},{4,4}}};
 struct ssx3_vk_runtime_draw_request sample=*plain;
 sample.vertex_layout=SSX3_VK_VERTEX_BLIT;sample.fragment_kind=SSX3_VK_FRAGMENT_TEXTURE_OPAQUE;
 sample.vertices=quad;sample.vertex_count=4;sample.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
 struct ssx3_vk_runtime_draw_request left=sample,right=sample;
 left.scissor_width=2;right.scissor_x=2;right.scissor_width=2;
 const struct ssx3_vk_runtime_draw_request *scene[]={query,&sample},*late[]={&right};
 struct ssx3_native_texture *inputs[2][3]={{NULL},{textures[0]}};
 struct ssx3_native_batch_visibility results[2]={0};
 for(unsigned run=0;run<3;run++){
  for(unsigned i=0;i<3;i++){
   assert(!ssx3_native_surface_retain(targets[i]));passes[i].surface=targets[i];
   passes[i].rgba[1]=(uint8_t)(77+run+i);
  }
  scene[1]=run?&left:&sample;
  uint64_t before=context->submitted;
  struct ssx3_native_image_call draw={.operation=SSX3_IMAGE_BATCH_DRAW,.color_surface=front,.depth_surface=zs,
   .batch_count=2,.batch_requests=scene,.batch_visibility=results,.batch_textures=inputs,
   .shadows=passes,.shadow_count=3,.shadow_draws=4,.shadow_requests=requests,.batch_overlap=1,.keep_shadow_targets=run==2};
  assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&draw));
  assert(draw.shadow_released==(run==2?0:3)&&draw.batch_pending&&draw.batch_active&&!results[0].available);
  assert(context->submitted==before+1&&context->completed==before);
  if(run==2){
   assert(ssx3_native_texture_references(textures[0])==5);
   for(unsigned i=0;i<3;i++){
    assert(passes[i].surface==targets[i]);
    assert(!ssx3_native_surface_release(&passes[i].surface));
   }
  }
  assert(!passes[0].surface&&ssx3_native_texture_references(textures[0])==4);
  struct ssx3_native_image_call previous={.operation=SSX3_IMAGE_BATCH_CLOSE,.batch_requests=scene,
   .batch_count=2,.batch_visibility=results};
  if(!run){
   assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&previous));
   assert(context->completed==before+1);
  }else{
   struct ssx3_native_image_call next={.operation=SSX3_IMAGE_BATCH_DRAW,.color_surface=front,.depth_surface=zs,
    .batch_count=1,.batch_requests=late,.draw_texture=textures[0],.previous=&previous};
   assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&next));
   assert(next.recorded_tail&&!next.batch_active&&!next.batch_pending&&context->completed==before+2);
  }
  assert(results[0].available&&results[0].samples==16&&!results[1].available);
  assert(!context->submission_in_use&&ssx3_native_texture_references(textures[0])==2);
  assert(ssx3_native_surface_image(targets[0])->layout==VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  struct ssx3_vk_transfer transfer={0};unsigned char pixels[64];
  assert(!ssx3_vk_images_readback(context,&transfer,ssx3_native_surface_image(front),NULL,pixels,64,NULL,0));
  assert(!ssx3_vk_transfer_close(context,&transfer));
  for(unsigned i=0;i<16;i++){
   unsigned char expected_pixel[4]={i%4<2?255:0,i%4<2?0:passes[0].rgba[1],0,255};
   assert(!memcmp(pixels+i*4,expected_pixel,4));
  }
 }
 assert(!ssx3_native_surface_release(&front)&&!ssx3_native_texture_release(&color));
 assert(!ssx3_native_surface_release(&zs)&&!ssx3_native_texture_release(&z));
 for(unsigned i=0;i<3;i++)assert(!ssx3_native_surface_release(&targets[i])&&!ssx3_native_texture_release(&textures[i]));
}
static void check_early_overlap(struct ssx3_vk_context *context,
 const struct ssx3_vk_runtime_draw_request *plain,const struct ssx3_vk_runtime_draw_request *query)
{
 ssx3_gpu_gl_surface *surface=NULL;
 struct ssx3_gpu_gl_options opts={.profile=SSX3_GPU_VULKAN_NATIVE_V1,.adapter=SSX3_GPU_GL_AMD,.width=4,.height=4,.maximum_readback_bytes=64};
 assert(!ssx3_gpu_gl_surface_create(&surface,context,&opts,NULL));
 check_geometry_pages();check_model_strip_range();check_packet_reuse();
 check_shadow_passes(context,surface,plain,query);
 struct ssx3_native_texture *color=NULL;struct ssx3_native_surface *front=NULL;
 assert(!ssx3_native_texture_create(context,&color,4,4,1,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,NULL));
 assert(!ssx3_native_texture_level_acquire(color,0,&front));
 assert(!ssx3_native_surface_batch_clear(front));
 ssx3_native_graphics_clear clear={.aspects=SSX3_CLEAR_COLOR};
 struct ssx3_native_image_clear work={0};
 struct ssx3_native_image_call start={.operation=SSX3_IMAGE_CLEAR_BEGIN,.color_surface=front,.clear_work=&work,
  .clear_overlap=1,.close_completed_clear=1,.clear={.aspects=clear.aspects}};
 assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&start));
 assert(start.clear_active&&work.submitted&&!work.complete&&context->submission_in_use);
 assert(!ssx3_native_surface_image(front)->layout_known);
 struct ssx3_native_image_call busy={.operation=SSX3_IMAGE_SURFACE_INFO,.surface_slot=&front};
 assert(ssx3_gpu_gl_surface_native_image(surface,NULL,&busy)==SSX3_VK_BUSY);
 start.operation=SSX3_IMAGE_CLEAR_FINISH;
 assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&start));
 assert(!start.clear_active&&!work.active&&!context->submission_in_use);
 assert(ssx3_native_surface_batch_clear(front));
 struct ssx3_native_target_change target={.texture=color};
 assert(!ssx3_native_targets_change(context,&target)&&target.batch_clear&&target.next_color==front);
 assert(!ssx3_native_surface_release(&target.next_color));
 const struct ssx3_vk_runtime_draw_request *requests[]={plain};
 struct ssx3_native_image_call draw={.operation=SSX3_IMAGE_BATCH_DRAW,.color_surface=front,.batch_requests=requests,.batch_count=1,.batch_overlap=1};
 for(unsigned i=0;i<2;i++){
  assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&draw));
  assert(draw.batch_pending&&draw.batch_active&&context->submission_in_use&&ssx3_native_texture_references(color)==3);
  struct ssx3_native_image_call probe={.operation=SSX3_IMAGE_SURFACE_INFO,.surface_slot=&front};
  assert(ssx3_gpu_gl_surface_native_image(surface,NULL,&probe)==SSX3_VK_BUSY);
  struct ssx3_native_image_call close={.operation=SSX3_IMAGE_BATCH_CLOSE};
  assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&close));
  assert(!close.batch_active&&!close.batch_pending&&!context->submission_in_use&&ssx3_native_texture_references(color)==2);
 }
 draw.batch_overlap=0;
 assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&draw)&&!draw.batch_active&&!draw.batch_pending);
 struct ssx3_native_batch_visibility result={0};
 requests[0]=query;draw.batch_visibility=&result;
 assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&draw)&&!draw.batch_active&&!draw.batch_pending);
 assert(result.available&&result.samples==16&&!context->submission_in_use);
 const struct ssx3_vk_runtime_draw_request *mixed[]={plain,query,plain,query};
 struct ssx3_native_batch_visibility results[4]={0};
 draw.batch_requests=mixed;draw.batch_count=4;draw.batch_overlap=1;draw.batch_visibility=results;
 assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&draw)&&draw.batch_active&&draw.batch_pending);
 assert(!results[1].available&&!results[3].available&&context->submission_in_use);
 struct ssx3_native_image_call close={.operation=SSX3_IMAGE_BATCH_CLOSE};
 assert(ssx3_gpu_gl_surface_native_image(surface,NULL,&close)==SSX3_VK_ARGUMENT&&close.batch_pending);
 close.batch_count=4;close.batch_requests=mixed;close.batch_visibility=results;
 assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&close)&&!close.batch_active&&!close.batch_pending);
 assert(!results[0].available&&!results[2].available&&results[1].available&&results[3].available);
 assert(results[1].samples==16&&results[3].samples==16&&!context->submission_in_use);
 struct ssx3_vk_runtime_draw_request partial=*plain;partial.scissor_width=2;
 requests[0]=&partial;
 draw.batch_requests=requests;draw.batch_count=1;draw.batch_visibility=NULL;
 draw.clear.aspects=SSX3_CLEAR_DEPTH;
 assert(ssx3_gpu_gl_surface_native_image(surface,NULL,&draw)==SSX3_VK_ARGUMENT&&!draw.batch_active);
 draw.clear.aspects=SSX3_CLEAR_COLOR;
 for(unsigned pass=0;pass<2;pass++){
  uint8_t background[4]={23,63,197,pass?255:0},red[4]={255,0,0,255},pixels[64];
  memcpy(draw.clear.rgba,background,4);draw.batch_overlap=pass;
  uint64_t before=context->submitted;
  assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&draw)&&context->submitted==before+1);
  assert(draw.batch_pending==pass&&draw.batch_active==pass);
  if(pass){
   struct ssx3_native_image_call finish={.operation=SSX3_IMAGE_BATCH_CLOSE};
   assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&finish)&&!finish.batch_active&&!finish.batch_pending);
  }
  assert(context->completed==before+1&&ssx3_native_texture_references(color)==2);
  struct ssx3_vk_transfer transfer={0};
  assert(!ssx3_vk_images_readback(context,&transfer,ssx3_native_surface_image(front),NULL,pixels,sizeof pixels,NULL,0));
  assert(!ssx3_vk_transfer_close(context,&transfer));
  for(unsigned i=0;i<16;i++)assert(!memcmp(pixels+i*4,i%4<2?red:background,4));
 }
 struct ssx3_vk_runtime_draw_request rejected=*plain;rejected.texture_quality_eligible=2;
 const struct ssx3_vk_runtime_draw_request *prefix[]={&partial,&rejected};
 for(unsigned count=0;count<=2;count++){
  uint8_t background[4]={33,157,42,(uint8_t)(count*64)},red[4]={255,0,0,255},pixels[64];
  uint64_t before=context->submitted;
  if(!count){
   struct ssx3_native_frame_packet_arena arena={0};
   struct ssx3_native_frame_packet *packet=NULL;
   struct ssx3_vk_runtime_draw_request invalid=*plain;invalid.vertices=NULL;
   assert(ssx3_native_frame_packet_create_arena(&arena,&packet,&invalid)==EINVAL&&!packet);
   ssx3_native_frame_packet_arena_close(&arena);
   struct ssx3_native_image_call single={.operation=SSX3_IMAGE_CLEAR_BEGIN,.color_surface=front,
    .clear_work=&work,.close_completed_clear=1,.clear.aspects=SSX3_CLEAR_COLOR};
   memcpy(single.clear.rgba,background,4);
   assert(!ssx3_gpu_gl_surface_native_image(surface,NULL,&single)&&!single.clear_active);
  }else{
   draw.batch_count=count;draw.batch_requests=prefix+2-count;draw.batch_overlap=1;
   memcpy(draw.clear.rgba,background,4);
   assert(ssx3_gpu_gl_surface_native_image(surface,NULL,&draw)==SSX3_VK_ARGUMENT);
   assert(draw.native_error.status==SSX3_VK_ARGUMENT&&!draw.batch_pending&&!draw.batch_active);
  }
  assert(context->submitted==before+1&&context->completed==before+1&&!context->submission_in_use);
  assert(ssx3_native_texture_references(color)==2);
  struct ssx3_vk_transfer transfer={0};
  assert(!ssx3_vk_images_readback(context,&transfer,ssx3_native_surface_image(front),NULL,pixels,sizeof pixels,NULL,0));
  assert(!ssx3_vk_transfer_close(context,&transfer));
  for(unsigned i=0;i<16;i++)assert(!memcmp(pixels+i*4,count==2&&i%4<2?red:background,4));
 }
 assert(!ssx3_native_surface_release(&front)&&!ssx3_native_texture_release(&color));
 assert(!ssx3_gpu_gl_surface_destroy(&surface));
}
static void check_render_redraw(struct ssx3_vk_context *context)
{
 check_target_changes(context);
 struct ssx3_vk_image color={0};
 const unsigned char red[4]={255,0,0,255},blue[4]={0,0,255,255};
 assert(ssx3_vk_image_open(context,&color,4,4,1,VK_FORMAT_R8G8B8A8_UNORM,
  VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,
  VK_IMAGE_ASPECT_COLOR_BIT,0)==SSX3_VK_OK);
 struct ssx3_native_render_frame_version *frame=NULL;
 assert(ssx3_native_render_frame_version_open(&frame,context)==SSX3_VK_OK);
 version_clear(context,frame,&color,blue);
 float vertices[3][16]={{-1,-1,0,1,1,0,0,1},{3,-1,0,1,1,0,0,1},{-1,3,0,1,1,0,0,1}};
 struct ssx3_vk_runtime_draw_request q={.vertices=vertices,.vertex_count=3,
  .width=4,.height=4,.scissor_width=4,.scissor_height=4,
  .viewport={0,0,4,4,0,1},.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
  .color_mask=15,.fragment_kind=SSX3_VK_FRAGMENT_COLOR_MATERIAL,
  .defer_submit=1,.measure_visibility=1};
 q.operands[SSX3_MAT_RGB_A]=(struct ssx3_material_operand){SSX3_MAT_PRIMARY,0,SSX3_MATERIAL_MAP_UNSIGNED};
 q.operands[SSX3_MAT_RGB_B]=(struct ssx3_material_operand){SSX3_MAT_ZERO,0,SSX3_MATERIAL_MAP_INVERT};
 q.operands[SSX3_MAT_ALPHA_A]=(struct ssx3_material_operand){SSX3_MAT_PRIMARY,1,SSX3_MATERIAL_MAP_UNSIGNED};
 q.operands[SSX3_MAT_ALPHA_B]=(struct ssx3_material_operand){SSX3_MAT_ZERO,1,SSX3_MATERIAL_MAP_INVERT};
 q.operands[SSX3_MAT_FINAL_C]=(struct ssx3_material_operand){SSX3_MAT_STAGE,0,SSX3_MATERIAL_MAP_UNSIGNED};
 q.operands[SSX3_MAT_FINAL_ALPHA]=(struct ssx3_material_operand){SSX3_MAT_STAGE,1,SSX3_MATERIAL_MAP_UNSIGNED};
 struct ssx3_vk_runtime_draw_target target={.color=&color};
 struct ssx3_vk_runtime_draw_request q2=q,plain=q;q2.scissor_width=2;plain.measure_visibility=0;
 check_early_overlap(context,&plain,&q);
 const struct ssx3_vk_runtime_draw_request *requests[3]={&q,&q2,&q};
 const struct ssx3_vk_runtime_draw_request *mixed[2]={&q,&plain};
 assert(ssx3_native_render_frame_capture_draw(frame,&target,mixed,2)==SSX3_VK_ARGUMENT);
 struct ssx3_vk_runtime_draw_batch *batch=NULL;struct ssx3_vk_runtime_pipeline_cache *cache=NULL;
 uint64_t baseline[2]={0};unsigned available=0;
 for(unsigned i=0;i<2;i++){
  assert(ssx3_vk_runtime_draw_batch_open(context,&cache,&batch,&target)==SSX3_VK_OK);
  assert(ssx3_vk_runtime_draw_batch_append(context,batch,requests[i])==SSX3_VK_OK);
  assert(ssx3_vk_runtime_draw_batch_submit(context,batch)==SSX3_VK_OK);
  assert(ssx3_vk_runtime_draw_batch_wait(context,batch)==SSX3_VK_OK);
  assert(ssx3_vk_runtime_draw_batch_visibility(context,batch,0,&baseline[i],&available)==SSX3_VK_OK&&available);
  assert(ssx3_vk_runtime_draw_batch_close(context,&batch)==SSX3_VK_OK);
 }
 assert(baseline[0]==16&&baseline[1]==8);
 struct ssx3_vk_runtime_draw_request narrow=q,rejected=q;
 rejected.alpha_test=1;rejected.alpha_compare=VK_COMPARE_OP_NEVER;
 narrow.viewport.width=2;narrow.blend_constant_rgba[0]=128;
 const struct ssx3_vk_runtime_draw_request *sequence[]={&plain,&q,&q,&narrow,&q2,&q2,&q,&rejected};
 struct ssx3_native_batch_visibility results[8]={0};
 struct ssx3_native_image_call call={.operation=SSX3_IMAGE_BATCH_DRAW,.batch_requests=sequence,.batch_count=8};
 unsigned queries=0;
 assert(!ssx3_native_image_batch_queries(&call,0,&queries));
 call.batch_visibility=results;
 assert(ssx3_native_image_batch_queries(&call,0,&queries)&&queries==7);
 call.batch_overlap=1;
 assert(ssx3_native_image_batch_can_overlap(&call,0,queries));
 assert(!ssx3_native_image_batch_can_overlap(&call,1,queries));
 assert(!ssx3_native_image_batch_can_overlap(&call,1,0));
 assert(ssx3_native_image_batch_can_overlap(&call,0,0));
 call.batch_overlap=0;
 assert(!ssx3_native_image_batch_can_overlap(&call,0,0));
 assert(!ssx3_native_image_batch_queries(&call,1,&queries));
 call.batch_requests=mixed;call.batch_count=2;
 assert(ssx3_native_image_batch_queries(&call,0,&queries)&&queries==1);
 assert(!ssx3_native_image_batch_queries(&call,1,&queries));
 call.batch_requests=requests;call.batch_count=3;
 assert(ssx3_native_image_batch_queries(&call,1,&queries)&&queries==3);
 call.batch_requests=sequence;call.batch_count=1;call.batch_visibility=NULL;
 assert(ssx3_native_image_batch_queries(&call,1,&queries)&&!queries);
 struct ssx3_vk_runtime_draw_batch *other=NULL;
 assert(ssx3_vk_runtime_draw_batch_open(context,&cache,&batch,&target)==SSX3_VK_OK);
 assert(ssx3_vk_runtime_draw_batch_open(context,&cache,&other,&target)==SSX3_VK_OK);
 assert(ssx3_vk_runtime_draw_batch_append(context,other,&q2)==SSX3_VK_OK);
 for(unsigned i=0;i<64;i++)assert(ssx3_vk_runtime_draw_batch_append(context,batch,sequence[i%8])==SSX3_VK_OK);
 unsigned count=0;size_t bytes=0;
 ssx3_vk_runtime_draw_batch_info(batch,NULL,NULL,&count,&bytes,NULL);
 assert(count==64&&bytes>=64*sizeof vertices);
 if(!context->geometry_arena_fallbacks&&!context->uniform_arena_fallbacks)
  assert(bytes==64*sizeof vertices+16*256u);
 for(unsigned pass=0;pass<2;pass++){
  uint64_t result=0;
  if(pass)assert(ssx3_vk_runtime_draw_batch_rearm(context,batch)==SSX3_VK_OK);
  assert(ssx3_vk_runtime_draw_batch_visibility(context,batch,1,&result,&available)==SSX3_VK_NOT_READY&&!available);
  assert(ssx3_vk_runtime_draw_batch_submit(context,batch)==SSX3_VK_OK);
  assert(ssx3_vk_runtime_draw_batch_wait(context,batch)==SSX3_VK_OK);
  for(unsigned j=0;j<64;j++){
   unsigned i=pass?j:63-j;
   const struct ssx3_vk_runtime_draw_request *request=sequence[i%8];
   assert(ssx3_vk_runtime_draw_batch_visibility(context,batch,i,&result,&available)==SSX3_VK_OK);
   assert(available==request->measure_visibility);
   if(available)assert(result==(request==&rejected?0:baseline[request!=&q]));
  }
  if(!pass){
   assert(ssx3_vk_runtime_draw_batch_submit(context,other)==SSX3_VK_OK);
   assert(ssx3_vk_runtime_draw_batch_wait(context,other)==SSX3_VK_OK);
   assert(ssx3_vk_runtime_draw_batch_visibility(context,other,0,&result,&available)==SSX3_VK_OK&&available&&result==8);
   assert(ssx3_vk_runtime_draw_batch_close(context,&other)==SSX3_VK_OK);
  }
 }
 assert(ssx3_vk_runtime_draw_batch_close(context,&batch)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_capture_draw(frame,&target,requests,3)==SSX3_VK_OK);
 assert(ssx3_vk_runtime_draw_batch_open(context,&cache,&batch,&target)==SSX3_VK_OK);
 for(unsigned i=0;i<2;i++)assert(ssx3_vk_runtime_draw_batch_append(context,batch,requests[i])==SSX3_VK_OK);
 assert(ssx3_vk_runtime_draw_batch_submit(context,batch)==SSX3_VK_OK);
 assert(ssx3_vk_runtime_draw_batch_wait(context,batch)==SSX3_VK_OK);
 for(unsigned i=0;i<2;i++){uint64_t samples=0;available=0;
  assert(ssx3_vk_runtime_draw_batch_visibility(context,batch,i,&samples,&available)==SSX3_VK_OK&&available&&samples==baseline[i]);}
 assert(ssx3_native_render_frame_capture_commit(frame,2)==SSX3_VK_OK);
 assert(ssx3_vk_runtime_draw_batch_close(context,&batch)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_prepare_output(frame,&color)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_version_seal(frame));
 memset(vertices,0,sizeof vertices);memset(&q,0,sizeof q);
 assert(ssx3_vk_image_close(context,&color)==SSX3_VK_OK);
 struct ssx3_native_render_frame_replay *replay=NULL;
 assert(ssx3_native_render_frame_replay_create(&replay,context,frame,&cache)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_replay_has_draw(replay));
 assert(ssx3_native_render_frame_version_close(&frame)==SSX3_VK_BUSY);
 /* Both passes issue genuine clears/draws and a fresh samples-passed query.
  * The second uses the completed GPU batch after actual output retirement. */
 for(unsigned pass=0;pass<2;pass++){
  assert(ssx3_native_render_frame_replay_execute(replay)==SSX3_VK_OK);
  uint64_t samples=0;unsigned available=0;
  assert(ssx3_native_render_frame_replay_visibility(replay,1,&samples,&available)==SSX3_VK_OK);
  assert(available&&samples==baseline[0]);
  samples=0;available=0;
  assert(ssx3_native_render_frame_replay_visibility_at(replay,1,1,&samples,&available)==SSX3_VK_OK);
  assert(available&&samples==baseline[1]);
  assert(ssx3_native_render_frame_replay_visibility_at(replay,1,2,&samples,&available)==SSX3_VK_ARGUMENT);
  assert(ssx3_native_render_frame_replay_visibility_at(replay,0,0,&samples,&available)==SSX3_VK_ARGUMENT);
  struct ssx3_vk_image *output=NULL;
  assert(ssx3_native_render_frame_replay_output_borrow(replay,&output)==SSX3_VK_OK);
  version_pixels(context,output,red);
  assert(ssx3_native_render_frame_replay_execute(replay)==SSX3_VK_BUSY);
  assert(ssx3_native_render_frame_replay_close(&replay)==SSX3_VK_BUSY);
  ssx3_native_render_frame_replay_output_release(replay,output);
 }
 assert(ssx3_native_render_frame_replay_close(&replay)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_version_close(&frame)==SSX3_VK_OK);
 assert(ssx3_vk_runtime_pipeline_cache_close(context,&cache)==SSX3_VK_OK);
}
static uint64_t effect_samples(struct ssx3_vk_context *context,struct ssx3_vk_runtime_pipeline_cache **cache,
 const struct ssx3_vk_runtime_draw_target *target,const struct ssx3_vk_runtime_draw_request *q)
{
 struct ssx3_vk_runtime_draw_batch *batch=NULL;
 uint64_t samples=0;unsigned available=0;
 assert(!ssx3_vk_runtime_draw_batch_open(context,cache,&batch,target));
 assert(!ssx3_vk_runtime_draw_batch_append(context,batch,q));
 assert(!ssx3_vk_runtime_draw_batch_submit(context,batch));
 assert(!ssx3_vk_runtime_draw_batch_wait(context,batch));
 assert(!ssx3_vk_runtime_draw_batch_visibility(context,batch,0,&samples,&available)&&available);
 assert(!ssx3_vk_runtime_draw_batch_close(context,&batch));
 return samples;
}
static void check_point_batch(struct ssx3_vk_context *context,struct ssx3_vk_runtime_pipeline_cache **cache,
 const struct ssx3_vk_runtime_draw_target *target,struct ssx3_vk_runtime_draw_request q)
{
 struct ssx3_vk_wrapped_vertex vertex={{0.5f,0.5f,0.25f}};
 struct ssx3_vk_wrapped_uniforms effect={.lower_bound_size={0,0,0,1},.upper_bound={1,1,1},
  .color={1,1,1,1},.point_size_denominator={0,0,0,1},.viewport_scale={1,1,16777215}};
 for(unsigned i=0;i<4;i++)effect.local_transform[i][i]=effect.final_transform[i][i]=1.0f;
 q.vertices=&vertex;q.vertex_layout=SSX3_VK_VERTEX_WRAPPED_POINTS;q.wrapped_point_uniforms=&effect;
 q.animated_point_uniforms=NULL;
 struct ssx3_vk_runtime_draw_batch *batch=NULL;
 assert(!ssx3_vk_runtime_draw_batch_open(context,cache,&batch,target));
 size_t bytes[7]={0};
 for(unsigned i=0;i<6;i++){
  effect.point_size_denominator[3]=i==1?0:1;
  q.depth_func=i==2?VK_COMPARE_OP_NEVER:VK_COMPARE_OP_LESS_OR_EQUAL;
  q.alpha_test=i==3;q.alpha_compare=VK_COMPARE_OP_NEVER;
  q.blend_enable=i==4;q.blend_src=VK_BLEND_FACTOR_ZERO;q.blend_dst=VK_BLEND_FACTOR_ONE;
  q.color_mask=i==5?0:15;
  assert(!ssx3_vk_runtime_draw_batch_append(context,batch,&q));
  ssx3_vk_runtime_draw_batch_info(batch,NULL,NULL,NULL,&bytes[i+1],NULL);
 }
 if(!context->geometry_arena_fallbacks&&!context->uniform_arena_fallbacks)
  assert(bytes[3]-bytes[2]==bytes[6]-bytes[5]+sizeof effect);
 assert(!ssx3_vk_runtime_draw_batch_submit(context,batch));
 assert(!ssx3_vk_runtime_draw_batch_wait(context,batch));
 for(unsigned i=0;i<6;i++){
  uint64_t samples;unsigned available;
  assert(!ssx3_vk_runtime_draw_batch_visibility(context,batch,i,&samples,&available)&&available);
  assert(samples==(i==0||i>=4));
 }
 assert(!ssx3_vk_runtime_draw_batch_close(context,&batch));
 struct ssx3_vk_weather_point_vertex weather={{1,1,1,1},{1,1,1,1}};
 struct ssx3_vk_weather_point_uniforms u={.patch_positions={{0.5f,0.5f,0.25f,1}},
  .patch_sampling={1.5f,6.9f,8,9},.point_size_limits={1,1,1},.opacity_direction={-2,0,0},
  .point_size_denominator={0,0,0,1},.viewport_scale={1,1,16777215}};
 for(unsigned i=0;i<4;i++)u.final_transform[i][i]=1;
 q.color_mask=15;q.vertices=&weather;q.vertex_layout=SSX3_VK_VERTEX_WEATHER;
 q.fragment_kind=SSX3_VK_FRAGMENT_WEATHER;q.weather_uniforms=&u;q.wrapped_point_uniforms=NULL;
 assert(effect_samples(context,cache,target,&q)==1);
 u.point_size_denominator[3]=0;assert(!effect_samples(context,cache,target,&q));
 u.point_size_denominator[3]=-1;assert(!effect_samples(context,cache,target,&q));
 u.point_size_denominator[3]=1;u.final_transform[3][3]=0;assert(!effect_samples(context,cache,target,&q));
}
static void check_text_buffers(void)
{
 struct ssx3_ui_text text={0};int e=0;
 const uint16_t first[]={'A','|','|','B',13,'C',0},second[]={'D',13,'E',0},single[]={'F',0},separator='|';
 assert(ssx3_ui_text_set_wide(&text,first,6,&separator,&e)&&text.line_count==3);
 uint16_t *buffer=text.text_buffer,**lines=text.line_starts;
 assert(lines[0]==buffer&&lines[1]==buffer+3&&lines[2]==buffer+5&&!buffer[1]);
 assert(ssx3_ui_text_set_wide(&text,single,1,&separator,&e)&&text.line_count==1&&text.text_buffer==buffer);
 assert(ssx3_ui_text_set_wide(&text,second,3,&separator,&e)&&text.line_count==2);
 assert(text.text_buffer==buffer&&text.line_starts==lines&&lines[1]==buffer+2&&lines[1][0]=='E');
 assert(ssx3_ui_text_set_wide(&text,lines[1],1,&separator,&e)&&text.line_count==1&&buffer[0]=='E');
 uint16_t large[801]={0};
 assert(ssx3_ui_text_set_wide(&text,large,800,&separator,&e)&&text.text_capacity==801);
 ssx3_ui_text_clear(&text);
 assert(!text.text_buffer&&!text.line_starts&&!text.line_count&&!text.text_capacity&&!text.line_capacity);
}
static void check_block_sampling(struct ssx3_vk_context *c,struct ssx3_vk_runtime_pipeline_cache **cache,
 struct ssx3_vk_runtime_draw_target target,struct ssx3_vk_runtime_draw_request q)
{
 struct ssx3_vk_glyph_uniforms transform={.viewport_scale={1,1,16777215}};
 struct ssx3_vk_glyph_vertex vertices[4]={0};
 for(unsigned i=0;i<4;i++){
  transform.final_transform[i][i]=1;
  vertices[i].position[0]=i&1?4:0;vertices[i].position[1]=i&2?4:0;
  vertices[i].position[2]=0.25f;vertices[i].color_argb=0xffffffffu;
  vertices[i].uv[0]=i&1?1:0;vertices[i].uv[1]=i&2?1:0;
 }
 q.vertex_layout=SSX3_VK_VERTEX_GLYPH;q.fragment_kind=SSX3_VK_FRAGMENT_TEXTURE_MODULATE;
 q.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;q.measure_visibility=0;
 q.glyph_uniforms=&transform;q.vertex_count=4;q.vertices=vertices;
 struct ssx3_vk_transfer transfer={0};
 for(unsigned kind=0;kind<3;kind++){
  unsigned size=kind?16:8;
  unsigned char src[64]={0};
  src[0]=0x60+kind;src[4]=src[6]=4;src[15]=0x20;
  for(unsigned j=0;j<3;j++){
   unsigned char *block=src+16+j*size;
   if(kind)memcpy(block,(unsigned char[]){246,17,136,198,250,136,198,250},8);
   if(kind==2&&j==1){block[0]=17;block[1]=246;}
   unsigned char *color=block+size-8;
   memcpy(color,(unsigned char[]){0x85,0x11,0x67,0xe4,0xe4,0xe4,0xe4,0xe4},8);
   if(j){color[0]=j==1?0xe0:0x1f;color[1]=j==1?7:0;}
  }
  struct ssx3_decoded_image decoded={0};
  assert(ssx3_native_texture_decode(&decoded,src,15+3*size)==SSX3_IMAGE_DECODE_BOUNDS);
  assert(ssx3_native_texture_decode(&decoded,src,16+3*size)==SSX3_IMAGE_DECODED);
  assert(decoded.sample_bytes==3*size&&!memcmp(decoded.sample_pixels,src+16,3*size));
  struct ssx3_native_texture *textures[2]={0};
  for(unsigned k=0;k<2;k++)
   assert(!ssx3_native_texture_create(c,&textures[k],4,4,3,k?VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT:VK_IMAGE_USAGE_SAMPLED_BIT,decoded.levels));
  VkFormat actual=ssx3_native_texture_image(textures[0])->format;
  assert(actual==decoded.levels[0].block_format||actual==VK_FORMAT_R8G8B8A8_UNORM);
  assert(ssx3_native_texture_image(textures[1])->format==VK_FORMAT_R8G8B8A8_UNORM);
  unsigned max_rgb=0,max_alpha=0;
  for(unsigned j=0;j<4;j++){
   unsigned char pixels[2][64];
   q.min_lod=q.max_lod=j==3?0:(float)j;
   for(unsigned k=0;k<2;k++){
    if(j==3)assert(!ssx3_native_texture_update_level(textures[k],0,
     &(struct ssx3_vk_image_level){.blocks=decoded.levels[1].blocks,.block_format=decoded.levels[1].block_format,
       .width=4,.height=4,.bytes=size,.row_stride=size}));
    target.texture=ssx3_native_texture_image(textures[k]);
    struct ssx3_vk_runtime_draw_batch *batch=NULL;
    assert(!ssx3_vk_runtime_draw_batch_open(c,cache,&batch,&target));
    for(unsigned n=0;n<2;n++)assert(!ssx3_vk_runtime_draw_batch_append(c,batch,&q));
    assert(!ssx3_vk_runtime_draw_batch_submit(c,batch));
    assert(!ssx3_vk_runtime_draw_batch_wait(c,batch));
    assert(!ssx3_vk_runtime_draw_batch_close(c,&batch));
    assert(!ssx3_vk_images_readback(c,&transfer,target.color,NULL,pixels[k],64,NULL,0));
    assert(!ssx3_vk_transfer_close(c,&transfer));
   }
   if(j==0)assert(memcmp(pixels[1],pixels[1]+4,4));
   if(j==2)assert(pixels[1][2]==255&&pixels[1][1]==0);
   if(j==3)assert(pixels[1][1]==255&&pixels[1][2]==0);
   if(kind==2&&(j==0||j==3)){
    const unsigned char reference[2][8]={{246,17,213,180,147,115,82,49},{17,246,62,108,154,200,0,255}};
    for(unsigned p=0;p<16;p++){
     unsigned index=p%8;
     assert(pixels[1][4*p+3]==reference[j==3][index]);
     if(index<2||(j==3&&index>=6))assert(pixels[0][4*p+3]==pixels[1][4*p+3]);
    }
   }
   for(unsigned i=0;i<64;i++){
    unsigned delta=(unsigned)abs((int)pixels[0][i]-(int)pixels[1][i]);
    unsigned *peak=i%4==3?&max_alpha:&max_rgb;
    if(delta>*peak)*peak=delta;
    if(i%4==3&&(kind!=2||!pixels[1][i]||pixels[1][i]==255))assert(!delta);
   }
  }
  fprintf(stderr,"NATIVE_BC_COMPARE bc=%u native=%u rgb_max=%u alpha_max=%u\n",kind+1,actual!=VK_FORMAT_R8G8B8A8_UNORM,max_rgb,max_alpha);
  assert(max_rgb<=2&&max_alpha<=2);
  for(unsigned k=0;k<2;k++)assert(!ssx3_native_texture_release(&textures[k]));
  ssx3_native_decoded_image_close(&decoded);
 }
 const unsigned char blue[]={0,0,255,255};
 assert(!ssx3_vk_images_clear(c,&transfer,target.color,NULL,blue,0,0));
 assert(!ssx3_vk_transfer_close(c,&transfer));
}
static void check_text_run(struct ssx3_vk_context *context,struct ssx3_vk_runtime_pipeline_cache **cache,
 const struct ssx3_vk_runtime_draw_target *target,struct ssx3_vk_runtime_draw_request q)
{
 struct ssx3_vk_glyph_uniforms transform={.viewport_scale={1,1,16777215}};
 struct ssx3_vk_glyph_vertex vertices[8]={0};
 struct ssx3_native_frame_packet_arena arena={0};
 struct ssx3_native_frame_packet *packet=NULL;
 for(unsigned i=0;i<4;i++){
  transform.final_transform[i][i]=1;
  for(unsigned k=0;k<2;k++){
   struct ssx3_vk_glyph_vertex *v=&vertices[4*k+i];
   v->position[0]=(i&1?3:0)+k;v->position[1]=i&2?4:0;v->position[2]=0.25f;
   v->color_argb=k?0x8000ff00u:0x80ff0000u;
  }
 }
 q.vertex_layout=SSX3_VK_VERTEX_GLYPH;q.fragment_kind=SSX3_VK_FRAGMENT_TEXTURE_MODULATE;
 q.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;q.measure_visibility=0;
 q.blend_enable=1;q.blend_src=VK_BLEND_FACTOR_SRC_ALPHA;q.blend_dst=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
 q.glyph_uniforms=&transform;q.vertex_count=4;q.vertices=vertices;
 assert(!ssx3_native_frame_packet_create_arena(&arena,&packet,&q));
 q.vertices=vertices+4;q.scissor_width=2;
 assert(!ssx3_native_frame_packet_append_glyph(&arena,packet,&q));
 q.scissor_width=4;transform.viewport_bias[1]=1;
 assert(!ssx3_native_frame_packet_append_glyph(&arena,packet,&q));
 transform.viewport_bias[1]=0;q.measure_visibility=1;
 assert(!ssx3_native_frame_packet_append_glyph(&arena,packet,&q));
 q.measure_visibility=0;
 assert(ssx3_native_frame_packet_append_glyph(&arena,packet,&q));
 const struct ssx3_vk_runtime_draw_request *group=ssx3_native_frame_packet_request(packet);
 assert(group->vertex_count==8&&group->index_count==12);
 struct ssx3_vk_transfer transfer={0};
 const unsigned char blue[]={0,0,255,255};
 unsigned char pixels[2][64];
 for(unsigned i=0;i<2;i++){
  struct ssx3_vk_runtime_draw_batch *batch=NULL;
  assert(!ssx3_vk_runtime_draw_batch_open(context,cache,&batch,target));
  if(i)assert(!ssx3_vk_runtime_draw_batch_append(context,batch,group));
  else for(unsigned k=0;k<2;k++){
   q.vertices=vertices+4*k;
   assert(!ssx3_vk_runtime_draw_batch_append(context,batch,&q));
  }
  assert(!ssx3_vk_runtime_draw_batch_submit(context,batch));
  assert(!ssx3_vk_runtime_draw_batch_wait(context,batch));
  assert(!ssx3_vk_runtime_draw_batch_close(context,&batch));
  assert(!ssx3_vk_images_readback(context,&transfer,target->color,NULL,pixels[i],64,NULL,0));
  assert(!ssx3_vk_transfer_close(context,&transfer));
  assert(!ssx3_vk_images_clear(context,&transfer,target->color,NULL,blue,0,0));
  assert(!ssx3_vk_transfer_close(context,&transfer));
 }
 assert(memcmp(pixels[0],pixels[0]+4,4)&&memcmp(pixels[0]+4,pixels[0]+12,4));
 assert(!memcmp(pixels[0],pixels[1],64));
 ssx3_native_frame_packet_destroy(&packet);
 ssx3_native_frame_packet_arena_close(&arena);
}
static void check_world_effects(struct ssx3_vk_context *context)
{
 struct ssx3_vk_image color={0},texture={0},depth={0};
 struct ssx3_vk_transfer transfer={0};
 struct ssx3_vk_runtime_pipeline_cache *cache=NULL;
 VkImageUsageFlags usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 assert(!ssx3_vk_image_open(context,&color,4,4,1,VK_FORMAT_R8G8B8A8_UNORM,
  usage|VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,VK_IMAGE_ASPECT_COLOR_BIT,0));
 assert(!ssx3_vk_image_open(context,&texture,4,4,1,VK_FORMAT_R8G8B8A8_UNORM,
  usage|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT,0));
 assert(!ssx3_vk_image_open(context,&depth,4,4,1,VK_FORMAT_D32_SFLOAT_S8_UINT,
  usage|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT,
  SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32));
 const unsigned char white[4]={255,255,255,255},blue[4]={0,0,255,255};
 assert(!ssx3_vk_images_clear(context,&transfer,&texture,NULL,white,0,0));
 assert(!ssx3_vk_transfer_close(context,&transfer));
 assert(!ssx3_vk_images_clear(context,&transfer,&color,&depth,blue,0.5,0));
 assert(!ssx3_vk_transfer_close(context,&transfer));
 struct ssx3_vk_runtime_draw_target target={.color=&color,.depth=&depth,.texture=&texture};
 struct ssx3_vk_runtime_draw_request q={.width=4,.height=4,.scissor_width=4,.scissor_height=4,
  .viewport={0,0,4,4,0,1},.color_mask=15,.depth_enable=1,.depth_func=VK_COMPARE_OP_LESS_OR_EQUAL,
  .defer_submit=1,.measure_visibility=1};
 assert(!ssx3_vk_runtime_programs_prepare(context,&cache));
 assert(!ssx3_vk_runtime_programs_prepare(context,&cache));
 check_text_buffers();
 check_block_sampling(context,&cache,target,q);
 check_text_run(context,&cache,&target,q);
 struct ssx3_vk_animated_point_vertex seed={.color_seed={1,1,1,1},.velocity_seed={1.5f,2,1},
  .position_seed={1,2},.sequence=1};
 struct ssx3_vk_animated_point_uniforms point={
  .effect={.time_control={1.25f,0.25f,2.7f},.motion_curve={-0.5f},
   .motion_basis={{1},{0,1},{0,0,1}},.target_basis={{1},{0,1},{0,0.5f}},.lifetime_gate={2.25f}},
  .motion_origin={-0.5f,-2,-1},.target_origin={100,-200,0.25f,1},.color_origin={1,0,0,1},
  .point_draw={0,0,0,1},.point_size_denominator={0,0,0,1},
  .final_transform={{1,0,0,-100},{0,1,0,200},{0,0,1},{0,0,0,1}},.viewport_scale={1,1,16777215}};
 q.vertices=&seed;q.vertex_count=1;q.vertex_layout=SSX3_VK_VERTEX_ANIMATED_POINTS;
 q.fragment_kind=SSX3_VK_FRAGMENT_PARTICLE_COLORS;q.animated_point_uniforms=&point;
 q.topology=VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
 assert(effect_samples(context,&cache,&target,&q)==1);
 unsigned char pixels[64];
 assert(!ssx3_vk_images_readback(context,&transfer,&color,NULL,pixels,sizeof pixels,NULL,0));
 assert(!ssx3_vk_transfer_close(context,&transfer));
 const unsigned char red[4]={255,0,0,255};
 for(unsigned i=0;i<16;i++)assert(!memcmp(pixels+i*4,i==9?red:blue,4));
 check_point_batch(context,&cache,&target,q);
 point.point_size_denominator[3]=0;
 assert(!effect_samples(context,&cache,&target,&q));
 point.point_size_denominator[3]=1;
 point.final_transform[3][3]=0;
 assert(!effect_samples(context,&cache,&target,&q));
 point.final_transform[3][3]=1;
 struct ssx3_vk_particle_track_uniforms tracks={.effect=point};
 struct ssx3_vk_particle_color_uniforms colors={.effect=point};
 tracks.effect.effect.size_envelope[0]=colors.effect.effect.size_envelope[0]=1;
 tracks.destination_track[0][3]=colors.destination_track[0][3]=1;
 for(unsigned colored=0;colored<2;colored++){
  q.vertex_layout=colored?SSX3_VK_VERTEX_PARTICLE_COLORS:SSX3_VK_VERTEX_PARTICLE_TRACKS;
  q.fragment_kind=colored?SSX3_VK_FRAGMENT_PARTICLE_COLORS:SSX3_VK_FRAGMENT_PARTICLE_TRACKS;
  q.particle_track_uniforms=colored?NULL:&tracks;
  q.particle_color_uniforms=colored?&colors:NULL;
  struct ssx3_vk_animated_point_uniforms *effect=colored?&colors.effect:&tracks.effect;
  assert(effect_samples(context,&cache,&target,&q)==1);
  effect->point_size_denominator[3]=0;
  assert(!effect_samples(context,&cache,&target,&q));
  effect->point_size_denominator[3]=-1;
  assert(!effect_samples(context,&cache,&target,&q));
  effect->point_size_denominator[3]=1;
  effect->final_transform[3][3]=0;
  assert(!effect_samples(context,&cache,&target,&q));
  effect->final_transform[3][3]=1;
  effect->effect.lifetime_gate[0]=0;
  assert(!effect_samples(context,&cache,&target,&q));
  effect->effect.lifetime_gate[0]=2.25f;
  effect->effect.time_control[0]=2.5f;
  assert(!effect_samples(context,&cache,&target,&q));
 }
 q.particle_track_uniforms=NULL;q.particle_color_uniforms=NULL;
 q.vertex_layout=SSX3_VK_VERTEX_ANIMATED_POINTS;q.fragment_kind=SSX3_VK_FRAGMENT_PARTICLE_COLORS;
 point.effect.time_control[0]=2.5f;
 assert(!effect_samples(context,&cache,&target,&q));
 struct ssx3_native_raster raster={.depth_write=1,.depth_compare=VK_COMPARE_OP_ALWAYS};
 ssx3_native_raster_word(&raster,0x100000u,ssx3_lens_marker_raster(0x100000u));
 assert(!raster.depth_write&&raster.depth_compare==VK_COMPARE_OP_LESS_OR_EQUAL);
 struct ssx3_vk_billboard_vertex marker[4]={0};
 struct ssx3_vk_glyph_uniforms glyph={.viewport_scale={1,1,16777215}};
 for(unsigned i=0;i<4;i++){
  glyph.first_transform[i][i]=glyph.final_transform[i][i]=1.0f;
  marker[i].color_argb=UINT32_MAX;
  marker[i].offset[0]=(i&1)?4:0;marker[i].offset[1]=(i&2)?4:0;
  marker[i].position[2]=0.75f;
 }
 q.vertices=marker;q.vertex_count=4;q.vertex_layout=SSX3_VK_VERTEX_BILLBOARD;
 q.fragment_kind=SSX3_VK_FRAGMENT_TEXTURE_MODULATE;q.glyph_uniforms=&glyph;q.animated_point_uniforms=NULL;
 q.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;q.depth_func=raster.depth_compare;q.depth_write=raster.depth_write;
 assert(!effect_samples(context,&cache,&target,&q));
 for(unsigned i=0;i<4;i++)marker[i].position[2]=0.25f;
 assert(effect_samples(context,&cache,&target,&q)==16);
 struct ssx3_vk_runtime_draw_batch *full=NULL;
 struct ssx3_vk_image second={0};
 struct ssx3_vk_runtime_draw_target other=target;other.texture=&second;
 for(unsigned i=0;i<2;i++){
  assert(!ssx3_vk_image_open(context,&second,4,4,1,VK_FORMAT_R8G8B8A8_UNORM,
   usage|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT,0));
  assert(!ssx3_vk_images_clear(context,&transfer,&second,NULL,blue,0,0));
  assert(!ssx3_vk_transfer_close(context,&transfer));
  if(!i){
   assert(!ssx3_vk_runtime_draw_batch_open(context,&cache,&full,&target));
   assert(!ssx3_vk_runtime_draw_batch_append_target(context,full,&other,&q));
   assert(!ssx3_vk_image_close(context,&second));
  }
 }
 uint64_t attempts=context->attempted;
 assert(ssx3_vk_runtime_draw_batch_submit(context,full)==SSX3_VK_PROFILE&&context->attempted==attempts);
 assert(!ssx3_vk_runtime_draw_batch_close(context,&full));
 assert(!ssx3_vk_runtime_draw_batch_open(context,&cache,&full,&target));
 assert(ssx3_vk_runtime_draw_batch_clear_color(context,full,white)==SSX3_VK_ARGUMENT);
 struct ssx3_vk_runtime_draw_request alternate=q;alternate.measure_visibility=0;
 for(unsigned i=0;i<SSX3_VK_RUNTIME_DRAW_BATCH_LIMIT;i++){
  alternate.alpha_reference=i&1u;
  assert(!ssx3_vk_runtime_draw_batch_append_target(context,full,(i&1u)?&other:&target,&alternate));
 }
 assert(ssx3_vk_runtime_draw_batch_append(context,full,&alternate)==SSX3_VK_LIMIT);
 struct ssx3_vk_runtime_draw_batch *private_batch=NULL;
 assert(!ssx3_vk_runtime_draw_batch_open(context,&cache,&private_batch,&other));
 assert(!ssx3_vk_runtime_draw_batch_append(context,private_batch,&alternate));
 assert(!ssx3_vk_runtime_draw_batch_submit(context,full));
 assert(!texture.layout_known&&!second.layout_known);
 assert(!ssx3_vk_runtime_draw_batch_wait(context,full));
 assert(texture.layout_known&&texture.layout==VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
 assert(second.layout_known&&second.layout==VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
 assert(!ssx3_vk_runtime_draw_batch_submit(context,private_batch));
 assert(texture.layout_known&&!second.layout_known);
 assert(!ssx3_vk_runtime_draw_batch_wait(context,private_batch));
 assert(!ssx3_vk_runtime_draw_batch_close(context,&private_batch));
 assert(!ssx3_vk_runtime_draw_batch_rearm(context,full));
 assert(!ssx3_vk_runtime_draw_batch_submit(context,full));
 assert(!texture.layout_known&&!second.layout_known);
 assert(!ssx3_vk_runtime_draw_batch_wait(context,full));
 assert(texture.layout_known&&second.layout_known);
 assert(!ssx3_vk_runtime_draw_batch_close(context,&full));
 version_pixels(context,&color,blue);
 assert(!ssx3_vk_image_close(context,&second));
 assert(effect_samples(context,&cache,&target,&q)==16);
 version_pixels(context,&color,white);
 marker[1].offset[0]=marker[3].offset[0]=0;
 assert(!effect_samples(context,&cache,&target,&q));
 marker[1].offset[0]=marker[3].offset[0]=4;
 assert(effect_samples(context,&cache,&target,&q)==16);
 uint16_t strip[32]={0};
 strip[9]=1;strip[10]=2;
 for(unsigned i=11;i<32;i++)strip[i]=3;
 struct ssx3_vk_runtime_draw_request indexed=q;
 indexed.indices=strip;indexed.index_count=32;
 {
  uint16_t rows[34]={0};
  struct ssx3_vk_runtime_draw_request bounds=indexed;
  bounds.indices=rows+1;
  for(unsigned n=1;n<=33;n++){
   bounds.index_count=n;
   assert(ssx3_vk_runtime_draw_request_supported(&bounds));
   for(unsigned i=1;i<=n;i++){
    rows[i]=(uint16_t)bounds.vertex_count;
    assert(!ssx3_vk_runtime_draw_request_supported(&bounds));
    rows[i]=UINT16_MAX;
    assert(!ssx3_vk_runtime_draw_request_supported(&bounds));
    rows[i]=0;
   }
  }
 }
 for(unsigned i=0;i<3;i++)assert(effect_samples(context,&cache,&target,&indexed)==16);
 strip[9]=strip[10]=0;
 assert(!effect_samples(context,&cache,&target,&indexed));
 strip[9]=1;strip[10]=2;
 assert(effect_samples(context,&cache,&target,&indexed)==16);
 struct ssx3_vk_glyph_uniforms eye=glyph;
 eye.final_transform[2][2]=0.25f;eye.final_transform[3][2]=1;eye.final_transform[3][3]=0;
 struct ssx3_vk_billboard_vertex crossing[3]={0};
 for(unsigned i=0;i<3;i++)crossing[i].color_argb=UINT32_MAX;
 crossing[0].position[2]=crossing[1].position[2]=1;
 crossing[1].offset[1]=4;crossing[2].offset[0]=1;
 q.vertices=crossing;q.vertex_count=3;q.glyph_uniforms=&eye;
 assert(effect_samples(context,&cache,&target,&q)==16);
 crossing[2].offset[0]=-1;
 assert(!effect_samples(context,&cache,&target,&q));
 q.vertex_count=4;
 struct ssx3_vk_grid_vertex grid[4]={0};
 struct ssx3_vk_grid_uniforms projection={.viewport_scale={1,1,16777215}};
 for(unsigned i=0;i<4;i++){
  projection.final_transform[i][i]=1.0f;
  grid[i].position[0]=marker[i].offset[0];grid[i].position[1]=marker[i].offset[1];grid[i].position[2]=0.375f;
 }
 q.vertices=grid;q.vertex_layout=SSX3_VK_VERTEX_GRID_PROJECTED;q.fragment_kind=SSX3_VK_FRAGMENT_GRID_PROJECTED;
 q.grid_uniforms=&projection;q.glyph_uniforms=NULL;q.fog_enabled=1;q.fog_bias=2.0f;q.fog_slope=-1.5f;
 assert(effect_samples(context,&cache,&target,&q)==16);
 const unsigned char faded[4]={64,64,64,255};
 version_pixels(context,&color,faded);
 const uint16_t quad[4]={0,1,2,3},collapsed[4]={0};
 const unsigned expected[]={16,0,0,16,16,0,16};
 assert(!ssx3_vk_runtime_draw_batch_open(context,&cache,&full,&target));
 alternate.measure_visibility=1;alternate.alpha_reference=0;
 for(unsigned i=0;i<sizeof expected/sizeof *expected;i++){
  struct ssx3_vk_runtime_draw_request draw=i==3?q:alternate;
  if(i!=3&&i!=5){draw.indices=i==1?collapsed:quad;draw.index_count=4;}
  for(unsigned j=0;j<4;j++)marker[j].position[2]=(i==2||i==5)?0.75f:0.25f;
  assert(!ssx3_vk_runtime_draw_batch_append(context,full,&draw));
 }
 assert(!ssx3_vk_runtime_draw_batch_submit(context,full));
 assert(!ssx3_vk_runtime_draw_batch_wait(context,full));
 for(unsigned i=0;i<sizeof expected/sizeof *expected;i++){
  uint64_t samples=0;unsigned available=0;
  assert(!ssx3_vk_runtime_draw_batch_visibility(context,full,i,&samples,&available)&&available&&samples==expected[i]);
 }
 assert(!ssx3_vk_runtime_draw_batch_close(context,&full));
 version_pixels(context,&color,white);
 struct ssx3_vk_sphere_vertex sphere[4]={0};
 struct ssx3_vk_sphere_uniforms fog={.center_radius={0,0,0.25f,1},.color_rgba={1,0,0,1},
  .facing_parameters={0,1},.viewport_scale={1,1,16777215}};
 for(unsigned i=0;i<4;i++){
  fog.final_transform[i][i]=1;
  sphere[i].position[0]=marker[i].offset[0];sphere[i].position[1]=marker[i].offset[1];
 }
 const uint16_t indices[6]={0,1,2,2,1,3};
 struct ssx3_vk_runtime_draw_request ball=alternate;
 ball.vertex_layout=SSX3_VK_VERTEX_SPHERE;ball.fragment_kind=SSX3_VK_FRAGMENT_SPHERE_FOG;
 ball.vertices=sphere;ball.glyph_uniforms=NULL;ball.sphere_uniforms=&fog;
 ball.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;ball.indices=indices;ball.index_count=6;
 assert(effect_samples(context,&cache,&target,&ball)==16);
 version_pixels(context,&color,red);
 fog.center_radius[2]=0.75f;
 assert(!effect_samples(context,&cache,&target,&ball));
 assert(!ssx3_vk_runtime_pipeline_cache_close(context,&cache));
 assert(!ssx3_vk_image_close(context,&depth));
 assert(!ssx3_vk_image_close(context,&texture));
 assert(!ssx3_vk_image_close(context,&color));
}
static void check_ssaa_targets(void)
{
 struct ssx3_vk_context context={0};
 assert(!ssx3_vk_instance_open(&context,0,NULL));
 assert(!ssx3_vk_device_open(&context,VK_NULL_HANDLE));
 ssx3_host_graphics_factory *factory=NULL;
 struct ssx3_host_graphics_options options={1,SSX3_GPU_GL_AUTO,1,2,SSX3_HOST_RENDER_GPU_BUDGET,
  SSX3_HOST_RENDER_READBACK_BUDGET,1280,960};
 assert(!ssx3_host_graphics_factory_create(&factory,&context,&options).code);
 ssx3_host_graphics_resource *resources[2]={0};
 for(unsigned i=0;i<2;i++){
  struct ssx3_host_graphics_configuration config={i?7680:5120,i?4320:2880,
   VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_D32_SFLOAT_S8_UINT,VK_SAMPLE_COUNT_1_BIT};
  assert(!ssx3_host_graphics_factory_resource_create(factory,&resources[i],&config).code);
  struct ssx3_host_graphics_clear clear={0,{37,139,219,255},0.5,0};
  assert(!ssx3_host_graphics_factory_clear(factory,resources[i],&clear).code);
  assert(!ssx3_host_graphics_factory_readback(factory,resources[i],0).code);
  struct ssx3_host_graphics_view view={0};
  assert(!ssx3_host_graphics_factory_retain(factory,resources[i],SSX3_HOST_GRAPHICS_COLOR0,&view).code);
  assert(view.readback_available&&view.bytes==(size_t)config.width*config.height*4);
  unsigned char pixel[4];size_t copied=0;
  assert(!ssx3_host_graphics_factory_copy(factory,&view,SSX3_HOST_GRAPHICS_PLANE_RGBA8,
    view.bytes-sizeof pixel,pixel,sizeof pixel,&copied).code);
  assert(copied==4&&!memcmp(pixel,clear.rgba,4));
  assert(!ssx3_host_graphics_factory_release(factory,&view).code);
 }
 for(unsigned i=0;i<2;i++)assert(!ssx3_host_graphics_factory_resource_destroy(factory,&resources[i]).code);
 assert(!ssx3_host_graphics_factory_destroy(&factory).code);
 assert(!ssx3_vk_device_close(&context));
 assert(!ssx3_vk_instance_close(&context));
}
static void check_aa_sampling(struct ssx3_vk_context *c)
{
 uint32_t mask=0;
 assert(!ssx3_vk_antialias_capabilities(c,&mask));
 for(unsigned mode=SSX3_VK_AA_FXAA;mode<=SSX3_VK_AA_SMAA;mode++){
  if(!(mask&(1u<<mode)))continue;
  struct ssx3_vk_antialias *aa=NULL;
  unsigned char expected[8*8*4];
  for(unsigned run=0;run<3;run++){
   unsigned offset=run==2,n=8+2*offset;
   uint32_t viewport[4]={offset,offset,8,8};
   unsigned char input[10*10*4],output[10*10*4];memset(input,71,sizeof input);
   for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++){
    unsigned char *pixel=input+4*((y+offset)*n+x+offset);
    pixel[0]=y>x?255:0;pixel[1]=run?x*31:0;pixel[2]=y*17;pixel[3]=x*25+y;
   }
   struct ssx3_vk_image image={0};struct ssx3_vk_transfer transfer={0};
   VkImageUsageFlags flags=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|
    VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
   assert(!ssx3_vk_image_open(c,&image,n,n,1,VK_FORMAT_R8G8B8A8_UNORM,flags,VK_IMAGE_ASPECT_COLOR_BIT,0));
   struct ssx3_vk_image_level level={input,n,n,n*n*4,n*4};
   assert(!ssx3_vk_image_upload_rgba(c,&transfer,&image,1,&level));
   assert(!ssx3_vk_transfer_close(c,&transfer));
   VkImageLayout old=image.layout;
   assert(!ssx3_vk_antialias_begin(c,&aa,&image,mode,viewport));
   assert(!ssx3_vk_antialias_finish(aa,SSX3_VK_WAIT_NS));
   assert(image.layout_known&&image.layout==old);
   assert(!ssx3_vk_images_readback(c,&transfer,&image,NULL,output,n*n*4,NULL,0));
   assert(!ssx3_vk_transfer_close(c,&transfer));
   if(run==1)memcpy(expected,output,sizeof expected);
   if(run==2)for(unsigned y=0;y<n;y++)for(unsigned x=0;x<n;x++){
    unsigned i=4*(y*n+x);
    const unsigned char *want=x&&x<9&&y&&y<9?expected+4*((y-1)*8+x-1):input+i;
    assert(!memcmp(output+i,want,4));
   }
   assert(!ssx3_vk_image_close(c,&image));
  }
  assert(!ssx3_vk_antialias_close(&aa)&&!aa);
 }
}
static void set_profile_env(const char *name,const char *value)
{
#ifdef _WIN32
 _putenv_s(name,value?value:"");
#else
 if(value)setenv(name,value,1);else unsetenv(name);
#endif
}
static void check_fragment_stats(void)
{
 const char *old_frag=getenv("SSX3_PROFILE_FRAGMENTS");
 const char *old_stride=getenv("SSX3_PROFILE_FRAGMENT_STRIDE");
 const char *old_light=getenv("SSX3_PROFILE_LIGHTING");
 char saved_frag[32]={0},saved_stride[32]={0},saved_light[32]={0};
 if(old_frag)snprintf(saved_frag,sizeof saved_frag,"%s",old_frag);
 if(old_stride)snprintf(saved_stride,sizeof saved_stride,"%s",old_stride);
 if(old_light)snprintf(saved_light,sizeof saved_light,"%s",old_light);
 set_profile_env("SSX3_PROFILE_FRAGMENTS","1");
 set_profile_env("SSX3_PROFILE_FRAGMENT_STRIDE","1");
 set_profile_env("SSX3_PROFILE_LIGHTING","1");
 struct ssx3_vk_context context={0};
 assert(!ssx3_vk_instance_open(&context,0,NULL));
 assert(context.profile_fragments==1&&context.profile_fragment_stride==1&&context.profile_lighting==1);
 assert(!ssx3_vk_device_open(&context,VK_NULL_HANDLE));
 struct ssx3_vk_image color={0},depth={0},texture={0};
 struct ssx3_vk_transfer transfer={0};
 VkImageUsageFlags cusage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 VkImageUsageFlags dusage=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 VkImageUsageFlags tusage=VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 assert(!ssx3_vk_image_open(&context,&color,4,4,1,VK_FORMAT_R8G8B8A8_UNORM,cusage,VK_IMAGE_ASPECT_COLOR_BIT,0));
 assert(!ssx3_vk_image_open(&context,&depth,4,4,1,VK_FORMAT_D32_SFLOAT_S8_UINT,dusage,VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT,SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32));
 assert(!ssx3_vk_image_open(&context,&texture,4,4,1,VK_FORMAT_R8G8B8A8_UNORM,tusage,VK_IMAGE_ASPECT_COLOR_BIT,0));
 const unsigned char white[4]={255,255,255,255};
 unsigned char texels[4*4*4];memset(texels,255,sizeof texels);
 struct ssx3_vk_image_level level={texels,4,4,sizeof texels,16};
 assert(!ssx3_vk_image_upload_rgba(&context,&transfer,&texture,1,&level));
 assert(!ssx3_vk_transfer_close(&context,&transfer));
 assert(!ssx3_vk_images_clear(&context,&transfer,&color,&depth,white,1.0f,0));
 assert(!ssx3_vk_transfer_close(&context,&transfer));
 struct ssx3_vk_runtime_pipeline_cache *cache=NULL;
 struct ssx3_vk_runtime_draw_batch *batch=NULL,*other=NULL;
 struct ssx3_vk_runtime_draw_target target={.color=&color,.depth=&depth,.texture=&texture};
 struct ssx3_vk_patch_vertex verts[4]={
  {.position={0,0,0.5f},.normal={0,0,1},.color={1,1,1,0.5f},.uv={0,0}},
  {.position={4,0,0.5f},.normal={0,0,1},.color={1,1,1,0.5f},.uv={1,0}},
  {.position={0,4,0.5f},.normal={0,0,1},.color={1,1,1,0.5f},.uv={0,1}},
  {.position={4,4,0.5f},.normal={0,0,1},.color={1,1,1,0.5f},.uv={1,1}}
 };
 const uint16_t quad[4]={0,1,2,3};
 struct ssx3_vk_patch_uniforms pu={
  .world_rows={{1,0,0,0},{0,1,0,0},{0,0,1,0}},
  .clip_rows={{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}},
  .lighting_constant={0.5f,0.5f,0.5f,1.0f},
  .uv_scale_offset={1,0,0,1},.color_scale_bias={1,0,0,1},.blend={0,0,0,1}
 };
 struct ssx3_vk_shader_viewport sv={.scale={1,1,16777215,1},.bias={0,0,0,0}};
 struct ssx3_vk_runtime_draw_request q={
  .vertices=verts,.vertex_count=4,.indices=quad,.index_count=4,
  .vertex_layout=SSX3_VK_VERTEX_PATCH,.patch_uniforms=&pu,.patch_variant=SSX3_VK_PATCH_COLOR,
  .shader_viewport=&sv,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
  .cull_mode=VK_CULL_MODE_NONE,.front_face=VK_FRONT_FACE_COUNTER_CLOCKWISE,
  .width=4,.height=4,.scissor_width=4,.scissor_height=4,
  .viewport={0,0,4,4,0,1},.color_mask=15,.depth_enable=1,.depth_write=1,.depth_func=VK_COMPARE_OP_LESS_OR_EQUAL,
  .blend_src=VK_BLEND_FACTOR_SRC_ALPHA,.blend_dst=VK_BLEND_FACTOR_ONE,.blend_equation=VK_BLEND_OP_ADD,
  .address_u=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.address_v=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
  .min_filter=VK_FILTER_LINEAR,.mag_filter=VK_FILTER_LINEAR,.mip_filter=VK_SAMPLER_MIPMAP_MODE_NEAREST,
  .fragment_kind=SSX3_VK_FRAGMENT_PATCH_SURFACE,.alpha_compare=VK_COMPARE_OP_GREATER,.alpha_reference=1,
  .defer_submit=1,.profile_view=0,.profile_sky=1
 };
 assert(!ssx3_vk_runtime_draw_batch_open(&context,&cache,&batch,&target));
 assert(!ssx3_vk_runtime_draw_batch_append(&context,batch,&q));
 pu.clip_rows[0][3]=0.001f;
 assert(!ssx3_vk_runtime_draw_batch_append(&context,batch,&q));
 q.profile_sky=0;q.fragment_kind=SSX3_VK_FRAGMENT_PATCH_SPECIAL;q.depth_write=0;q.blend_enable=1;
 assert(!ssx3_vk_runtime_draw_batch_append(&context,batch,&q));
 q.alpha_test=1;
 assert(!ssx3_vk_runtime_draw_batch_append(&context,batch,&q));
 q.profile_view=1;
 assert(!ssx3_vk_runtime_draw_batch_append(&context,batch,&q));
 assert(!ssx3_vk_runtime_draw_batch_submit(&context,batch));
 assert(!ssx3_vk_runtime_draw_batch_wait(&context,batch));
 unsigned ranges=0,total_ranges=0,trunc=0,missing=0,skipped=0;uint64_t inv=0;
 ssx3_vk_runtime_draw_batch_fragment_stats_info(batch,&ranges,&total_ranges,&trunc,&missing,&skipped,&inv);
 if(context.enabled_features.pipelineStatisticsQuery){
  assert(ranges==4&&total_ranges==4&&trunc==0&&missing==0&&skipped==0&&inv>=16);
 }else{
  assert(ranges==0&&total_ranges==0&&skipped==0);
 }
 assert(!ssx3_vk_runtime_draw_batch_rearm(&context,batch));
 assert(!ssx3_vk_runtime_draw_batch_submit(&context,batch));
 assert(!ssx3_vk_runtime_draw_batch_wait(&context,batch));
 ssx3_vk_runtime_draw_batch_fragment_stats_info(batch,&ranges,&total_ranges,&trunc,&missing,&skipped,&inv);
 if(context.enabled_features.pipelineStatisticsQuery)
  assert(ranges==4&&total_ranges==4&&trunc==0&&missing==0&&skipped==0&&inv>=16);
 assert(!ssx3_vk_runtime_draw_batch_open(&context,&cache,&other,&target));
 assert(!ssx3_vk_runtime_draw_batch_append(&context,other,&q));
 assert(!ssx3_vk_runtime_draw_batch_submit(&context,other));
 assert(!ssx3_vk_runtime_draw_batch_wait(&context,other));
 ssx3_vk_runtime_draw_batch_fragment_stats_info(other,&ranges,&total_ranges,&trunc,&missing,&skipped,&inv);
 if(context.enabled_features.pipelineStatisticsQuery)
  assert(ranges==1&&total_ranges==1&&trunc==0&&missing==0&&skipped==0&&inv>=16);
 assert(!ssx3_vk_runtime_draw_batch_close(&context,&other));
 assert(!ssx3_vk_runtime_draw_batch_rearm(&context,batch));
 assert(!ssx3_vk_runtime_draw_batch_submit(&context,batch));
 enum ssx3_vk_status tail_st=ssx3_vk_runtime_draw_batch_stage_tail(&context,batch,&target,&q,1);
 assert(!ssx3_vk_runtime_draw_batch_wait(&context,batch));
 if(tail_st==SSX3_VK_OK){
  assert(!ssx3_vk_runtime_draw_batch_select_tail(&context,batch));
  assert(!ssx3_vk_runtime_draw_batch_submit(&context,batch));
  assert(!ssx3_vk_runtime_draw_batch_wait(&context,batch));
  ssx3_vk_runtime_draw_batch_fragment_stats_info(batch,&ranges,&total_ranges,&trunc,&missing,&skipped,&inv);
  if(context.enabled_features.pipelineStatisticsQuery)assert(skipped==1&&ranges==0);
 }
 assert(!ssx3_vk_runtime_draw_batch_close(&context,&batch));
 assert(!ssx3_vk_runtime_draw_batch_open(&context,&cache,&batch,&target));
 for(unsigned i=0;i<SSX3_VK_FRAGMENT_STAT_SLOTS+3u;i++){
  q.profile_view=i&1u;
  assert(!ssx3_vk_runtime_draw_batch_append(&context,batch,&q));
 }
 assert(!ssx3_vk_runtime_draw_batch_submit(&context,batch));
 assert(!ssx3_vk_runtime_draw_batch_wait(&context,batch));
 ssx3_vk_runtime_draw_batch_fragment_stats_info(batch,&ranges,&total_ranges,&trunc,&missing,&skipped,&inv);
 if(context.enabled_features.pipelineStatisticsQuery){
  assert(ranges==SSX3_VK_FRAGMENT_STAT_SLOTS&&total_ranges==SSX3_VK_FRAGMENT_STAT_SLOTS+3u&&trunc==3u&&missing==0&&skipped==0&&inv>=16);
 }
 assert(!ssx3_vk_runtime_draw_batch_close(&context,&batch));
 assert(!ssx3_vk_runtime_pipeline_cache_close(&context,&cache));
 assert(!ssx3_vk_image_close(&context,&texture));
 assert(!ssx3_vk_image_close(&context,&depth));
 assert(!ssx3_vk_image_close(&context,&color));
 assert(!context.child_count&&!context.memory_reserved_bytes&&!context.submission_in_use);
 assert(!ssx3_vk_device_close(&context));
 assert(!ssx3_vk_instance_close(&context));
 set_profile_env("SSX3_PROFILE_FRAGMENTS",old_frag?saved_frag:NULL);
 set_profile_env("SSX3_PROFILE_FRAGMENT_STRIDE",old_stride?saved_stride:NULL);
 set_profile_env("SSX3_PROFILE_LIGHTING",old_light?saved_light:NULL);
}
static void check_beam_classifier(void)
{
 struct ssx3_patch_position pos[36];
 struct ssx3_patch_normal_color nc[36];
 struct ssx3_patch_texcoord uv[36];
 uint16_t idx[38];
 const float pi2=6.2831853071795864769f;
 for(unsigned s=0;s<2u;s++){
  float r0=s?1.0f:2.0f,r1=s?1.5f:3.0f;
  for(unsigned k=0;k<9u;k++){
   float ang=pi2*(float)(k%8u)/8.0f;
   float c=cosf(ang),sn=sinf(ang);
   unsigned b=s*18u+k*2u,f=b+1u;
   pos[b]=(struct ssx3_patch_position){{r0*c,r0*sn,0.0f}};
   pos[f]=(struct ssx3_patch_position){{r1*c,r1*sn,4.0f}};
   nc[b]=(struct ssx3_patch_normal_color){{0,0,1},{1,1,1,0.5f}};
   nc[f]=(struct ssx3_patch_normal_color){{0,0,1},{1,1,1,0.0f}};
   uv[b]=(struct ssx3_patch_texcoord){{0.0641f+(float)k*(0.0591f/8.0f),0.0014f}};
   uv[f]=(struct ssx3_patch_texcoord){{0.0641f+(float)k*(0.0591f/8.0f),0.1226f}};
  }
 }
 for(unsigned i=0;i<18u;i++)idx[i]=(uint16_t)i;
 idx[18]=17u;idx[19]=18u;idx[20]=18u;
 for(unsigned i=0;i<17u;i++)idx[21u+i]=(uint16_t)(19u+i);
 struct ssx3_patch_strip strip={.indices=idx,.index_count=38u,.admitted_index_count=38u,.min_index=0,.max_index=35u};
 struct ssx3_patch_tile tile={.positions=pos,.normal_colors=nc,.texcoords=uv,.position_count=36u,.normal_color_count=36u,.texcoord_count=36u,.generation=1u};
 assert(ssx3_patch_strip_admit_beam_topology(&strip)==1);
 assert(strip.beam_topology==1u&&strip.beam_shell_sides==8u);
 assert(ssx3_patch_strip_classify_beam(&strip,1u,&tile,&tile,0u,0u)==1);
 assert(strip.beam_checked==1u&&strip.beam_classified==1u);
 for(unsigned i=0;i<36u;i++){float tmp=uv[i].uv[0];uv[i].uv[0]=uv[i].uv[1];uv[i].uv[1]=tmp;}
 tile.generation=2u;
 assert(ssx3_patch_strip_classify_beam(&strip,1u,&tile,&tile,0u,0u)==1);
 nc[2].rgba[3]=0.2f;
 tile.generation=3u;
 assert(ssx3_patch_strip_classify_beam(&strip,1u,&tile,&tile,0u,0u)==0);
 nc[2].rgba[3]=0.5f;
 pos[18].xyz[0]=4.0f;
 tile.generation=4u;
 assert(ssx3_patch_strip_classify_beam(&strip,1u,&tile,&tile,0u,0u)==0);
 struct ssx3_patch_strip single={.indices=idx,.index_count=18u,.admitted_index_count=18u,.min_index=0,.max_index=17u};
 assert(ssx3_patch_strip_admit_beam_topology(&single)==0&&single.beam_topology==0u);
}
static uint64_t run_variant_draw(struct ssx3_vk_context *c,struct ssx3_vk_runtime_pipeline_cache **cache,
 struct ssx3_vk_image *color,struct ssx3_vk_image *depth,struct ssx3_vk_image *tex,struct ssx3_vk_image *tex2,
 const struct ssx3_vk_runtime_draw_request *q,unsigned char *rgba_out,unsigned char *depth_out,size_t bytes)
{
 struct ssx3_vk_runtime_draw_target target={.color=color,.depth=depth,.texture=tex,.lightmap=tex2};
 struct ssx3_vk_runtime_draw_batch *batch=NULL;
 assert(!ssx3_vk_runtime_draw_batch_open(c,cache,&batch,&target));
 assert(!ssx3_vk_runtime_draw_batch_append(c,batch,q));
 assert(!ssx3_vk_runtime_draw_batch_submit(c,batch));
 assert(!ssx3_vk_runtime_draw_batch_wait(c,batch));
 unsigned ranges=0,total_ranges=0,trunc=0,missing=0,skipped=0;uint64_t inv=0;
 ssx3_vk_runtime_draw_batch_fragment_stats_info(batch,&ranges,&total_ranges,&trunc,&missing,&skipped,&inv);
 assert(!ssx3_vk_runtime_draw_batch_close(c,&batch));
 struct ssx3_vk_transfer transfer={0};
 assert(!ssx3_vk_images_readback(c,&transfer,color,depth,rgba_out,bytes,depth_out,bytes));
 assert(!ssx3_vk_transfer_close(c,&transfer));
 return inv;
}
static void check_lighting_variants(void)
{
 check_beam_classifier();
 const char *old_frag=getenv("SSX3_PROFILE_FRAGMENTS");
 const char *old_stride=getenv("SSX3_PROFILE_FRAGMENT_STRIDE");
 char saved_frag[32]={0},saved_stride[32]={0};
 if(old_frag)snprintf(saved_frag,sizeof saved_frag,"%s",old_frag);
 if(old_stride)snprintf(saved_stride,sizeof saved_stride,"%s",old_stride);
 set_profile_env("SSX3_PROFILE_FRAGMENTS","1");
 set_profile_env("SSX3_PROFILE_FRAGMENT_STRIDE","1");
 struct ssx3_vk_context c={0};
 assert(!ssx3_vk_instance_open(&c,0,NULL));
 assert(!ssx3_vk_device_open(&c,VK_NULL_HANDLE));
 enum { W=16, H=16, BYTES=W*H*4 };
 struct ssx3_vk_image ref_c={0},ref_d={0},cand_c={0},cand_d={0},tex={0},tex2={0};
 struct ssx3_vk_transfer tr={0};
 VkImageUsageFlags cu=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 VkImageUsageFlags du=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 VkImageUsageFlags tu=VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 assert(!ssx3_vk_image_open(&c,&ref_c,W,H,1,VK_FORMAT_R8G8B8A8_UNORM,cu,VK_IMAGE_ASPECT_COLOR_BIT,0));
 assert(!ssx3_vk_image_open(&c,&ref_d,W,H,1,VK_FORMAT_D32_SFLOAT_S8_UINT,du,VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT,SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32));
 assert(!ssx3_vk_image_open(&c,&cand_c,W,H,1,VK_FORMAT_R8G8B8A8_UNORM,cu,VK_IMAGE_ASPECT_COLOR_BIT,0));
 assert(!ssx3_vk_image_open(&c,&cand_d,W,H,1,VK_FORMAT_D32_SFLOAT_S8_UINT,du,VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT,SSX3_VK_DEPTH_LOGICAL_D24S8_FROM_F32));
 assert(!ssx3_vk_image_open(&c,&tex,4,4,1,VK_FORMAT_R8G8B8A8_UNORM,tu,VK_IMAGE_ASPECT_COLOR_BIT,0));
 assert(!ssx3_vk_image_open(&c,&tex2,4,4,1,VK_FORMAT_R8G8B8A8_UNORM,tu,VK_IMAGE_ASPECT_COLOR_BIT,0));
 unsigned char tdata[4*4*4],tdata2[4*4*4];
 for(unsigned i=0;i<16u;i++){
  tdata[i*4+0]=(unsigned char)(80+i*10);tdata[i*4+1]=(unsigned char)(200-i*5);
  tdata[i*4+2]=(unsigned char)(120+i*4);tdata[i*4+3]=(unsigned char)(i<8u?40:220);
  tdata2[i*4+0]=180;tdata2[i*4+1]=160;tdata2[i*4+2]=210;tdata2[i*4+3]=255;
 }
 struct ssx3_vk_image_level lvl={tdata,4,4,sizeof tdata,16},lvl2={tdata2,4,4,sizeof tdata2,16};
 assert(!ssx3_vk_image_upload_rgba(&c,&tr,&tex,1,&lvl));assert(!ssx3_vk_transfer_close(&c,&tr));
 assert(!ssx3_vk_image_upload_rgba(&c,&tr,&tex2,1,&lvl2));assert(!ssx3_vk_transfer_close(&c,&tr));
 struct ssx3_vk_patch_vertex verts[4]={
  {.position={0,0,0.5f},.normal={0,0,1},.color={0.75f,0.5f,0.6f,0.5f},.uv={0,0}},
  {.position={(float)W,0,0.5f},.normal={0,0,1},.color={0.75f,0.5f,0.6f,0.5f},.uv={1,0}},
  {.position={0,(float)H,0.5f},.normal={0,0,1},.color={0.75f,0.5f,0.6f,0.5f},.uv={0,1}},
  {.position={(float)W,(float)H,0.5f},.normal={0,0,1},.color={0.75f,0.5f,0.6f,0.5f},.uv={1,1}}
 };
 const uint16_t quad[4]={0,1,2,3};
 struct ssx3_vk_patch_uniforms pu={
  .world_rows={{1,0,0,0},{0,1,0,0},{0,0,1,0}},
  .clip_rows={{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}},
  .lighting_constant={0.5f,0.5f,0.5f,1.0f},
  .uv_scale_offset={1,0,0,1},.color_scale_bias={1,0,0,1},.blend={0,0,0,1}
 };
 struct ssx3_vk_shader_viewport sv={.scale={1,1,16777215,1},.bias={0,0,0,0}};
 struct ssx3_vk_runtime_draw_request base={
  .vertices=verts,.vertex_count=4,.indices=quad,.index_count=4,
  .vertex_layout=SSX3_VK_VERTEX_PATCH,.patch_uniforms=&pu,.patch_variant=SSX3_VK_PATCH_COLOR,
  .shader_viewport=&sv,.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
  .cull_mode=VK_CULL_MODE_NONE,.front_face=VK_FRONT_FACE_COUNTER_CLOCKWISE,
  .width=W,.height=H,.scissor_width=W,.scissor_height=H,
  .viewport={0,0,(float)W,(float)H,0,1},.color_mask=15,.depth_enable=1,.depth_write=1,.depth_func=VK_COMPARE_OP_LESS_OR_EQUAL,
  .blend_src=VK_BLEND_FACTOR_ONE,.blend_dst=VK_BLEND_FACTOR_ZERO,.blend_equation=VK_BLEND_OP_ADD,
  .address_u=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.address_v=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
  .min_filter=VK_FILTER_LINEAR,.mag_filter=VK_FILTER_LINEAR,.mip_filter=VK_SAMPLER_MIPMAP_MODE_NEAREST,
  .lightmap_sampler={VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,VK_FILTER_LINEAR,VK_FILTER_LINEAR,VK_SAMPLER_MIPMAP_MODE_NEAREST,0,0,0},
  .fragment_kind=SSX3_VK_FRAGMENT_PATCH_SURFACE,.alpha_compare=VK_COMPARE_OP_GREATER,.alpha_reference=64,
  .fog_enabled=1,.fog_curve=SSX3_VK_FOG_LINEAR,.fog_bias=0.25f,.fog_slope=0.5f,.fog_color={0.2f,0.4f,0.6f,1.0f},
  .defer_submit=1,.profile_view=0
 };
 struct ssx3_vk_runtime_draw_request bad=base;
 bad.fragment_variant=SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA;bad.alpha_test=1;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=base;bad.fragment_variant=SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA;bad.alpha_discard=1;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=base;bad.fragment_variant=SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA;bad.patch_disabled_textures=1;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=base;bad.fragment_variant=SSX3_VK_FRAG_VARIANT_EXACT_NO_DEPTH;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=base;bad.fragment_variant=SSX3_VK_FRAG_VARIANT_EXACT_NO_DEPTH;bad.depth_write=0;bad.depth_func=VK_COMPARE_OP_ALWAYS;bad.stencil_enable=1;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=base;bad.fragment_variant=SSX3_VK_FRAG_VARIANT_EXACT_NO_DEPTH;bad.depth_write=0;bad.depth_func=VK_COMPARE_OP_ALWAYS;bad.measure_visibility=1;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=base;bad.fragment_variant=SSX3_VK_FRAG_VARIANT_EXACT_NO_DEPTH;bad.depth_write=0;bad.depth_func=VK_COMPARE_OP_ALWAYS;bad.fragment_kind=SSX3_VK_FRAGMENT_PATCH_DETAIL;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=base;bad.shading_rate=SSX3_VK_SHADING_RATE_2X2;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=base;bad.fragment_variant=SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA;bad.shading_rate=SSX3_VK_SHADING_RATE_2X2;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 struct ssx3_vk_runtime_draw_request beam=base;
 beam.fragment_kind=SSX3_VK_FRAGMENT_PATCH_SPECIAL;beam.beam_classified=1;
 beam.blend_enable=1;beam.blend_src=VK_BLEND_FACTOR_SRC_ALPHA;beam.blend_dst=VK_BLEND_FACTOR_ONE;beam.blend_equation=VK_BLEND_OP_ADD;
 beam.color_mask=7;beam.depth_enable=1;beam.depth_write=0;beam.depth_func=VK_COMPARE_OP_LESS_OR_EQUAL;
 beam.fragment_variant=SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA;
 assert(ssx3_vk_runtime_draw_request_supported(&beam));
 bad=beam;bad.shading_rate=SSX3_VK_SHADING_RATE_2X1;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=beam;bad.shading_rate=SSX3_VK_SHADING_RATE_1X2;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=beam;bad.shading_rate=SSX3_VK_SHADING_RATE_2X2;assert(ssx3_vk_runtime_draw_request_supported(&bad));
 bad=beam;bad.beam_classified=0;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=beam;bad.cull_mode=VK_CULL_MODE_BACK_BIT;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=beam;bad.color_mask=3;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=beam;bad.depth_write=1;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=beam;bad.alpha_test=1;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=beam;bad.profile_view=2;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad=beam;bad.fragment_variant=SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_ALPHA;assert(!ssx3_vk_runtime_draw_request_supported(&bad));
 bad.alpha_test=1;assert(ssx3_vk_runtime_draw_request_supported(&bad));
 bad.shading_rate=SSX3_VK_SHADING_RATE_2X2;assert(ssx3_vk_runtime_draw_request_supported(&bad));
 assert(c.single_sample_shading_rate_mask&1u);
 struct ssx3_vk_runtime_pipeline_cache *cache=NULL;
 assert(!ssx3_vk_runtime_programs_prepare(&c,&cache));
 const unsigned char bg[4]={37,81,149,211};
 assert(!ssx3_vk_images_clear(&c,&tr,&cand_c,&cand_d,bg,0.75f,0x5a));assert(!ssx3_vk_transfer_close(&c,&tr));
 struct ssx3_vk_runtime_draw_batch *no_depth_batch=NULL;
 struct ssx3_vk_runtime_draw_target no_depth_target={.color=&cand_c,.texture=&tex};
 assert(!ssx3_vk_runtime_draw_batch_open(&c,&cache,&no_depth_batch,&no_depth_target));
 assert(ssx3_vk_runtime_draw_batch_append(&c,no_depth_batch,&beam)==SSX3_VK_PROFILE);
 assert(!ssx3_vk_runtime_draw_batch_close(&c,&no_depth_batch));
 unsigned char ref_rgba[BYTES],ref_depth_bytes[BYTES],cand_rgba[BYTES],cand_depth_bytes[BYTES];
 struct {enum ssx3_vk_fragment_kind fk;enum ssx3_vk_fragment_variant var;unsigned de,dw;VkCompareOp df;unsigned at;} exact_cases[]={
  {SSX3_VK_FRAGMENT_PATCH_SURFACE,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA,1,1,VK_COMPARE_OP_LESS_OR_EQUAL,0},
  {SSX3_VK_FRAGMENT_PATCH_DETAIL,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA,1,1,VK_COMPARE_OP_LESS_OR_EQUAL,0},
  {SSX3_VK_FRAGMENT_PATCH_SURFACE,SSX3_VK_FRAG_VARIANT_EXACT_NO_DEPTH,1,0,VK_COMPARE_OP_ALWAYS,1},
  {SSX3_VK_FRAGMENT_PATCH_SURFACE,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA_NO_DEPTH,1,0,VK_COMPARE_OP_ALWAYS,0},
  {SSX3_VK_FRAGMENT_PATCH_SPECIAL,SSX3_VK_FRAG_VARIANT_EXACT_NO_ALPHA_NO_DEPTH,0,0,VK_COMPARE_OP_ALWAYS,0}
 };
 for(unsigned i=0;i<sizeof exact_cases/sizeof exact_cases[0];i++){
  assert(!ssx3_vk_images_clear(&c,&tr,&ref_c,&ref_d,bg,0.75f,0x5a));assert(!ssx3_vk_transfer_close(&c,&tr));
  assert(!ssx3_vk_images_clear(&c,&tr,&cand_c,&cand_d,bg,0.75f,0x5a));assert(!ssx3_vk_transfer_close(&c,&tr));
  struct ssx3_vk_runtime_draw_request r=base;
  r.fragment_kind=exact_cases[i].fk;r.depth_enable=exact_cases[i].de;r.depth_write=exact_cases[i].dw;
  r.depth_func=exact_cases[i].df;r.alpha_test=exact_cases[i].at;r.fragment_variant=SSX3_VK_FRAG_VARIANT_REFERENCE;
  struct ssx3_vk_runtime_draw_request cand=r;cand.fragment_variant=exact_cases[i].var;
  struct ssx3_vk_image *t2=r.fragment_kind==SSX3_VK_FRAGMENT_PATCH_DETAIL?&tex2:NULL;
  run_variant_draw(&c,&cache,&ref_c,&ref_d,&tex,t2,&r,ref_rgba,ref_depth_bytes,BYTES);
  run_variant_draw(&c,&cache,&cand_c,&cand_d,&tex,t2,&cand,cand_rgba,cand_depth_bytes,BYTES);
  assert(!memcmp(ref_rgba,cand_rgba,BYTES));
  assert(!memcmp(ref_depth_bytes,cand_depth_bytes,BYTES));
 }
 struct ssx3_vk_patch_vertex right_half[4]={
  {.position={(float)(W/2),0,0.85f},.normal={0,0,1},.color={0.2f,0.2f,0.2f,1.0f},.uv={0,0}},
  {.position={(float)W,0,0.85f},.normal={0,0,1},.color={0.2f,0.2f,0.2f,1.0f},.uv={1,0}},
  {.position={(float)(W/2),(float)H,0.85f},.normal={0,0,1},.color={0.2f,0.2f,0.2f,1.0f},.uv={0,1}},
  {.position={(float)W,(float)H,0.85f},.normal={0,0,1},.color={0.2f,0.2f,0.2f,1.0f},.uv={1,1}}
 };
 struct ssx3_vk_runtime_draw_request depth_setup=base;
 depth_setup.vertices=right_half;depth_setup.depth_enable=1;depth_setup.depth_write=1;depth_setup.depth_func=VK_COMPARE_OP_ALWAYS;
 for(unsigned mode=0;mode<2u;mode++){
  assert(!ssx3_vk_images_clear(&c,&tr,&ref_c,&ref_d,bg,0.25f,0x33));assert(!ssx3_vk_transfer_close(&c,&tr));
  assert(!ssx3_vk_images_clear(&c,&tr,&cand_c,&cand_d,bg,0.25f,0x33));assert(!ssx3_vk_transfer_close(&c,&tr));
  run_variant_draw(&c,&cache,&ref_c,&ref_d,&tex,NULL,&depth_setup,ref_rgba,ref_depth_bytes,BYTES);
  run_variant_draw(&c,&cache,&cand_c,&cand_d,&tex,NULL,&depth_setup,cand_rgba,cand_depth_bytes,BYTES);
  struct ssx3_vk_runtime_draw_request br=beam,bc=beam;
  br.alpha_test=bc.alpha_test=mode;
  br.fragment_variant=SSX3_VK_FRAG_VARIANT_REFERENCE;
  bc.fragment_variant=mode?SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_ALPHA:SSX3_VK_FRAG_VARIANT_BEAM_DEPTH_NO_ALPHA;
  uint64_t ref_inv=run_variant_draw(&c,&cache,&ref_c,&ref_d,&tex,NULL,&br,ref_rgba,ref_depth_bytes,BYTES);
  uint64_t cand_inv=run_variant_draw(&c,&cache,&cand_c,&cand_d,&tex,NULL,&bc,cand_rgba,cand_depth_bytes,BYTES);
  assert(!memcmp(ref_rgba,cand_rgba,BYTES));
  assert(!memcmp(ref_depth_bytes,cand_depth_bytes,BYTES));
  if(c.enabled_features.pipelineStatisticsQuery&&ref_inv>=(uint64_t)(W*H)){
   fprintf(stderr,"NATIVE_LIGHTING_VARIANT_TEST mode=%u ref_inv=%llu cand_inv=%llu\n",mode,(unsigned long long)ref_inv,(unsigned long long)cand_inv);
   if(!mode)assert(cand_inv<ref_inv);
   else assert(cand_inv<=ref_inv);
  }
  if(c.fragment_shading_rate_enabled&&(c.single_sample_shading_rate_mask&(1u<<SSX3_VK_SHADING_RATE_2X2))){
   assert(!ssx3_vk_images_clear(&c,&tr,&cand_c,&cand_d,bg,0.25f,0x33));assert(!ssx3_vk_transfer_close(&c,&tr));
   run_variant_draw(&c,&cache,&cand_c,&cand_d,&tex,NULL,&depth_setup,cand_rgba,cand_depth_bytes,BYTES);
   struct ssx3_vk_runtime_draw_request bv=bc;
   bv.shading_rate=SSX3_VK_SHADING_RATE_2X2;
   uint64_t vrs_inv=run_variant_draw(&c,&cache,&cand_c,&cand_d,&tex,NULL,&bv,cand_rgba,cand_depth_bytes,BYTES);
   assert(!memcmp(ref_depth_bytes,cand_depth_bytes,BYTES));
   for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W/2u;x++){
    size_t off=((size_t)y*W+x)*4u;
    assert(!memcmp(ref_rgba+off,cand_rgba+off,4u));
   }
   for(unsigned y=0;y<H;y++)for(unsigned x=0;x<W;x++){
    size_t off=((size_t)y*W+x)*4u;
    assert(cand_rgba[off+3]==ref_rgba[off+3]);
   }
   if(c.enabled_features.pipelineStatisticsQuery){
    fprintf(stderr,"NATIVE_LIGHTING_VRS_TEST mode=%u inv_1x1=%llu inv_2x2=%llu\n",mode,(unsigned long long)cand_inv,(unsigned long long)vrs_inv);
    assert(vrs_inv<cand_inv);
   }
  }
 }
 assert(!ssx3_vk_runtime_pipeline_cache_close(&c,&cache));
 assert(!ssx3_vk_image_close(&c,&tex2));
 assert(!ssx3_vk_image_close(&c,&tex));
 assert(!ssx3_vk_image_close(&c,&cand_d));
 assert(!ssx3_vk_image_close(&c,&cand_c));
 assert(!ssx3_vk_image_close(&c,&ref_d));
 assert(!ssx3_vk_image_close(&c,&ref_c));
 assert(!c.child_count&&!c.memory_reserved_bytes&&!c.submission_in_use);
 assert(!ssx3_vk_device_close(&c));
 assert(!ssx3_vk_instance_close(&c));
 set_profile_env("SSX3_PROFILE_FRAGMENTS",old_frag?saved_frag:NULL);
 set_profile_env("SSX3_PROFILE_FRAGMENT_STRIDE",old_stride?saved_stride:NULL);
}
static void check_render_versions(void)
{
 struct ssx3_vk_context context={0};
 assert(ssx3_vk_instance_open(&context,0,NULL)==SSX3_VK_OK);
 assert(ssx3_vk_device_open(&context,VK_NULL_HANDLE)==SSX3_VK_OK);
 if(!context.profile_fragments)assert(!context.enabled_features.pipelineStatisticsQuery);
 struct ssx3_vk_image image={0};struct ssx3_vk_transfer transfer={0};
 const VkImageUsageFlags usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|
  VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 const unsigned char red[4]={255,0,0,255},blue[4]={0,0,255,255},green[4]={0,255,0,255};
 assert(ssx3_vk_image_open(&context,&image,4,4,1,VK_FORMAT_R8G8B8A8_UNORM,usage,VK_IMAGE_ASPECT_COLOR_BIT,0)==SSX3_VK_OK);
 assert(ssx3_vk_images_clear(&context,&transfer,&image,NULL,red,0,0)==SSX3_VK_OK);
 assert(ssx3_vk_transfer_close(&context,&transfer)==SSX3_VK_OK);
 struct ssx3_native_render_frame_version *a=NULL,*b=NULL,*c=NULL,*d=NULL;
 assert(ssx3_native_render_frame_version_open(&a,&context)==SSX3_VK_OK);
 version_clear(&context,a,&image,blue);
 assert(ssx3_native_render_frame_prepare_output(a,&image)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_version_seal(a));
 const struct ssx3_native_render_frame_resource *ar=ssx3_native_render_frame_resource(ssx3_native_render_frame_first(a),0);
 assert(ar==ssx3_native_render_frame_output(a));
 assert(ssx3_native_render_frame_version_open(&b,&context)==SSX3_VK_OK);
 version_clear(&context,b,&image,green);
 assert(ssx3_native_render_frame_prepare_output(b,&image)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_version_seal(b));
 const struct ssx3_native_render_frame_resource *br=ssx3_native_render_frame_resource(ssx3_native_render_frame_first(b),0);
 assert(ar!=br);
 /* Adjacent unchanged frames share the real snapshot. An external write
  * and owner-address reuse must preserve both old immutable frame inputs. */
 assert(ssx3_native_render_frame_version_open(&c,&context)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_prepare_output(c,&image)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_version_seal(c));
 assert(ssx3_native_render_frame_version_open(&d,&context)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_prepare_output(d,&image)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_version_seal(d));
 struct ssx3_vk_image *shared=ssx3_native_render_frame_resource_initial(ssx3_native_render_frame_output(c));
 assert(shared==ssx3_native_render_frame_resource_initial(ssx3_native_render_frame_output(d)));
 assert(ssx3_vk_images_clear(&context,&transfer,&image,NULL,red,0,0)==SSX3_VK_OK);
 assert(ssx3_vk_transfer_close(&context,&transfer)==SSX3_VK_OK);
 assert(ssx3_vk_image_close(&context,&image)==SSX3_VK_OK);
 check_world_effects(&context);
 check_aa_sampling(&context);
 check_render_redraw(&context);
 assert(ssx3_vk_image_open(&context,&image,4,4,1,VK_FORMAT_R8G8B8A8_UNORM,usage,VK_IMAGE_ASPECT_COLOR_BIT,0)==SSX3_VK_OK);
 version_pixels(&context,ssx3_native_render_frame_resource_initial(ar),red);
 version_pixels(&context,ssx3_native_render_frame_resource_initial(br),blue);
 version_pixels(&context,shared,green);
 assert(ssx3_native_render_frame_version_close(&d)==SSX3_VK_OK);
 version_pixels(&context,shared,green);
 assert(ssx3_native_render_frame_version_close(&c)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_version_close(&b)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_version_close(&a)==SSX3_VK_OK);
 /* A genuinely undefined attachment has no fabricated initial snapshot;
  * its actual initializing clear remains an ordered operation. */
 assert(ssx3_native_render_frame_version_open(&a,&context)==SSX3_VK_OK);
 version_clear(&context,a,&image,blue);
 assert(ssx3_native_render_frame_prepare_output(a,&image)==SSX3_VK_OK);
 assert(ssx3_native_render_frame_version_seal(a));
 ar=ssx3_native_render_frame_output(a);struct ssx3_native_render_frame_image_info info={0};
 assert(ssx3_native_render_frame_resource_info(ar,&info)&&info.undefined);
 assert(!ssx3_native_render_frame_resource_initial(ar));version_pixels(&context,&image,blue);
 assert(ssx3_native_render_frame_version_close(&a)==SSX3_VK_OK);
 assert(ssx3_vk_image_close(&context,&image)==SSX3_VK_OK);
 assert(!context.child_count&&!context.memory_reserved_bytes&&!context.submission_in_use);
 assert(ssx3_vk_device_close(&context)==SSX3_VK_OK);
 assert(ssx3_vk_instance_close(&context)==SSX3_VK_OK);
 check_fragment_stats();
 check_lighting_variants();
}
