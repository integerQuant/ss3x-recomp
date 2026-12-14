#include "gameplay/course/course.h"
#include "gameplay/world/sky.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "rendering/frames/gameplay_transition_views.h"
#include "rendering/effects/game_effect_draw.h"
#include "rendering/commands/blit_producer.h"
#include "services/io/async_file_load.h"
#include "rendering/textures/texture_registry.h"
#include "rendering/textures/texture_table.h"
#include "rendering/geometry/rotated_quad.h"
#include "scene/spatial/screen_rectangle.h"
/* Borrow missing images from the genuine effects.xsh collection, preserving
 * the independently owned frontend particle selector domain. */
static int active_draw_splash_images(struct player_speech_fixture *f,struct ssx3_renderer *r,int32_t owned[2])
{
 static const char *const names[2]={"ices","icel"};
 struct ssx3_native_async_file_load *load=NULL;struct ssx3_native_file_result result={0};
 struct ssx3_owned_texture_collection collection={0};unsigned char *bytes=NULL;
 size_t size=0,transferred=0;int error=0;
 if(!ssx3_native_async_file_start_allocated(&load,f->sound->files,"data/textures/effects.xsh",&result)||
    !ssx3_native_async_file_join(load,&transferred,&result)||
    !ssx3_native_async_file_take_buffer(load,&bytes,&size)||size!=transferred){error=result.native_error?result.native_error:EIO;goto done;}
 if(!ssx3_native_async_file_close(&load,&result)){error=result.native_error?result.native_error:EIO;goto done;}
 enum ssx3_texture_collection_status status=ssx3_texture_collection_decode(&collection,bytes,size);
 if(status!=SSX3_TEXTURE_COLLECTION_OK){error=status==SSX3_TEXTURE_COLLECTION_NOMEM?ENOMEM:EINVAL;goto done;}
 for(unsigned i=0;i<2&&!error;i++){
  if(r->effect_assets->selectors[66+i]>=0)continue;
  const struct ssx3_named_texture_asset *asset=NULL;
  for(size_t j=0;j<collection.collection.count;j++)if(!strcmp(collection.collection.assets[j].name,names[i])){asset=&collection.collection.assets[j];break;}
  if(!asset){error=ENODATA;break;}
  struct ssx3_texture_load_outcome outcome={0};
  if(!ssx3_renderer_texture_load_packed(r,-1,SSX3_TEXTURE_SOURCE_OWNED,asset->packed_image,asset->packed_bytes,&owned[i],&outcome))error=EIO;
  if(owned[i]>=0)r->effect_assets->selectors[66+i]=owned[i];
 }
done:
 if(load){int stop_error=0;(void)ssx3_native_async_file_stop(load,&stop_error);
  (void)ssx3_native_async_file_retire_attempt(load,&transferred,&result);
  if(!ssx3_native_async_file_close(&load,&result))abort();}
 ssx3_texture_collection_close(&collection);free(bytes);return error;
}
#include "effect_groups_probe.inc"
#include "crowd3d_probe.inc"
#include "crowd2d_probe.inc"
static int32_t active_draw_tick(void);
static double active_draw_time(void);
static int active_draw_pump(struct player_speech_fixture *);
#include "category_retirement_probe.inc"
#include "hidden_path_restore_probe.inc"
#include "fade_positive_probe.inc"
#include "scripts/script_camera_late_probe.inc"
#include "audio/audio46_speech_probe.inc"
#include "scripts/script_relative_frames_probe.inc"
#include "fence36_probe.inc"
/* A real group request through 1A2E90/1A5790; no section or group state is
 * assigned by the fixture. All loaded resources retain their original owners. */
static int32_t active_draw_tick(void)
{
 uint32_t value=ssx3_native_game_scheduler_elapsed_ticks(dynamic_audio->scheduler);int32_t tick;
 memcpy(&tick,&value,4);return tick;
}
static double active_draw_time(void)
{struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;return (double)t.tv_sec+(double)t.tv_nsec*1e-9;}
static int active_draw_pump(struct player_speech_fixture *f)
{
 int e=0;if(!ssx3_native_file_pump_actor(f->sound->files,&e))return e?e:EIO;
 ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);
 e=atomic_load(&f->sound->process->callbacks->error);if(e)return e;
 struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);return 0;
}
static int active_draw_sections_pending(const struct ssx3_native_grid_actor *grid)
{
 for(size_t i=0;i<grid->descriptor.section_count;i++)if(grid->sections.sections[i].state)return 1;
 return 0;
}
/* Active section/group and view come from the normal course scheduler and
 * camera owners. Object126 is another real lane1 LUN61 consumer in group27. */
static int active_draw_material35(struct player_speech_fixture *f,struct ssx3_player *p,
 const struct ssx3_grid_script_actor_services *owners,struct ssx3_command_banks *banks)
{
 struct ssx3_gameplay_world *gw=&f->world;struct ssx3_native_grid_actor *grid=&gw->parent.grid;
 struct ssx3_world_resource_collection *c=owners->world->categories[8];
 if(!c||!c->slots[3]||c->count[3]<=126)return ENODATA;
 struct ssx3_grid_object *o=c->slots[3][126].object;struct ssx3_renderer *r=owners->render->renderer;
 if(!o||o->actor||!o->model||!o->model->binding_count||!o->model->bindings||!o->model->bindings[0])return ENODATA;
 int16_t texture=o->model->bindings[0]->texture[0];
 if(texture!=138||!r->textures.entry[texture]||!r->textures.entry[texture]->image)return ENODATA;
 if(((o->key>>8)&255)!=8||(int16_t)(o->key>>16)!=27||grid->sections.sections[8].state!=6||grid->scheduler.groups[27].state!=3)return ENODATA;
 uint32_t selector;int e=ssx3_grid_metadata_parent_select(&gw->parent.metadata,o,1,&selector);
 if(e)return e;if(selector!=0x3d08u)return EINVAL;
 if(f->game.surface_effects)return EBUSY;
 struct ssx3_patch_source_world patch={.light_cache=&gw->light_cache,.light_regions=&gw->light_regions,
  .setting_world=gw->light_settings,.setting_query=&gw->light_query,.frame=r->frame_number};
 struct ssx3_renderer_process *rp=f->game.process->startup->renderer_process;
 float original[4],delta[4]={0};memcpy(original,p->motion.position_990,sizeof original);
 for(unsigned i=0;i<3;i++)delta[i]=o->center_radius[i]-p->motion.position[i];
 e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 if(!e)e=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));
 if(!e)e=ssx3_game_view_update(f->game.views->owned_views[0]);
 if(!e)e=ssx3_game_view_apply(f->game.views->owned_views[0],&rp->view);
 float matrix[16];if(!e){memcpy(matrix,r->first_transform,sizeof matrix);ssx3_native_matrix_multiply(matrix,r->camera_matrix);
  if(ssx3_native_box_visibility(o->box.minimum,o->box.maximum,matrix)==1)e=ENODATA;}
 unsigned bank=(unsigned)r->frame_number%2;int opened=0;
 if(!e){e=ssx3_native_gameplay_open_surface_effects(&f->game,owners->render);if(!e)opened=1;}
 for(unsigned pass=0;pass<4&&!e;pass++){
  struct ssx3_grid_class5_actor *a5=NULL;struct ssx3_grid_disabled_actor *a10=NULL;
  if(!(pass&1u)){e=ssx3_wscript_execute_object_lane1(&f->world_scripts,o);
   if(o->actor&&o->actor->source_class==10)a10=o->actor->disabled;if(!e&&!a10)e=EIO;
  }else {const struct ssx3_grid_class5_parameters params={{500.0f,1.0f,2400.0f,0.1f,0.1f,10.0f,0.0f},4,-1,0};
   e=ssx3_grid_class5_open(&a5,owners,o,&params);}
  struct ssx3_mesh_strip_drawable *strip=(pass&1u)?(a5?a5->strip:NULL):f->game.surface_effects->entries[0].strip.drawable;
  struct ssx3_mesh_strip_command *before=r->mesh_strip_cursor;size_t count=banks->bank[bank].used;
  size_t texture_readers=r->textures.entry[texture]->command_readers;
  struct ssx3_render_state *saved=r->current_draw_state;struct ssx3_render_state prior=*saved;
  if(!e){if(pass&1u)e=ssx3_grid_class5_draw(a5,r,&patch);else e=ssx3_surface_effect_manager_draw(f->game.surface_effects,r,&patch);}
  if(!e&&(r->current_draw_state!=saved||memcmp(saved,&prior,sizeof prior)||r->mesh_strip_cursor!=before+1||
      banks->bank[bank].used!=count+1||before->primary_group!=strip->group_id||before->index_owner!=strip->index_owner||
      r->textures.entry[texture]->command_readers<=texture_readers))e=EIO;
  /* The queued command keeps the actual strip alive through deferred release. */
  if(a5){int x=ssx3_grid_class5_close(&a5);if(!e)e=x;}
  if(a10){int x=ssx3_grid_disabled_actor_close(&a10);if(!e)e=x;}
  if(banks->bank[bank].used>count){ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
   ssx3_command_bank_execute_before(banks,r,64);
   if(!e&&(banks->cursor||ssx3_renderer_has_error(r)||!r->graphics->packet_count))e=EIO;
   if(!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank))e=EIO;}
 }
 if(o->actor){int x=ssx3_grid_actor_retire(o->actor);if(!e)e=x;}
 if(opened&&f->game.surface_effects){int x=ssx3_native_gameplay_close_surface_effects(&f->game);if(!e)e=x;}
 for(unsigned i=0;i<3;i++)delta[i]=original[i]-p->motion.position_990[i];delta[3]=0;
 int x=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=x;
 if(!x)x=ssx3_player_frame_pose(p,&f->reset);if(!e)e=x;
 if(!x)x=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));if(!e)e=x;
 if(!x)x=ssx3_game_view_update(f->game.views->owned_views[0]);if(!e)e=x;
 if(!x)x=ssx3_game_view_apply(f->game.views->owned_views[0],&rp->view);if(!e)e=x;
 if(!e)fprintf(stderr,"PLAYER_MATERIAL35 real_group27_LUN61_class10_class5_queued_retirement_reuse=2_each\n");
 return e;
}

static int player_active_draw_probe(struct player_speech_fixture *f,struct ssx3_player *p,struct ssx3_command_banks *banks)
{
 int camera32=getenv("SSX3_NATIVE_TEST_CAMERA32")!=NULL;
 int camera33=getenv("SSX3_NATIVE_TEST_CAMERA33")!=NULL;
 int audio46=getenv("SSX3_NATIVE_TEST_AUDIO46")!=NULL;
 const char *pulse23_value=getenv("SSX3_NATIVE_TEST_AUDIO46_PULSE23");
 int skip_material=(pulse23_value&&!strcmp(pulse23_value,"1"))||getenv("SSX3_NATIVE_TEST_HUD47_INPUT");
 int camera_component=camera32||camera33||audio46;
 int fence36=getenv("SSX3_NATIVE_TEST_FENCE36")!=NULL;
 double deadline=active_draw_time()+180.0;
 const char *stage="admission";int e=0,markers_bound=0,track_bound=0,sound_bound=0,occlusion_open=0;
 int category_released=0;
 int crowd2d_open=0,crowd2d_groups_open=0,crowd3d_open=0,effect_groups_open=0,effect_objects_open=0;int32_t effect_owned[2]={-1,-1};
 int map_bound=0,actors_open=0,section_requested=0,group3=0,group9=0,group25=0,group27=0,nearby_closed=0,pushed=0,camera_pushed=0,group33_loaded=0;
 unsigned char *initial_backing=f->game.process->ai_paths.backing;
 struct ssx3_gameplay_world *gw=&f->world;struct ssx3_native_grid_actor *grid=&gw->parent.grid;
 struct ssx3_grid_world *w=&grid->world;struct ssx3_renderer *r=f->reset.renderer;
 struct ssx3_renderer_process *rp=f->game.process->startup->renderer_process;
 struct ssx3_grid_actor_process *actors=NULL;
 uint32_t actor_id_before=f->game.process->actor_counters.next_id;
 uint32_t class17_before=f->game.process->actor_counters.class_count[17];
 struct ssx3_grid_class0_actor *actor=NULL;struct ssx3_grid_class15_actor *surface15=NULL;struct ssx3_grid_object *object=NULL;
 float original[4];memcpy(original,p->motion.position_990,sizeof original);
 if(!dynamic_audio||!dynamic_audio->scheduler||!w->world||!w->capacity||!r||!rp||!rp->renderer||
    &rp->renderer->renderer!=r||!f->game.views||!f->game.views->controllers[0]||!f->game.views->owned_views[0]||
    !f->script_owner||grid->descriptor.section_count<=8||grid->descriptor.group_count<=33||
    w->categories[8]||w->groups[33].entries||w->groups[3].entries||w->groups[9].entries||w->groups[25].entries||w->groups[27].entries)return EINVAL;
 int sky_open=0,course_open=0,course_changed=0;
 if(camera33&&(w->categories[6]||w->groups[22].entries||grid->sections.sections[6].state))return EBUSY;
 int32_t saved_course=f->game.process->game_mode.selection.course,saved_load_course=f->load_mode.course;
 int32_t focus_before=f->game.players->focus->current;
 const char *names[50];for(unsigned i=0;i<50;i++)names[i]=f->game.process->game_mode.map_catalog.track_section[i];
 if(w->script_markers){
  if(w->script_markers!=&f->script_owner->markers||w->script_identifiers!=&f->track_ids)e=EBUSY;
 }else e=ssx3_player_track_identifiers_construct(&f->track_ids,f->sound->process->services,&grid->descriptor,names);
 if(!e){e=ssx3_grid_world_bind_ai_paths(w,f->game.process,f->sound->process->services,&f->track_ids,f->game.players);if(!e)track_bound=1;}
 if(!e){e=ssx3_grid_world_bind_sound(w,f->sound->process);if(!e)sound_bound=1;}
 if(!e){if(w->course_progress&&w->course_progress!=&f->game.process->course_progress)e=EBUSY;
  else if(!w->course_progress&&!ssx3_grid_world_bind_course_progress(w,&f->game.process->course_progress))e=EIO;}
 if(!e&&!w->script_markers){
  if(!ssx3_grid_world_bind_script_markers(w,&f->script_owner->markers,&f->track_ids))e=EIO;else markers_bound=1;}
 if(!e){stage="actual Sky and Course owners";e=ssx3_native_gameplay_open_sky(&f->game);if(!e)sky_open=1;}
 if(!e){e=ssx3_native_gameplay_open_course(&f->game);if(!e)course_open=1;}
 if(!e){int native=0;if(!ssx3_game_services_mode_course(f->sound->process->services,camera33?14:0,&native))e=native?native:EIO;else {course_changed=1;if(camera33)f->load_mode.course=f->game.process->game_mode.selection.course;}}
 if(!e)e=ssx3_native_gameplay_begin_course_load(&f->game);
 if(!e){e=ssx3_native_gameplay_open_occlusion(&f->game);if(!e)occlusion_open=1;}
 int32_t tick=active_draw_tick();
 if(!e){stage="shared group3 request";e=ssx3_grid_scheduler_request(&grid->scheduler,3,1.0f,tick);if(!e)e=ssx3_grid_scheduler_pin(&grid->scheduler,3,1);if(!e)group3=1;}
 while(!e&&grid->scheduler.groups[3].state!=3){e=ssx3_gameplay_world_tick(gw,active_draw_tick(),0);if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;if(!e&&grid->scheduler.groups[3].state!=3)e=active_draw_pump(f);}
 /* Genuine group 9 supplies both 0xA5/0xA6 animated material images. */
 if(!e){stage="shared group9 request";tick=active_draw_tick();e=ssx3_grid_scheduler_request(&grid->scheduler,9,1.0f,tick);
  if(!e)e=ssx3_grid_scheduler_pin(&grid->scheduler,9,1);if(!e)group9=1;}
 while(!e&&grid->scheduler.groups[9].state!=3){e=ssx3_gameplay_world_tick(gw,active_draw_tick(),0);if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;if(!e&&grid->scheduler.groups[9].state!=3)e=active_draw_pump(f);}
 if(!e){stage="real initial course request and readiness";int ready=0;
  while(!e&&!ready){
   e=ssx3_native_gameplay_step_course_load(&f->game,&ready);
   if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;
   if(!e&&!ready)e=active_draw_pump(f);
  }
  /* The first actual E03E0 traversal after load readiness consumes its
   * completed nodes and commits the real selected sky. */
  if(!e)e=ssx3_course_requests_tick(&f->game.course->requests);
  if(!e&&(f->game.course->mapping.selection!=(camera33?14:0)||f->game.course->mapping.section_by_name[camera33?14:0]!=(camera33?6:8)||!w->stream_pacing||!w->stream_pacing->enabled||f->game.players->focus->current!=-1))e=EIO;
  if(!e)fprintf(stderr,"PLAYER_COURSE_LOAD_PASS real_kind0_E02C0_DFE60_E03E0_sections_sky_CAA10_stream_rate_initial_pacing_restore focus_was_selected=%d\n",focus_before>=0);
 }
 if(!e&&!camera33){stage="section8 request";e=ssx3_grid_sections_request(&grid->sections,8,1.0f);if(!e)section_requested=1;}
 while(!e&&!camera33&&grid->sections.sections[8].state!=5&&grid->sections.sections[8].state!=6){e=ssx3_gameplay_world_tick(gw,active_draw_tick(),0);if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;if(!e&&grid->sections.sections[8].state!=5)e=active_draw_pump(f);}
 if(!e&&!camera33){group33_loaded=1;struct ssx3_world_resource_collection *c=w->categories[8];
  if(!c||!c->slots[22]||!c->count[22]||!c->slots[22][0].unpublished||c->slots[22][0].references!=1||
     w->records_remaining!=1||w->groups[33].count!=6886||w->groups[33].pending)e=EIO;}
 if(!e&&!camera33){stage="real section activation";int active=0;e=ssx3_grid_sections_activate(&grid->sections,8,&active);if(!e&&!active)e=EIO;}
 if(!e&&camera33){if(!w->categories[6]||grid->scheduler.groups[22].state!=3||
    (grid->sections.sections[6].state!=5&&grid->sections.sections[6].state!=6))e=ENODATA;
  else group33_loaded=1;}
 if(!e){stage="real group25 request";tick=active_draw_tick();e=ssx3_grid_scheduler_request(&grid->scheduler,25,1.0f,tick);
  if(!e)e=ssx3_grid_scheduler_pin(&grid->scheduler,25,1);if(!e)group25=1;}
 while(!e&&grid->scheduler.groups[25].state!=3){e=ssx3_gameplay_world_tick(gw,active_draw_tick(),0);if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;if(!e&&grid->scheduler.groups[25].state!=3)e=active_draw_pump(f);}
 /* Object 0x1D308 has Source key 0x1B0800: its actual draw gate reads group 27. */
 if(!e){stage="real group27 request";tick=active_draw_tick();e=ssx3_grid_scheduler_request(&grid->scheduler,27,1.0f,tick);
  if(!e)e=ssx3_grid_scheduler_pin(&grid->scheduler,27,1);if(!e)group27=1;}
 while(!e&&grid->scheduler.groups[27].state!=3){e=ssx3_gameplay_world_tick(gw,active_draw_tick(),0);if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;if(!e&&grid->scheduler.groups[27].state!=3)e=active_draw_pump(f);}
 if(!e&&!fence36&&!camera_component){stage="ABC1 Avalanche using live group33 banks";
  const char *avalanche=ssx3_test_path("SSX3_NATIVE_TEST_AVALANCHE_DIR");
  if(avalanche&&*avalanche)e=player_avalanche_resource_probe(f,avalanche);
  else fprintf(stderr,"PLAYER_ACTIVE_DRAW Avalanche playback omitted; not accepted (SSX3_NATIVE_TEST_AVALANCHE_DIR unset)\n");
 }
 if(!e&&!fence36&&!camera_component){stage="authored Script relative frame marker and ground owners";
  e=player_fixture_script_relative_frames(f,player_fixture_human(f),f->live_priority,banks);}
 if(!e&&!camera_component){stage="actual actor and process";object=w->categories[8]->slots[3][0x45b].object;
  if(!object||object->key!=0x190800||!object->model)e=ENODATA;}
 if(!e){stage="WScript map binding";
  if(f->world_scripts.map_process&&f->world_scripts.map_process!=&gw->maps)e=EBUSY;
  else if(!f->world_scripts.map_process){e=ssx3_wscript_bind_map(&f->world_scripts,&gw->maps);if(!e)map_bound=1;}}
 if(!e&&!fence36&&!camera_component&&!f->sound->events.event_groups){stage="CrowdMan2d Sound groups";e=ssx3_sound_event_owner_open_groups(&f->sound->events,f->sound,f->sound->files,*f->live_priority,1,5,"CIRCUIT");if(f->sound->events.event_groups)crowd2d_groups_open=1;}
 if(!e&&!fence36&&!camera_component){stage="GameModule CrowdMan2d";e=ssx3_native_gameplay_open_crowd2d(&f->game);if(f->game.crowd2d)crowd2d_open=1;}
 if(!e&&!fence36&&!camera_component){stage="GameModule CrowdMan3d";e=ssx3_native_gameplay_open_crowd3d(&f->game);if(f->game.crowd3d)crowd3d_open=1;}
 if(!e){stage="GameModule effect groups";e=ssx3_native_gameplay_open_effect_groups(&f->game);if(f->game.effect_groups)effect_groups_open=1;}
 if(!e&&!f->game.dynamic_objects){stage="GameModule dynamic object pool";e=ssx3_native_gameplay_open_dynamic_objects(&f->game);if(f->game.dynamic_objects)effect_objects_open=1;}
 if(!e){stage="GameModule actor registry";e=ssx3_native_gameplay_open_actor_registry(&f->game);
  if(f->game.actor_registry)actors_open=1;
  if(!e)actors=&f->game.actor_registry->actors;
 }
 if(!e){stage="GameModule WScript actor binding";e=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);}
 const struct ssx3_grid_script_actor_services *owners=f->game.actor_registry?&f->game.actor_registry->services:NULL;
 if(camera_component){
  if(!e){stage=camera33?"camera33 interaction branches":"authored Script relative frame marker and ground owners";
   if(audio46){
    int present=0;e=ssx3_game_services_kind_access(f->sound->process->services,13,&present);
    if(!e&&!present)e=ENODATA;
    if(!e)e=ssx3_rider_award_career_initialize(f->game.process,f->sound->process->services);
    if(!e)e=audio46_speech_program(f,player_fixture_human(f),banks,29,f->game.process->game_mode.selection.course);
   }else if(camera33){
    int course=-1;for(int i=0;i<22;i++){int section=-1;
     int mapped=ssx3_player_effect_course_section_for(&f->game.course->mapping,i,&section);
     if(!mapped&&section==6){course=i;break;}
    }
    if(course<0)e=ENODATA;else e=camera33_probe(f,player_fixture_human(f),f->live_priority,banks,course);
   }else e=player_fixture_script_relative_frames(f,player_fixture_human(f),f->live_priority,banks);
  }
  goto active_draw_common_cleanup;
 }
 if(!e&&!fence36&&!camera_component){stage="class17 construct";e=ssx3_grid_class17_open(&actor,owners,object,0,1);
  if(!e&&(f->game.process->actor_counters.next_id!=actor_id_before+1u||
    f->game.process->actor_counters.class_count[17]!=class17_before+1u))e=EIO;
 }
 if(!e&&!fence36&&!camera_component){stage="actor bucket flush";e=ssx3_game_effect_bucket_merge(&f->game.process->effect_buckets,1);}
 if(!e&&!fence36&&!camera_component){stage="shared registry real actor borrow";
  if(!actor||!actor->actor.process||ssx3_game_effect_buckets_close(&f->game.process->effect_buckets)!=EBUSY||
     !f->game.process->effect_buckets.opened||actor->actor.process!=actors)e=EIO;
  else fprintf(stderr,"PLAYER_SHARED_REGISTRY real_actor_borrow_retained=1\n");
 }
 if(!e&&!fence36&&!camera_component){stage="actor frame";e=ssx3_grid_actor_process_update(actors,1,w,&gw->spatial,NULL,gw->render,0.0f);}
 if(!e){stage="actual Player and camera";float delta[4]={0};for(unsigned i=0;i<3;i++)delta[i]=object->center_radius[i]-p->motion.position[i];
  e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
  if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);}
 if(!e){struct ssx3_camera_state *camera=r->camera;if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3)e=EBUSY;
  else {memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;camera_pushed=1;
   if(!ssx3_renderer_view_stack_push(r,&rp->view))e=EBUSY;else pushed=1;}}
 if(!e)e=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));
 if(!e)e=ssx3_game_view_update(f->game.views->owned_views[0]);
 if(!e)e=ssx3_game_view_apply(f->game.views->owned_views[0],&rp->view);
 if(!e)e=ssx3_grid_occlusion_view_selected(f->game.occlusion,r,f->game.views->owned_views[0]);
 if(!e&&!fence36&&!camera_component){stage="material35 active authored and class5 draw";e=active_draw_material35(f,p,owners,banks);}
 if(!e&&fence36){stage="Fence36 declared constructor, restore and draw";e=active_draw_fence36(f,p,owners,banks);}
 if(fence36)goto active_draw_common_cleanup;
 if(!e){stage="effect groups real component";
  struct ssx3_patch_source_world patch={.light_cache=&gw->light_cache,.light_regions=&gw->light_regions,
   .setting_world=gw->light_settings,.setting_query=&gw->light_query,.frame=r->frame_number};
  struct ssx3_game_effect_draw_context draw={.gameplay=&f->game,.renderer=r,.banks=banks,.view=&rp->view,.world=&patch};
  e=player_effect_groups_probe(f,object,r,banks,&draw,effect_owned);

 }
 if(!e){stage="empty Splash real view draw";struct ssx3_game_splash_manager *splash=f->game.splash.splash[0];
  if(!splash||splash->first_count||splash->second_count||!ssx3_splash_draw_globals.enabled||
     !ssx3_splash_draw_globals.draw_enabled||ssx3_splash_draw_globals.script_reset||
     (uint32_t)splash->view_index!=f->game.views->current_view)e=ENODATA;
  if(!e){struct ssx3_camera_state *camera=r->camera;struct ssx3_render_state *state=r->current_draw_state;
   size_t view_index=rp->view.current;struct ssx3_patch_command *cursor=r->patch_cursor;
   float camera_matrix[16],first_transform[16];memcpy(camera_matrix,r->camera_matrix,sizeof camera_matrix);
   memcpy(first_transform,r->first_transform,sizeof first_transform);
   e=ssx3_game_splash_draw(splash,&f->game,r,&rp->view);
   if(!e&&(r->camera!=camera||r->current_draw_state!=state||rp->view.current!=view_index||r->patch_cursor!=cursor||
      memcmp(camera_matrix,r->camera_matrix,sizeof camera_matrix)||memcmp(first_transform,r->first_transform,sizeof first_transform)))e=EIO;
   if(!e)fprintf(stderr,"PLAYER_SPLASH real_view_empty_record_scope_restored=1\n");
  }
 }
 if(!e){stage="Splash real particle assets and component frame";
  struct ssx3_game_splash_manager *splash=f->game.splash.splash[0];
  int32_t owned[2]={-1,-1};int drew=0;
  if(!r->effect_assets)e=ENODATA;
  if(!e&&(r->effect_assets->selectors[66]<0||r->effect_assets->selectors[67]<0)){
   stage="Splash authentic effects.xsh image load";e=active_draw_splash_images(f,r,owned);
  }
  if(!e&&(r->effect_assets->selectors[66]<0||r->effect_assets->selectors[67]<0))e=ENODATA;
  /* Explicit component input to the real 14E800 producer; frame advancement
   * uses the Source component body, its actual view and shared RNG owners. */
  int32_t splash_tick=active_draw_tick();unsigned frame=0;
  while(frame<240&&!e&&!drew){
   e=active_draw_pump(f);if(e)break;
   if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
   int32_t next_tick=active_draw_tick();if(next_tick==splash_tick)continue;
   splash_tick=next_tick;++frame;
   ssx3_game_splash_add_emission(splash,120.0f);
   e=ssx3_game_splash_frame_spray(splash,&f->game,gw->render);
   if(!e&&splash->first_count>0&&splash->second_count>0){
    stage="Splash actual spray and wave draw";
    unsigned bank=(unsigned)r->frame_number%2;size_t before=banks->bank[bank].used;
    e=ssx3_game_splash_draw(splash,&f->game,r,&rp->view);
    size_t produced=banks->bank[bank].used-before;
    if(!e&&produced!=(size_t)(splash->first_count+splash->second_count))e=EIO;
    ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
    int had_cursor=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
    if(!e&&(!had_cursor||banks->cursor||!r->graphics->packet_count))e=EIO;
    if(e)fprintf(stderr,"PLAYER_SPLASH execute error=%d selected=%u bank=%u cursor_started=%d cursor_remains=%d packets=%u native=%d\n",
     e,banks->selected,bank,had_cursor,banks->cursor!=NULL,r->graphics->packet_count,r->native_error);
    if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank)){
     fprintf(stderr,"PLAYER_SPLASH retained command/texture owner\n");_Exit(1);
    }
    if(!e)drew=1;
   }
  }
  if(!e&&!drew)e=ENODATA;
  if(!e){stage="Splash natural record retirement";double drain_deadline=active_draw_time()+30.0;
   while(!e&&(splash->first_count||splash->second_count)){
    e=active_draw_pump(f);if(e)break;
    if(active_draw_time()>drain_deadline||active_draw_time()>deadline){e=ETIMEDOUT;break;}
    int32_t next_tick=active_draw_tick();if(next_tick==splash_tick)continue;
    splash_tick=next_tick;e=ssx3_game_splash_frame_spray(splash,&f->game,gw->render);
   }
  }
  if(e)ssx3_game_splash_reset(splash); /* genuine Source failure cleanup */
  for(unsigned i=0;i<2;i++)if(owned[i]>=0){
   if(r->effect_assets->selectors[66+i]!=owned[i]||!ssx3_renderer_texture_remove(r,(unsigned)owned[i])){
    fprintf(stderr,"PLAYER_SPLASH retained texture owner index=%u\n",66+i);_Exit(1);
   }
   r->effect_assets->selectors[66+i]=-1;
  }
  if(!e)fprintf(stderr,"PLAYER_SPLASH real_view_spray_wave_frame_draw_retire=1\n");
 }
 if(!e){stage="Transition real view plain shapes";
  struct ssx3_transition_manager *m=f->game.transition[0];
  if(!m||m->active||m->capture_selector!=-1||m->renderer!=r)e=ENODATA;
  const float color[4]={1,1,1,1};
  for(unsigned kind=0;kind<3&&!e;kind++){
   struct ssx3_transition_shape *shape=NULL;
   if(kind==0)shape=ssx3_transition_shape_solid(&f->game.process->transition_shapes,color);
   else if(kind==1)shape=ssx3_transition_shape_linear(&f->game.process->transition_shapes,color,1,-1);
   else shape=ssx3_transition_shape_radial(&f->game.process->transition_shapes,color,&gw->render->random);
   if(!shape){e=ENOMEM;break;}
   e=ssx3_transition_manager_start_plain(m,1,shape,NULL,1.0f,0.0f,1.0f,NULL);
   if(e){(void)ssx3_transition_shape_release(&f->game.process->transition_shapes,&shape);break;}
   int32_t previous=active_draw_tick();
   while(!e&&previous==active_draw_tick()){
    e=active_draw_pump(f);if(!e&&active_draw_time()>deadline)e=ETIMEDOUT;
   }
   if(!e)e=ssx3_transition_manager_update_plain(m,f->game.process);
   if(!e){unsigned bank=(unsigned)r->frame_number%2;size_t before=banks->bank[bank].used;
    struct ssx3_camera_state *camera=r->camera;struct ssx3_render_state *state=r->current_draw_state;
    size_t view_index=rp->view.current;
    e=ssx3_transition_manager_draw(m,&f->game,banks,&rp->view);
    size_t expected=kind==2?4u:1u;
    if(!e&&(banks->bank[bank].used-before!=expected||r->camera!=camera||r->current_draw_state!=state||rp->view.current!=view_index))e=EIO;
    ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
    int had_cursor=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
    if(!e&&(!had_cursor||banks->cursor||!r->graphics->packet_count))e=EIO;
    if(e)fprintf(stderr,"PLAYER_TRANSITION shape=%u execute error=%d selected=%u bank=%u cursor_started=%d cursor_remains=%d packets=%u native=%d\n",
     kind,e,banks->selected,bank,had_cursor,banks->cursor!=NULL,r->graphics->packet_count,r->native_error);
    if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank)){
     fprintf(stderr,"PLAYER_TRANSITION retained command owner\n");_Exit(1);
    }
   }
   int close_error=ssx3_transition_manager_reset(m);if(!e)e=close_error;
  }
  if(!e)fprintf(stderr,"PLAYER_TRANSITION real_view_solid_linear_radial_draw_retire=1\n");
 }
 if(!e){stage="Transition capture missing initial backing";
  struct ssx3_transition_manager *m=f->game.transition[0];const float color[4]={1,1,1,1};
  struct ssx3_transition_shape_pool *pool=&f->game.process->transition_shapes;
  if(!m||m->active||m->capture_selector!=-1||!r->capture_source)e=ENODATA;
  struct ssx3_transition_shape *shape=NULL;
  if(!e){shape=ssx3_transition_shape_solid(pool,color);if(!shape)e=ENOMEM;}
  if(!e){int declined=ssx3_transition_manager_start_capture(m,1,shape,NULL,0.01f,0,1,NULL);
   if(declined!=ENOTSUP||m->active||m->capture_selector!=-1||m->capture_pending_draw)e=EIO;
  }
  if(shape){int retired=ssx3_transition_shape_release(pool,&shape);if(!e)e=retired;}
  if(!e)fprintf(stderr,"PLAYER_TRANSITION capture_unaccepted_missing_initial_backing=1\n");
 }
 if(!e){stage="actual active actor bucket draw";struct ssx3_patch_source_world patch={.light_cache=&gw->light_cache,.light_regions=&gw->light_regions,
   .setting_world=gw->light_settings,.setting_query=&gw->light_query,.frame=r->frame_number};
  float projection[16];memcpy(projection,r->first_transform,sizeof projection);
  ssx3_native_matrix_multiply(projection,r->camera_matrix);
  int visible=ssx3_native_box_visibility(object->box.minimum,object->box.maximum,projection),blocked=0;
  if(visible==1||!(object->draw.lighting_subject.flags&4u)||actor->source_suppress_draw)e=EIO;
  if(!e)e=ssx3_grid_occlusion_test(f->game.occlusion,object->center_radius,&blocked);
  if(!e&&!blocked)e=EIO;
  struct ssx3_game_effect_draw_context draw={.gameplay=&f->game,.renderer=r,.banks=banks,.view=&rp->view,.world=&patch};
  unsigned effect_bank=(unsigned)r->frame_number%2;size_t effect_before=banks->bank[effect_bank].used;
  struct ssx3_patch_command *before=r->patch_cursor;if(!e)e=ssx3_native_gameplay_draw_effect_components(&f->game,&draw);
  if(!e&&banks->bank[effect_bank].used!=effect_before+1)e=EIO;
  if(banks->bank[effect_bank].used>effect_before){ssx3_command_bank_select(banks,effect_bank);ssx3_command_bank_sort(r,banks);
   int submitted=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
   if(!e&&(!submitted||banks->cursor||!r->graphics->packet_count))e=EIO;
   if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,effect_bank))e=EIO;
  }
  int emitted=r->patch_cursor!=before;
  if(!e&&emitted)e=EIO;
  if(e)fprintf(stderr,"PLAYER_ACTIVE_DRAW detail error=%d emitted=%d flags=%08x section=%d group=%d visible=%d blocked=%d candidates=%zu selected=%zu\n",
   e,emitted,object->draw.lighting_subject.flags,grid->sections.sections[8].state,
   grid->scheduler.groups[25].state,visible,blocked,f->game.occlusion->candidate_count,f->game.occlusion->selected_count);
  if(!e)fprintf(stderr,"PLAYER_ACTIVE_DRAW shared_six_buckets_class17_visible_occluded_no_submission=1\n");
 }
 if(!e){stage="GameModule per-view transition pass";
  if(!f->game.actor_registry||!gw->actor_registry_borrowers||!f->game.players->actor_registry_borrowers||
    ssx3_player_manager_close(f->game.players)!=EBUSY||ssx3_native_gameplay_close_players(&f->game)!=EBUSY)e=EIO;
  struct ssx3_camera_state *camera=r->camera;struct ssx3_render_state *state=r->current_draw_state;
  size_t view_index=rp->view.current;float projection[16],matrix[16];
  memcpy(projection,r->first_transform,sizeof projection);memcpy(matrix,r->camera_matrix,sizeof matrix);
  struct ssx3_render_state expected=*state;
  int32_t selector_index=r->effect_assets?r->effect_assets->particle_selector_index:-1;
  if(selector_index<0||selector_index>=SSX3_EFFECT_ASSET_COUNT)e=ENODATA;
  if(!e){uint16_t texture=(uint16_t)r->effect_assets->selectors[selector_index];memcpy(&expected.texture_id[1],&texture,2);
   expected.raster=(expected.raster&0xfffff3ffu)|0x380u;expected.flags|=0xcu;
   expected.raster=(expected.raster&0xffe7ffffu)|0x40000u;expected.raster|=0x18000u;
   expected.raster=(expected.raster&0xffff86ffu)|0x680u;expected.sort_mode=(expected.sort_mode&0x03ffffffu)|0x10000000u;}
  int camera_scope=0,view_scope=0,state_scope=0;
  if(!e&&(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3||!ssx3_renderer_state_scope_available(r)))e=EBUSY;
  if(!e){memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;camera_scope=1;
   if(!ssx3_renderer_view_stack_push(r,&rp->view))e=EBUSY;else view_scope=1;}
  if(!e){state[1]=state[0];r->current_draw_state=state+1;state_scope=1;
   e=ssx3_native_gameplay_draw_transition_views(&f->game);}
  if(!e&&(f->game.views->current_view+1!=f->game.views->active_count||
    memcmp(&expected,r->current_draw_state,sizeof expected)))e=EIO;
  if(state_scope)r->current_draw_state=state;
  if(view_scope&&!ssx3_renderer_view_stack_pop(r,&rp->view)&&!e)e=EIO;
  if(camera_scope)ssx3_renderer_pop_camera(r);
  if(!e&&(r->camera!=camera||r->current_draw_state!=state||rp->view.current!=view_index||
    memcmp(projection,r->first_transform,sizeof projection)||memcmp(matrix,r->camera_matrix,sizeof matrix)))e=EIO;
  if(!e)fprintf(stderr,"PLAYER_MODULE_REGISTRY real_owner_counter_and_transition_views=1\n");
 }
 if(!e){stage="class15 active section draw";
  e=ssx3_grid_class0_close(&actor);
  struct ssx3_grid_class15_parameters params={.target=-1,.step={0.125f,-0.25f}};
  if(!e)e=ssx3_grid_class15_open(&surface15,owners,object,&params);
  if(!e)e=ssx3_grid_actor_process_flush(actors,1);
  if(!e)e=ssx3_grid_actor_process_update(actors,1,w,&gw->spatial,NULL,gw->render,0.0f);
  if(!e){struct ssx3_patch_source_world patch={.light_cache=&gw->light_cache,.light_regions=&gw->light_regions,
    .setting_world=gw->light_settings,.setting_query=&gw->light_query,.frame=r->frame_number};
   struct ssx3_patch_command *before=r->patch_cursor;e=ssx3_grid_actor_process_draw(actors,1,r,&patch);
   if(!e&&(r->patch_cursor==before||before->uv_offset[0]!=surface15->angle[0]||before->uv_offset[1]!=surface15->angle[1]))e=EIO;
   if(!e){unsigned bank=(unsigned)r->frame_number%2;ssx3_command_bank_select(banks,bank);
    ssx3_command_bank_sort(r,banks);int had_cursor=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
    if(!had_cursor||banks->cursor||!r->graphics->packet_count)e=EIO;
    if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank))e=EIO;}}
  if(!e){e=ssx3_grid_class15_close(&surface15);if(!e)fprintf(stderr,"PLAYER_CLASS15 active_section_uv_draw_retire=1\n");}
 }
 if(!e){stage="class22 positive active section draw";e=player_fade_positive_probe(f,object,r,banks);}
 if(!e){stage="real occlusion candidate";struct ssx3_grid_object *sample=w->categories[8]->slots[3][0x2cc].object;
  if(!sample)e=ENODATA;else {float delta[4]={0};for(unsigned i=0;i<3;i++)delta[i]=sample->center_radius[i]-p->motion.position[i];
   e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
   if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
   if(!e)e=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));
   if(!e)e=ssx3_game_view_update(f->game.views->owned_views[0]);if(!e)e=ssx3_game_view_apply(f->game.views->owned_views[0],&rp->view);
   if(!e)e=ssx3_grid_occlusion_view_selected(f->game.occlusion,r,f->game.views->owned_views[0]);
   if(!e&&(!f->game.occlusion->candidate_count||!f->game.occlusion->selected_count))e=EIO;
   if(!e){stage="actual blocked object";struct ssx3_grid_object *hidden=w->categories[8]->slots[3][0xa4a].object;int blocked=0;
    if(!hidden||!hidden->model)e=ENODATA;
    if(!e)e=ssx3_grid_occlusion_test(f->game.occlusion,hidden->center_radius,&blocked);
    if(!e&&!blocked)e=EIO;
    float projection[16];if(!e){memcpy(projection,r->first_transform,sizeof projection);ssx3_native_matrix_multiply(projection,r->camera_matrix);
     if(ssx3_native_box_visibility(hidden->box.minimum,hidden->box.maximum,projection)==1)e=EIO;}
    if(!e&&actor){int x=ssx3_grid_class0_close(&actor);if(x)e=x;}
    if(!e)e=ssx3_grid_class17_open(&actor,owners,hidden,0,1);
    if(!e)e=ssx3_grid_actor_process_flush(actors,1);
    if(!e)e=ssx3_grid_actor_process_update(actors,1,w,&gw->spatial,NULL,gw->render,0.0f);
    if(!e){struct ssx3_patch_source_world patch={.light_cache=&gw->light_cache,.light_regions=&gw->light_regions,
       .setting_world=gw->light_settings,.setting_query=&gw->light_query,.frame=r->frame_number};
     struct ssx3_patch_command *before=r->patch_cursor;e=ssx3_grid_actor_process_draw(actors,1,r,&patch);
     if(!e&&r->patch_cursor!=before)e=EIO;}
    if(!e)fprintf(stderr,"PLAYER_OCCLUSION real_view_blocked_A4A08_actor_suppressed=1\n");
   }}}
 if(!e){stage="CrowdMan2d real component";
  struct ssx3_patch_source_world patch={.light_cache=&gw->light_cache,.light_regions=&gw->light_regions,
   .setting_world=gw->light_settings,.setting_query=&gw->light_query,.frame=r->frame_number};
  struct ssx3_game_effect_draw_context draw={.gameplay=&f->game,.renderer=r,.banks=banks,.view=&rp->view,.world=&patch};
  e=player_crowd2d_probe(f,r,banks,&draw);
  if(!e){stage="CrowdMan3d real component";e=player_crowd3d_probe(f,object,r,banks,&draw);}
  if(!e){stage="CrowdMan3d original animated group33 object";
   struct ssx3_grid_object *animated=w->categories[8]&&w->categories[8]->slots[3]&&w->categories[8]->count[3]>0x1d3?w->categories[8]->slots[3][0x1d3].object:NULL;
   if(!animated||animated->draw.lighting_subject.handle!=0x1d308||animated->key!=0x1b0800||!animated->model||animated->model->source_key!=0x9008)e=ENODATA;
   else if(player_crowd3d_find_animated(f,animated)!=animated)e=ENODATA;
   else e=player_crowd3d_probe(f,animated,r,banks,&draw);
  }
  if(!e&&!skip_material){stage="CrowdMan2d shared model material";e=player_crowd2d_material_probe(f,object,r,banks,&draw);}
 }
active_draw_common_cleanup:
 if(sky_open){int x=ssx3_native_gameplay_close_sky(&f->game);if(!e)e=x;sky_open=0;}
 if(pushed&&!ssx3_renderer_view_stack_pop(r,&rp->view)&&!e)e=EIO;if(camera_pushed)ssx3_renderer_pop_camera(r);
 if(p->nearby.scene){ssx3_player_nearby_close(&p->nearby);nearby_closed=1;}
 if(surface15){int x=ssx3_grid_class15_close(&surface15);if(x){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained class15=%d\n",x);_Exit(1);}}
 if(actor){int x=ssx3_grid_class0_close(&actor);if(x){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained actor=%d\n",x);_Exit(1);}}
 if(actors_open&&effect_groups_open&&!fence36&&!camera_component){int x;
  if(!e){stage="section release and complete category retirement";x=player_category_retirement_probe(f,object,&category_released);}
  else x=ssx3_native_gameplay_retire_effect_actor_category(&f->game,8);
  if(!e)e=x;
  if(!e){stage="real hidden path writer and restore";e=player_hidden_path_restore_probe(f);}
  if(!e){unsigned bank=(unsigned)r->frame_number%2;size_t before=banks->bank[bank].used;
   x=ssx3_native_gameplay_draw_effect_groups(&f->game,r);if(x||banks->bank[bank].used!=before)e=x?x:EIO;}}

 if(actors_open&&!fence36&&!camera_component){
  struct ssx3_grid_path *hidden=NULL;
  if(f->game.process->hidden_paths)for(unsigned i=0;i<128;i++)if(f->game.process->hidden_paths->entries[i].path){hidden=f->game.process->hidden_paths->entries[i].path;break;}
  int x=ssx3_native_gameplay_close_actor_registry(&f->game);if(x){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained actor process=%d\n",x);_Exit(1);}
  if(!e&&(f->game.process->hidden_paths||(hidden&&(!hidden->nodes->registered||!category_probe_contains(w->spatial_owner,&hidden->nodes->spatial)))))e=EIO;
  if(!e&&hidden)fprintf(stderr,"PLAYER_PATH_REGISTRY_RETIRE_PASS real_class18_destructor_restored_path_detached_singleton\n");
  if(!e&&f->game.process->actor_counters.class_count[17]!=class17_before)e=EIO;
 }
 /* Retire the actual two command banks through normal renderer frames before
  * destroying image owners. Camera components can leave a real prior-bank tail;
  * an occupied bank is not a completed GPU retirement. */
 if(crowd2d_open)for(unsigned i=0;i<2&&(banks->bank[0].used||banks->bank[1].used);i++){
  if(!e)stage="CrowdMan2d prior command bank frame";
  ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r)){if(!e)e=r->native_error?r->native_error:EIO;break;}
 }
 if(crowd2d_open){
  int32_t images[16];for(unsigned i=0;i<16;i++)images[i]=f->game.crowd2d->animation.texture[i];
  struct ssx3_patch_binding *material=&r->owner->crowd2d_material.binding;int installed=0;
  if(object&&object->model)for(size_t i=0;i<object->model->binding_count;i++)if(object->model->bindings[i]==material)installed=1;
  /* Queue actual UI work after the World view scope has retired. */
  unsigned unrelated_bank=(unsigned)r->frame_number%2;size_t unrelated_used=banks->bank[unrelated_bank].used;
  if(!e){stage="CrowdMan2d unrelated UI record admission";
   const float lower[2]={0,0},upper[2]={1,1},color[4]={1,1,1,1};
   struct ssx3_render_state saved=*r->current_draw_state;
   for(unsigned i=0;i<4;i++)r->current_draw_state->texture_id[i]=-1;
   ssx3_native_produce_screen_rectangle(r,banks,lower,upper,color,0.0f);*r->current_draw_state=saved;
   if(ssx3_renderer_has_error(r)||banks->bank[unrelated_bank].used<=unrelated_used)e=EIO;
  }
  int x=ssx3_native_gameplay_close_crowd2d(&f->game);if(x){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained crowd2d=%d\n",x);_Exit(1);}
  if(!e)stage="CrowdMan2d material retirement";
  if(!e&&((!skip_material&&!installed)||(skip_material&&(installed||r->owner->crowd2d_model_borrowers))||r->owner->crowd2d_material_active))e=EIO;
  if(banks->bank[unrelated_bank].used>unrelated_used){ssx3_command_bank_select(banks,unrelated_bank);ssx3_command_bank_sort(r,banks);
   if(!e)stage="CrowdMan2d unrelated UI execution and reset";
   int submitted=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
   if(!submitted||banks->cursor||ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,unrelated_bank))e=EIO;}
  if(!e)stage="CrowdMan2d removed images and retained shared material";
  for(unsigned i=0;!e&&i<16;i++)if(images[i]<0||ssx3_renderer_texture_image(&r->textures,(unsigned)images[i]))e=EIO;
  if(!e&&!skip_material){int unchanged=0;for(size_t i=0;i<object->model->binding_count;i++)if(object->model->bindings[i]==material)unchanged=1;
   if(!unchanged)e=EIO;}
  if(!e){stage="CrowdMan2d same global material reentry";e=ssx3_native_gameplay_open_crowd2d(&f->game);
   if(!e&&(!r->owner->crowd2d_material_active||material!=&r->owner->crowd2d_material.binding||
      material->texture[0]!=f->game.crowd2d->animation.texture[0]||material->texture[1]!=-1||material->flags!=0x20000u))e=EIO;
   if(f->game.crowd2d){for(unsigned i=0;i<16;i++)images[i]=f->game.crowd2d->animation.texture[i];
    x=ssx3_native_gameplay_close_crowd2d(&f->game);if(x){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained crowd2d reentry=%d\n",x);_Exit(1);}}
   for(unsigned i=0;!e&&i<16;i++)if(images[i]<0||ssx3_renderer_texture_image(&r->textures,(unsigned)images[i]))e=EIO;
   if(!e)fprintf(stderr,"PLAYER_CROWD2D_RETIRE_PASS images_removed_shared_material_still_alive_no_model_slot_restore_reopen_same_global\n");}
 }
 if(crowd2d_groups_open){int consumed=0,x=ssx3_sound_event_owner_close_groups(&f->sound->events,&consumed);if(x||!consumed){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained crowd2d Sound=%d\n",x);_Exit(1);}}
 if(crowd3d_open){int x=ssx3_native_gameplay_close_crowd3d(&f->game);if(x){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained crowd3d=%d\n",x);_Exit(1);}}
 /* End the earlier probes' effect/dynamic model loans before the transition.
  * Fence36 retains its actual registry and services until section retirement;
  * the common final cleanup releases these parents afterward. */
 if(effect_groups_open&&!fence36&&!camera_component){int x=ssx3_native_gameplay_close_effect_groups(&f->game);if(x){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained old effect groups=%d\n",x);_Exit(1);}effect_groups_open=0;}
 if(effect_objects_open&&!fence36&&!camera_component){int x=ssx3_native_gameplay_close_dynamic_objects(&f->game);if(x){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained old dynamic pool=%d\n",x);_Exit(1);}effect_objects_open=0;}
 /* All section 8 raw references and GPU material users are finished. Restore
  * the actual callback owners needed by the pending Course transition. */
 if(!e&&course_open&&category_released){
  /* The startup component imported only genuine marker/header records into
   * group2. Retire that partial owner before the real A section requests the
   * full same group; the process AIPaths owns its independent retained copy. */
  stage="retire imported group2 before real section scheduling";
  if(w->groups[2].entries&&!ssx3_grid_world_retire_group(w,2))e=EBUSY;
  if(!e)stage="reopen transition callback owners";
  if(!e)e=ssx3_native_gameplay_open_effect_groups(&f->game);if(f->game.effect_groups)effect_groups_open=1;
  if(!e)e=ssx3_native_gameplay_open_dynamic_objects(&f->game);if(f->game.dynamic_objects)effect_objects_open=1;
  if(!e)e=ssx3_native_gameplay_open_sky(&f->game);if(!e)sky_open=1;
  if(!e)e=ssx3_native_gameplay_open_actor_registry(&f->game);
  if(!e)e=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);
  if(!e){stage=getenv("SSX3_NATIVE_TEST_HUD47_MULTI")?"actual two-Human Course phase continuation":"actual course phase nonzero Computer reconstruction";e=player_course_computer_phase_probe(f,banks);}
 }
 if(sky_open){int x=ssx3_native_gameplay_close_sky(&f->game);if(!e)e=x;sky_open=0;}
 if(course_open){int x=ssx3_native_gameplay_close_course(&f->game);if(!e)e=x;course_open=0;}
 if(course_changed&&!getenv("SSX3_NATIVE_TEST_HUD47_RIVAL")){int native=0;
  if(!ssx3_game_services_mode_course(f->sound->process->services,saved_course,&native)&&!e)e=native?native:EIO;
  if(!ssx3_game_services_restore_active_selection_snapshot(f->sound->process->services,&native)&&!e)e=native?native:EIO;
  if(camera33)f->load_mode.course=saved_load_course;
 }
 int original_error=e;e=0;const char *cleanup_site="section release";
 if(original_error)fprintf(stderr,"PLAYER_ACTIVE_DRAW_PRIMARY stage=%s error=%d render_error=%d bank0=%zu bank1=%zu section8=%u group33=%u course=%d released=%d world_error=%d\n",
  stage,original_error,r->native_error,banks->bank[0].used,banks->bank[1].used,grid->sections.sections[8].state,grid->scheduler.groups[33].state,course_open,category_released,w->stream_error);
 if(camera33&&original_error)fprintf(stderr,"CAMERA33_COURSE_STOP error=%d stage=%s section6=%u group22=%u stream_error=%d kind=%u selector=0x%08x size=%zu pool2_available=%zu\n",
  original_error,stage,grid->sections.sections[6].state,grid->scheduler.groups[22].state,w->stream_error,
  (unsigned)w->record_kind,w->record_selector,w->record_size,grid->capacity.pools[2].available);
 if(original_error&&!f->game.actor_registry&&f->world_scripts.map_process){
  cleanup_site="reopen section retirement effect groups";
  if(!f->game.effect_groups){e=ssx3_native_gameplay_open_effect_groups(&f->game);if(f->game.effect_groups)effect_groups_open=1;}
  if(!e&&!f->game.dynamic_objects){cleanup_site="reopen section retirement dynamic objects";
   e=ssx3_native_gameplay_open_dynamic_objects(&f->game);if(f->game.dynamic_objects)effect_objects_open=1;}
  if(!e){cleanup_site="reopen section retirement actor registry";e=ssx3_native_gameplay_open_actor_registry(&f->game);}
  if(!e){cleanup_site="rebind section retirement WScript";e=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);}
 }
 if(!e&&camera33&&grid->sections.sections[6].state==1){int accepted=0;
  e=ssx3_grid_sections_release(&grid->sections,6,&accepted);if(!e&&!accepted)e=EBUSY;
 }
 if(camera33&&grid->sections.sections[6].state==2){double deadline33=active_draw_time()+60.0;
  while(!e&&grid->sections.sections[6].state==2){
   if(w->stream_error){e=w->stream_error;break;}
   e=ssx3_gameplay_world_tick(gw,active_draw_tick(),0);
   if(!e&&w->stream_error)e=w->stream_error;
   if(!e)e=active_draw_pump(f);
   if(!e&&active_draw_time()>deadline33)e=ETIMEDOUT;
  }
 }
 if(e){fprintf(stderr,"CAMERA33_COURSE_RETAINED error=%d first=%d section6=%u group22=%u stream_error=%d kind=%u selector=0x%08x size=%zu pool2_available=%zu\n",
  e,original_error,grid->sections.sections[6].state,grid->scheduler.groups[22].state,w->stream_error,
  (unsigned)w->record_kind,w->record_selector,w->record_size,grid->capacity.pools[2].available);_Exit(1);}
 /* DF610 itself does not unload sections. This component's World-retirement
  * boundary releases all complete sections created by the real course request,
  * including TRANSP, connectors and sky, before removing shared process loans. */
 for(size_t i=0;!e&&i<grid->descriptor.section_count;i++)if(grid->sections.sections[i].state==5||grid->sections.sections[i].state==6){
  int accepted=0;e=ssx3_native_gameplay_release_section(&f->game,(uint32_t)i,&accepted);if(!e&&!accepted)e=EBUSY;
  if(e)fprintf(stderr,"PLAYER_ACTIVE_DRAW_RELEASE section=%zu error=%d accepted=%d state=%u original_error=%d original_stage=%s\n",i,e,accepted,grid->sections.sections[i].state,original_error,stage);
  if(!e&&i==8)category_released=1;
 }

 /* A real section in state2 cannot be released. Continue its actual queued
  * stream to state5 when its owner has no latched native failure. */
 double cleanup_deadline=active_draw_time()+60.0;
 while(section_requested&&grid->sections.sections[8].state==2&&!e){
  if(w->stream_error){e=w->stream_error;break;}
  e=ssx3_gameplay_world_tick(gw,active_draw_tick(),0);
  if(!e&&active_draw_time()>cleanup_deadline)e=ETIMEDOUT;
  if(!e&&grid->sections.sections[8].state==2)e=active_draw_pump(f);
 }
 if(section_requested&&grid->sections.sections[8].state==5)group33_loaded=1;
 if(section_requested&&!category_released){cleanup_site="section8 fallback release";int accepted=0,x=ssx3_native_gameplay_release_section(&f->game,8,&accepted);if(!e)e=x;if(!e&&!accepted)e=EBUSY;}
 if(group27){if(!e)cleanup_site="unpin group27";int x=ssx3_grid_scheduler_unpin(&grid->scheduler,27,active_draw_tick());if(!e)e=x;}
 if(group9){if(!e)cleanup_site="unpin group9";int x=ssx3_grid_scheduler_unpin(&grid->scheduler,9,active_draw_tick());if(!e)e=x;}
 if(group25){if(!e)cleanup_site="unpin group25";int x=ssx3_grid_scheduler_unpin(&grid->scheduler,25,active_draw_tick());if(!e)e=x;}
 if(group3){if(!e)cleanup_site="unpin group3";int x=ssx3_grid_scheduler_unpin(&grid->scheduler,3,active_draw_tick());if(!e)e=x;}
 uint32_t sound_tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
 while(!e&&(active_draw_sections_pending(grid)||grid->scheduler.groups[27].state||grid->scheduler.groups[25].state||grid->scheduler.groups[9].state||grid->scheduler.groups[3].state)){
  uint32_t next=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
  if(next!=sound_tick){sound_tick=next;cleanup_site="Sound cleanup frame";e=ssx3_native_sound_context_update_initial(f->sound);}
  if(!e){cleanup_site="renderer cleanup frame";ssx3_native_renderer_frame(r,banks);}
  if(!e){cleanup_site="World cleanup tick";int x=ssx3_gameplay_world_tick(gw,active_draw_tick(),0);if(x!=EBUSY)e=x;}
  if(!e&&camera33&&w->stream_error)e=w->stream_error;
  if(!e&&active_draw_time()>cleanup_deadline)e=ETIMEDOUT;if(!e)e=active_draw_pump(f);
 }
 if(!e&&(w->categories[8]||w->groups[33].entries))e=EBUSY;
 if(!e&&camera33&&(w->categories[6]||w->groups[22].entries))e=EBUSY;
 /* CAA30 and its WScript metadata retirement must finish before dropping
  * the actor registry, effect groups or map loan. */
 if(e){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained section owners=%d cleanup_site=%s first_error=%d first_stage=%s section8=%u group33=%u world_error=%d\n",e,cleanup_site,original_error,stage,grid->sections.sections[8].state,grid->scheduler.groups[33].state,w->stream_error);_Exit(1);}
 if(f->game.actor_registry){int x=ssx3_native_gameplay_close_actor_registry(&f->game);if(!e)e=x;}
 if(effect_groups_open){int x=ssx3_native_gameplay_close_effect_groups(&f->game);if(x){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained effect groups=%d\n",x);_Exit(1);}}
 for(unsigned i=0;i<2;i++)if(effect_owned[i]>=0){
  if(r->effect_assets->selectors[66+i]!=effect_owned[i]||!ssx3_renderer_texture_remove(r,(unsigned)effect_owned[i])){
   fprintf(stderr,"EFFECT_GROUPS retained texture index=%u\n",66+i);_Exit(1);}
  r->effect_assets->selectors[66+i]=-1;
 }
 if(effect_objects_open){int x=ssx3_native_gameplay_close_dynamic_objects(&f->game);if(x){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained dynamic pool=%d\n",x);_Exit(1);}}
 if(map_bound){int x=ssx3_wscript_unbind_map(&f->world_scripts);if(x){fprintf(stderr,"PLAYER_ACTIVE_DRAW retained WScript map=%d\n",x);_Exit(1);}}

 /* 6C730/6BF20 own the published trigger nodes independently of the raw
  * kind17 record; use their real close/reopen boundary after group retirement. */
 if(!e&&group33_loaded){int x=ssx3_native_gameplay_close_course_triggers(&f->game);if(!e)e=x;
  if(!e)e=ssx3_native_gameplay_open_course_triggers(&f->game);}
 if(markers_bound){int x=ssx3_grid_world_unbind_script_markers(w);if(!e)e=x;}
 if(track_bound){int x=ssx3_grid_world_unbind_ai_paths(w);if(!e)e=x;}
 if(sound_bound){int x=ssx3_grid_world_unbind_sound(w);if(!e)e=x;}
 if(occlusion_open){int x=ssx3_native_gameplay_close_occlusion(&f->game);if(!e)e=x;}
 if(!e&&f->game.process->ai_paths.backing!=initial_backing){
  /* The component began with the actual group2 path asset. Restore that
   * admitted owner through replacement after the course request's real rebind;
   * the later current course need not select category1. */
  unsigned char *copy=NULL;
  if(!e){copy=malloc(f->original_track_size);if(!copy)e=ENOMEM;else memcpy(copy,f->original_track,f->original_track_size);}
  if(!e)e=ssx3_ai_paths_replace(&f->game.process->ai_paths,f->game.players,&f->game.process->player,&copy,f->original_track_size);free(copy);}
 if(nearby_closed){int x=ssx3_player_nearby_open(&p->nearby,&gw->spatial);if(!e)e=x;}
 if(!e){float delta[4]={0};for(unsigned i=0;i<3;i++)delta[i]=original[i]-p->motion.position_990[i];e=ssx3_player_motion_displace(&p->motion,delta);}
 if(!e)e=ssx3_player_reset(p,&f->reset);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 if(!e)ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 if(original_error){if(e&&e!=original_error)fprintf(stderr,"PLAYER_ACTIVE_DRAW cleanup_error=%d first_error=%d\n",e,original_error);e=original_error;}
 if(e)fprintf(stderr,"PLAYER_ACTIVE_DRAW stage=%s error=%d section=%u group33=%u records=%u\n",stage,e,grid->sections.sections[8].state,grid->scheduler.groups[33].state,w->records_remaining);
 else if(audio46)fprintf(stderr,"AUDIO46_RESOURCES_PASS actual_29_Speech_and_course_resource_retirement\n");
 else if(camera33)fprintf(stderr,"CAMERA33_RESOURCES_PASS actual_owned_history_course_camera_view_mesh_and_resource_retirement\n");
 else if(camera32)fprintf(stderr,"CAMERA32_RESOURCES_PASS real_course_sections_targets_view_mesh_and_resource_retirement\n");
 else fprintf(stderr,"PLAYER_ACTIVE_DRAW original_group33_section8_bucket_draw_occlusion_retire=1\n");
 return e;
}
