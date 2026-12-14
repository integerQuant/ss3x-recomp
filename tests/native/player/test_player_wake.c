/* Continue inside the reused renderer fixture. Pose, velocity, material and
 * Physics values below are explicit component inputs, never a published Player.
 * The process tuning/noise, wake texture, command banks and Vulkan are real. */
#include "physics/board/board_wake.h"
#include "physics/world/surface_properties.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "rendering/startup/process.h"
#include "rendering/renderer/internal.h"
#include "rendering/frames/frame.h"
#include "services/game/game_camera.h"
#include "rendering/fonts/glyph_producer.h"
#include "services/io/async_file_load.h"
#include "rendering/textures/texture_registry.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The genuine frontend load intentionally admits particle.xsh only. Borrow
 * its wake image if present; otherwise this component fixture owns the real
 * effects.xsh image through draw retirement without changing frontend slots. */
static int load_wake_image(struct ssx3_native_first_state *s,int32_t *selector)
{
 struct ssx3_native_async_file_load *load=NULL;
 struct ssx3_native_file_result result={0};
 struct ssx3_owned_texture_collection collection={0};
 unsigned char *bytes=NULL;size_t size=0,transferred=0;int error=0;
 if(!ssx3_native_async_file_start_allocated(&load,s->process->files,"data/textures/effects.xsh",&result)||
    !ssx3_native_async_file_join(load,&transferred,&result)||
    !ssx3_native_async_file_take_buffer(load,&bytes,&size)||size!=transferred){error=result.native_error?result.native_error:EIO;goto done;}
 if(!ssx3_native_async_file_close(&load,&result)){error=result.native_error?result.native_error:EIO;goto done;}
 enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&collection,bytes,size);
 if(status!=SSX3_TEXTURE_COLLECTION_OK){error=status==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:EINVAL;goto done;}
 const struct ssx3_named_texture_asset *wake=NULL;
 for(size_t i=0;i<collection.collection.count;i++){
  const struct ssx3_named_texture_asset *asset=&collection.collection.assets[i];
  if(!strcmp(asset->name,"wake")){wake=asset;break;}
 }
 if(!wake){error=ENODATA;goto done;}
 struct ssx3_texture_load_outcome outcome={0};
 if(!ssx3_renderer_texture_load_packed(s->process->renderer,-1,SSX3_TEXTURE_SOURCE_OWNED,
    wake->packed_image,wake->packed_bytes,selector,&outcome))error=EIO;
done:
 if(load){int stop_error=0;(void)ssx3_native_async_file_stop(load,&stop_error);
  (void)ssx3_native_async_file_retire_attempt(load,&transferred,&result);
  if(!ssx3_native_async_file_close(&load,&result))abort();}
 ssx3_texture_collection_close(&collection);free(bytes);return error;
}

int ssx3_test_player_wake(struct ssx3_native_first_state *s,
 struct ssx3_renderer_process *render)
{
 struct ssx3_renderer *r=s->process->renderer;
 struct ssx3_render_world *world=r->owner->world;
 struct ssx3_command_banks *banks=&r->owner->commands;
 struct ssx3_surface_properties_cache surface={0};
 struct ssx3_player_board_wake wake={0};
 int32_t owned_texture=-1;
 const char *stage="actual surface ownership";
 int error=ssx3_surface_properties_cache_open(&surface,&s->process->process_context->surface_tuning);
 if(error)goto done;
 if(surface.rows[0].wake.parameter48!=1.0f||surface.rows[0].wake.parameter4c!=0.5f||
    surface.rows[2].wake.word84!=1u||surface.rows[4].wake.parameter48!=0.0f||
    surface.rows==s->process->process_context->surface_tuning.rows){error=EIO;goto done;}
 const float color[4]={0.25f,0.5f,0.75f,1.0f};
 /* Authenticated3017E4..301820 values, before any game tuning writes. */
 const struct ssx3_player_wake_tuning tuning={
  .scroll_e4=0x1.47ae14p-7f,.intensity_e8=0x1.99999ap-1f,.intensity_ec=0.5f,
  .intensity_limit_f0=0.25f,.intensity_scale_f4=2.0f,.carve_threshold_f8=0.25f,
  .carve_scale_fc=0x1.59999ap+1f,.carve_speed_1800=20.0f,.carve_limit_1804=0x1.666666p-2f,
  .spray_threshold_1808=0x1.147ae2p-1f,.spray_scale_180c=35.0f,
  .spray_speed_1810=40.0f,.spray_limit_1814=4.5f,.age_scale_1818=0x1.99999ap-5f,
  .noise_scale_181c=0.25f,.phase_rate_1820=2.0f,.zero_vector=world->zero_vector,
  .initial_offset=world->zero_vector,.effect_color=color,.noise=&world->particle_inputs.noise};
 float matrix[16];memcpy(matrix,world->identity_matrix,sizeof matrix);
 const float velocity[4]={1000.0f,0.0f,0.0f,0.0f},direction[4]={0.0f,1.0f,0.0f,0.0f};
 float motion260=-1.0f,motion278=0.5f,motion284=0.0f,motion2e4=0.0f;
 int32_t physics=0;uint8_t flip=0;
 const struct ssx3_player_wake_inputs inputs={.velocity_250=velocity,.direction_3d0=direction,
  .velocity_axis_410=world->unit_axes[0],.bone_matrix_30=matrix,.bone_matrix_34=world->identity_matrix,
  .motion_260=&motion260,.motion_278=&motion278,.motion_284=&motion284,.motion_2e4=&motion2e4,
  .flip_38c=&flip,.physics_state_e60=&physics,.surface=&surface.rows[2].wake};
 stage="constructor/reset and original emission";
 error=ssx3_player_board_wake_open(&wake,-1,-1500.0f,world->zero_vector);if(error)goto done;
 if(wake.tracks!=4||wake.capacity!=20){error=EIO;goto done;}
 error=ssx3_player_board_wake_reset(&wake,0,-1500.0f,world->zero_vector);if(error)goto done;
 error=ssx3_player_board_wake_update(&wake,&inputs,&tuning);if(error)goto done;
 if(!wake.active||wake.used!=2||wake.tracks!=5||wake.capacity!=30){error=EIO;goto done;}
 matrix[12]=80.0f;
 error=ssx3_player_board_wake_update(&wake,&inputs,&tuning);if(error)goto done;
 if(!wake.active||wake.used!=3||!(wake.gain>0.0f)){error=EIO;goto done;}
 stage="actual physics decline and surface retirement";
 physics=1;error=ssx3_player_board_wake_update(&wake,&inputs,&tuning);if(error)goto done;
 if(wake.active||wake.alpha!=0.0f||wake.used!=3){error=EIO;goto done;}
 /* The update retains no borrowed material row past the operation. */
 ssx3_surface_properties_cache_close(&surface);
 error=ssx3_surface_properties_cache_open(&surface,&s->process->process_context->surface_tuning);
 if(error)goto done;
 if(surface.rows[2].wake.word84!=1u){error=EIO;goto done;}
 stage="real strip commands and Vulkan retirement";
 const int32_t *texture=&r->effect_assets->selectors[SSX3_EFFECT_ASSET_WAKE];
 if(*texture<0){error=load_wake_image(s,&owned_texture);if(error)goto done;texture=&owned_texture;}
 struct ssx3_camera_state *camera=r->camera;
 if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3||
    !ssx3_renderer_state_scope_available(r)){error=EBUSY;goto done;}
 memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 if(!ssx3_renderer_view_stack_push(r,&render->view)){ssx3_renderer_pop_camera(r);error=EBUSY;goto done;}
 if(!ssx3_native_game_camera_apply(&s->camera,r,&render->view))error=EIO;
 unsigned bank=(unsigned)(r->frame_number%2);
 size_t before=banks->bank[bank].used;
 struct ssx3_strip_chain_command *queued=r->strip_cursor;
 uint32_t disabled=1;
 if(!error)error=ssx3_player_board_wake_draw(&wake,r,banks,&disabled,texture);
 if(!error&&banks->bank[bank].used!=before)error=EIO;
 disabled=0;
 if(!error)error=ssx3_player_board_wake_draw(&wake,r,banks,&disabled,texture);
 if(!ssx3_renderer_view_stack_pop(r,&render->view)&&!error)error=EIO;
 ssx3_renderer_pop_camera(r);
 if(error)goto done;
 if(r->strip_cursor-queued!=4||banks->bank[bank].used!=before+4||queued->count!=6){error=EIO;goto done;}
 struct ssx3_glyph_vertex snapshot[6];
 struct ssx3_glyph_vertex *vertices=(struct ssx3_glyph_vertex *)r->mapped_quad_vertices+queued->first_vertex;
 memcpy(snapshot,vertices,sizeof snapshot);
 ssx3_player_board_wake_close(&wake);
 if(memcmp(snapshot,vertices,sizeof snapshot)){error=EIO;goto done;}
 for(unsigned i=0;i<2;i++){
  ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r)){error=r->native_error?r->native_error:EIO;break;}
 }
done:
 ssx3_player_board_wake_close(&wake);ssx3_surface_properties_cache_close(&surface);
 if(owned_texture>=0&&!ssx3_renderer_texture_remove(r,(unsigned)owned_texture)&&!error)error=EIO;
 if(error)fprintf(stderr,"player wake fixture: stage=%s error=%d\n",stage,error);
 else puts("PLAYER_WAKE_PASS real_surface_rows authored_update physics_decline material_reentry strip_snapshot Vulkan_retirement");
 return error;
}
