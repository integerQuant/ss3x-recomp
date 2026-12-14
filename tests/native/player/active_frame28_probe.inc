#include "scripts/player/player_script.h"
#include "player/state/lifecycle.h"
#include "physics/control/human.h"
#include "replay/replay_owner.h"
#include "scripts/player/refresh.h"
#include "physics/triggers/placement_shape.h"
#include "physics/contacts/nearby_impact.h"
#include "player/physics/bounds.h"
#include "services/numeric/renderer_numeric.h"
#include "physics/world/world_owner.h"
#include "physics/world/world_surface_cache.h"
#include "rendering/renderer/grid_cache.h"
#include "grid/world/sections.h"
#include "player/state/transition.h"
#include "physics/control/frame.h"
#include <xmmintrin.h>

/* Choose an authored fine-cell triangle from the actual retained patches.
 * A separate real nearby owner and 1F41A0 sweep resolve the candidate; the
 * triangle center is a physical query input, never a published contact. */
static int active28_patch_seed(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_world_contact *seed,int *found)
{
 if(!f->reset.world||!p->nearby.scene||!seed||!found)return EINVAL;
 *found=0;int count=p->nearby.patch_count;
 if(count<0||count>64)return ENODATA;
 struct ssx3_renderer_grid_patch *patches[64];
 memcpy(patches,p->nearby.patches,(size_t)count*sizeof patches[0]);
 struct ssx3_player_nearby_query nearby={0};
 int e=ssx3_player_nearby_open(&nearby,p->nearby.scene);if(e)return e;
 unsigned eligible=0,triangles=0,queries=0;
 for(int k=0;k<count&&!e&&!*found;k++){
  struct ssx3_renderer_grid_patch *patch=patches[k];
  if(!patch){e=ENODATA;break;}
  if(((patch->spatial.kind>>16)&0x41u)!=0x41u)continue;
  ++eligible;
  for(unsigned row=0;row<9&&!e&&!*found;row++)for(unsigned col=0;col<9&&!e&&!*found;col++)for(unsigned t=0;t<2&&!e&&!*found;t++){
   struct ssx3_world_surface_entry *surface=NULL;
   e=ssx3_world_surface_cache_get(&f->reset.world->surfaces,patch,&surface);if(e)break;
   const float *v00=surface->vertices[row][col],*v01=surface->vertices[row][col+1];
   const float *v10=surface->vertices[row+1][col],*v11=surface->vertices[row+1][col+1];
   const float *a=t?v01:v11,*b=v10,*c=t?v00:v01;
   float normal[4]={1.0e10f,0,0,0},center[4],start[4],end[4];
   ssx3_world_surface_cell_plane(normal,a,b,c);
   if(!player_dynamic_finite(normal,4)||fabsf(normal[0])>2.0f||fabsf(normal[1])>2.0f||fabsf(normal[2])>2.0f)continue;
   for(unsigned j=0;j<3;j++){center[j]=(a[j]+b[j]+c[j])/3.0f;
    start[j]=center[j]-100.0f*normal[j];end[j]=center[j]+200.0f*normal[j];}
   start[3]=end[3]=1.0f;++triangles;
   struct ssx3_player_placement_shape shape;
   e=ssx3_player_placement_shape_init(&shape,start,end,0.5f,2);if(e)break;
   struct ssx3_scene_spatial_box box;memcpy(box.minimum,shape.minimum,16);memcpy(box.maximum,shape.maximum,16);
   e=ssx3_player_nearby_refresh(&nearby,&box);if(e)break;
   e=ssx3_player_nearby_begin(&nearby,f->game.dynamic_objects,&box,&(int){0});if(e)break;
   int selected=0;++queries;
   e=ssx3_player_nearby_select_placement(&nearby,&shape,f->reset.world,NULL,seed,&selected);if(e)break;
   if(selected&&seed->patch&&seed->distance>0.0f&&isfinite(seed->distance)&&
      player_dynamic_finite(seed->point,4)&&player_dynamic_finite(seed->normal,4)&&
      seed->material>=-1&&seed->material<SSX3_SURFACE_PROPERTY_COUNT)*found=1;
  }
 }
 ssx3_player_nearby_close(&nearby);
 if(!*found||e)fprintf(stderr,"ACTIVE_FRAME28_PATCH_SEED patches=%d eligible=%u triangles=%u queries=%u error=%d found=%d\n",
  count,eligible,triangles,queries,e,*found);
 return e;
}

/* Physical placement on a contact selected from the live World. 25610 and
 * 24630 produce orientation and Scene bones, as in the existing air probe;
 * neither the Script scope nor the resulting contact is supplied by the test. */
static int active28_hit_placement(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_player_script *script,const struct ssx3_world_contact *ground,struct ssx3_world_contact *expected)
{
 const struct ssx3_render_world *w=f->reset.render_world;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!w||!scene||!scene->bone_transforms||!p->motion.rider)return ENODATA;
 int32_t bone=p->load_prefix.binding.board_root;
 if(bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 int found=0,e=0;
 if(!ground||!ground->patch||!player_dynamic_finite(ground->point,4)||
  !player_dynamic_finite(ground->normal,4))return ENODATA;
 for(unsigned attempt=0;attempt<9;attempt++){
  float position[4];float depth=10.0f+(float)attempt*15.0f;
  const float *origin=p->effect_flag_aac?scene->bone_transforms[bone]:p->motion.position;
  for(unsigned k=0;k<3;k++)position[k]=p->motion.position[k]+ground->point[k]-depth*ground->normal[k]-origin[k];
  position[3]=1.0f;
  e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,ground->normal,w->unit_axes[2],
   w->normalization_refinement,w->normalization_half);if(e)return e;
  e=ssx3_player_compose_pose(p,scene,w);if(e)return e;
  /* Correct using the newly composed board root and actual lateral offset;
   * rotating the model changes both from their values before 25610. */
  origin=p->effect_flag_aac?scene->bone_transforms[bone]:p->motion.position;
  double placement_off=ssx3_native_pc24_mul_pair_extended(scene->scale[0],p->channels[SSX3_PLAYER_BEND_260].current);
  float placement_side=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(placement_off,45.0f));
  for(unsigned k=0;k<3;k++)position[k]=p->motion.position[k]+ground->point[k]-depth*ground->normal[k]-origin[k]-p->surface_lateral[k]*placement_side;
  position[3]=1.0f;
  e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,ground->normal,w->unit_axes[2],
   w->normalization_refinement,w->normalization_half);if(e)return e;
  e=ssx3_player_compose_pose(p,scene,w);if(e)return e;
  e=ssx3_player_script_refresh_bounds(script);if(e)return e;
  struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
  e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)return e;
  e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)return e;
  origin=p->effect_flag_aac?scene->bone_transforms[bone]:p->motion.position;
  double off=ssx3_native_pc24_mul_pair_extended(scene->scale[0],p->channels[SSX3_PLAYER_BEND_260].current);
  float side=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(off,45.0f));
  __m128 center=_mm_add_ps(_mm_loadu_ps(origin),_mm_mul_ps(_mm_loadu_ps(p->surface_lateral),_mm_set1_ps(side)));
  __m128 normal=_mm_loadu_ps(p->surface_normal);float start[4],end[4];
  _mm_storeu_ps(start,_mm_add_ps(center,_mm_mul_ps(normal,_mm_set1_ps(-100.0f))));
  _mm_storeu_ps(end,_mm_add_ps(center,_mm_mul_ps(normal,_mm_set1_ps(200.0f))));
  struct ssx3_player_placement_shape shape;
  e=ssx3_player_placement_shape_init(&shape,start,end,0.5f,2);if(e)return e;
  found=0;e=ssx3_player_nearby_select_placement(&p->nearby,&shape,f->reset.world,NULL,expected,&found);if(e)return e;
  if(found&&expected->patch&&expected->distance>0.0f&&isfinite(expected->distance)&&
    player_dynamic_finite(expected->point,4)&&player_dynamic_finite(expected->normal,4)&&
    expected->material>=-1&&expected->material<SSX3_SURFACE_PROPERTY_COUNT)return ssx3_player_nearby_complete(&p->nearby,f->game.dynamic_objects);
 }
 fprintf(stderr,"ACTIVE_FRAME28_PLACEMENT_MISS position=%g/%g/%g seed=%g/%g/%g patches=%d objects=%d\n",
  (double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],
  (double)ground->point[0],(double)ground->point[1],(double)ground->point[2],p->nearby.patch_count,p->nearby.object_count);
 return ENODATA;
}

/* Earn the reset-preserved trail predecessor through the actual Manager's
 * mode-0 trail caller, on real activated BAM terrain. Script entry's 309E0
 * resets the cursor but preserves these Source-owned position bytes. */
static int active28_warm_trail(struct player_speech_fixture *f,struct ssx3_player *p)
{
 struct ssx3_grid_world *world=&f->world.parent.grid.world;
 const struct ssx3_grid_descriptor *descriptor=&f->world.parent.grid.descriptor;
 const struct ssx3_render_world *w=f->reset.render_world;
 if(!w||descriptor->section_count<=1||!world->categories||world->category_count<=1||!world->categories[1]||
    descriptor->sections[1].resource_counts[1]!=291||world->categories[1]->count[1]!=291)return ENODATA;
 for(int i=0;i<p->nearby.patch_count&&i<8;i++)if(p->nearby.patches[i])
  fprintf(stderr,"ACTIVE_FRAME28_PATCH_BEFORE index=%d key=%08x kind=%08x\n",i,
   (unsigned)p->nearby.patches[i]->resource_key,(unsigned)p->nearby.patches[i]->spatial.kind);
 int e=ssx3_grid_world_activate_category(world,descriptor,1);if(e)return e;
 for(int i=0;i<p->nearby.patch_count&&i<8;i++)if(p->nearby.patches[i])
  fprintf(stderr,"ACTIVE_FRAME28_PATCH_AFTER index=%d key=%08x kind=%08x\n",i,
   (unsigned)p->nearby.patches[i]->resource_key,(unsigned)p->nearby.patches[i]->spatial.kind);
 struct ssx3_world_contact ground={0};int found=0;
 e=active28_patch_seed(f,p,&ground,&found);if(e)return e;if(!found)return ENODATA;
 e=ssx3_player_reset(p,&f->reset);if(e)return e;
 e=ssx3_player_physics_change_submode(p,&f->reset,0);if(e)return e;
 e=ssx3_player_physics_change_mode(p,&f->reset,0);if(e)return e;
 float rebase[4];for(unsigned i=0;i<4;i++)rebase[i]=-p->motion.position_990[i];
 e=ssx3_player_motion_displace(&p->motion,rebase);if(e)return e;
 float position[4];
 for(unsigned attempt=0;attempt<2;attempt++){
  e=ssx3_player_frame_pose(p,&f->reset);if(e)return e;
  for(unsigned i=0;i<3;i++)position[i]=p->motion.position[i]+ground.point[i]+ground.normal[i]*10.0f-p->motion.rider->root.center[i];
  position[3]=1.0f;
  e=ssx3_player_place_orientation(p,position,0x1.921fb6p+0f,ground.normal,w->unit_axes[2],
   w->normalization_refinement,w->normalization_half);if(e)return e;
 }
 e=ssx3_player_frame_pose(p,&f->reset);if(e)return e;
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,NULL);
 struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)return e;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)return e;
 float tangent[4]={-ground.normal[1],ground.normal[0],0,0};
 float length=sqrtf(tangent[0]*tangent[0]+tangent[1]*tangent[1]);
 if(!(length>0.001f)){tangent[0]=0;tangent[1]=-ground.normal[2];tangent[2]=ground.normal[1];length=sqrtf(tangent[1]*tangent[1]+tangent[2]*tangent[2]);}
 if(!(length>0.001f)||!isfinite(length))return ENODATA;
 for(unsigned i=0;i<3;i++)p->velocity[i]=tangent[i]*300.0f/length;p->velocity[3]=0;
 int completed=0;uint32_t tick=f->game.players->tick;
 e=manager28_pump_frame(f,&completed);if(e)return e;
 struct ssx3_player_board_trail *trail=&p->physics.effects.board_trail;
 if(!completed||f->game.players->frame.active||f->game.players->tick!=tick+1u||
    !trail->position_written[0][63]||!trail->position_written[1][63]){
  fprintf(stderr,"ACTIVE_FRAME28_WARM_MISS mode=%d trail=%d cursor=%d used=%d written63=%d/%d material=%d patch=%d\n",
   p->physics.mode,trail->mode,trail->cursor,trail->used,trail->position_written[0][63],trail->position_written[1][63],p->surface_material_index,p->surface_patch_key);
  return ENODATA;
 }
 fprintf(stderr,"ACTIVE_FRAME28_WARM real_ground_Manager_frame written_previous=63\n");
 /* Restore the ordinary Player via real 264E0; reset preserves positions. */
 return ssx3_player_reset(p,&f->reset);
}

/* Probe the exact live projection shape and, only on hit, relocate the real
 * Player/Scene along the current normal. Each candidate uses real 29400,
 * 24630, Script bounds and nearby refresh, with no contact or flag writes. */
static int active28_miss_placement(struct player_speech_fixture *f,struct ssx3_player *p,
 struct ssx3_player_script *script)
{
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 const struct ssx3_render_world *w=f->reset.render_world;
 int32_t bone=p->load_prefix.binding.board_root;
 if(!scene||!w||!scene->bone_transforms||bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 int found=0,e=0;struct ssx3_world_contact contact={0};
 for(unsigned attempt=0;attempt<6;attempt++){
  if(attempt){
   float step=500.0f*(float)(1u<<(attempt-1));float delta[4];
   for(unsigned k=0;k<3;k++)delta[k]=p->surface_normal[k]*step;delta[3]=0;
   e=ssx3_player_motion_displace(&p->motion,delta);if(e)return e;
   e=ssx3_player_compose_pose(p,scene,w);if(e)return e;
  }
  e=ssx3_player_script_refresh_bounds(script);if(e)return e;
  struct ssx3_scene_spatial_box box;memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
  e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)return e;
  e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)return e;
  const float *origin=p->effect_flag_aac?scene->bone_transforms[bone]:p->motion.position;
  double off=ssx3_native_pc24_mul_pair_extended(scene->scale[0],p->channels[SSX3_PLAYER_BEND_260].current);
  float side=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(off,45.0f));
  __m128 center=_mm_add_ps(_mm_loadu_ps(origin),_mm_mul_ps(_mm_loadu_ps(p->surface_lateral),_mm_set1_ps(side)));
  __m128 normal=_mm_loadu_ps(p->surface_normal);float start[4],end[4];
  _mm_storeu_ps(start,_mm_add_ps(center,_mm_mul_ps(normal,_mm_set1_ps(-100.0f))));
  _mm_storeu_ps(end,_mm_add_ps(center,_mm_mul_ps(normal,_mm_set1_ps(200.0f))));
  struct ssx3_player_placement_shape shape;
  e=ssx3_player_placement_shape_init(&shape,start,end,0.5f,2);if(e)return e;
  found=0;e=ssx3_player_nearby_select_placement(&p->nearby,&shape,f->reset.world,NULL,&contact,&found);if(e)return e;
  if(!found){fprintf(stderr,"ACTIVE_FRAME28_MISS_PRECONDITION attempt=%u patches=%d objects=%d\n",attempt,p->nearby.patch_count,p->nearby.object_count);return ssx3_player_nearby_complete(&p->nearby,f->game.dynamic_objects);}
 }
 fprintf(stderr,"ACTIVE_FRAME28_MISS_PLACEMENT_FAILED patches=%d objects=%d last_distance=%g\n",p->nearby.patch_count,p->nearby.object_count,(double)contact.distance);
 return ENODATA;
}

/* Count the actual compressed source channel's frame repetitions. */
static int active28_replay_frames(const struct ssx3_replay_input_channel *c,uint64_t *out)
{
 if(!c||!c->records||!out||c->count<0||c->count>4096)return ENODATA;
 uint64_t n=0;for(int32_t i=0;i<c->count;i++)n+=c->records[i].first&0xfffu;
 *out=n;return 0;
}
/* Called by player_manager28_probe while paired Humans, real replay, World,
 * Course, HUD, actor registry and Sound are live. 65 is the actual script
 * archive member; the World marker records are separately loaded owners. */
static int player_active_frame28_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_script_runtime *runtime=f->script_owner;
 struct ssx3_player_manager *m=f->game.players;
 struct ssx3_player_human *h=m?m->owned_humans[0]:NULL;
 struct ssx3_native_replay *replay=f->game.replay;
 struct ssx3_animation_assets *animations=f->inputs.animation_assets;
 if(!runtime||!m||!h||m->humans[0]!=&h->player||!replay||!animations||
    !f->sound||!f->sound->files||!f->game.process||!f->game.process->frontend||
    !f->game.process->frontend->file_priority||!f->world.render||
    !f->game.course||!f->game.course_input||!f->game.actor_registry||
    f->transition_context||m->frame.active)return ENODATA;
 /* Ordinary Manager28's score-scope setup has already performed CC9F7.
  * The World marker and Human observer borrows require this owner to outlive
  * the probe; it is not a temporary module to open/close here. */
 if(f->game.script_channels!=runtime||runtime->channel_owner!=&f->game||
    runtime->module_stage!=5||!runtime->course.channels_constructed||
    !runtime->observers.embedded||!runtime->descriptors){
  fprintf(stderr,"ACTIVE_FRAME28_MISSING actual_GameModule_ScriptChannels runtime=%d owner=%d module_stage=%u channels=%u\n",
   f->game.script_channels==runtime,runtime->channel_owner==&f->game,runtime->module_stage,runtime->course.channels_constructed);
  return ENODATA;
 }
 if(!f->game.views||!f->game.views->owned_views[0]||!f->game.views->owned_views[0]->script||
    f->game.views->owned_views[0]->script->registry!=&runtime->observers||
    !f->game.transition[0]||!f->game.splash.splash[0]){
  fprintf(stderr,"ACTIVE_FRAME28_MISSING actual_view0_script_or_view_effect_owners\n");return ENODATA;
 }
 if(!runtime->index.slots||runtime->index.count<=65||runtime->index.slots[65].object||!animations->registry)return EBUSY;
 int gate=ssx3_animation_registry_enter(animations->registry);if(gate)return gate;
 int already=0;for(size_t i=0;i<animations->count;i++)if(animations->entries[i].bank&&animations->entries[i].source_key==65)already=1;
 gate=ssx3_animation_registry_leave(animations->registry);if(gate)return gate;if(already)return EBUSY;
 const char *stage="Script65 original archive";int error=0,native=0,published=0,registry_closed=0;
 struct ssx3_ui_file file={0};struct ssx3_native_owned_archive *archive=NULL;
 const struct ssx3_native_archive_node *program_node=NULL,*animation=NULL;
 struct ssx3_native_script_object *pending=NULL;
 struct ssx3_animation_asset_installation installed={0};
 struct ssx3_player *p=&h->player;struct ssx3_player_script *script=NULL;
 int hit_case=getenv("SSX3_NATIVE_TEST_SCRIPT65_HIT28")!=NULL,ground_found=0;
 struct ssx3_world_contact ground={0};
 if(!ssx3_ui_xsh_file_load(&file,f->sound->files,
    "data/scripts/scdat.big|data/scripts/00000065.big",*f->game.process->frontend->file_priority)){
  error=file.result.native_error?file.result.native_error:EIO;goto done;}
 error=ssx3_native_owned_archive_open(&archive,&file.bytes,file.size);if(error)goto done;
 if(!ssx3_ui_file_close(&file,f->sound->files,*f->game.process->frontend->file_priority)){error=EIO;goto done;}
 const struct ssx3_native_archive_node *root=ssx3_native_owned_archive_root(archive);
 for(size_t i=0;i<root->count;i++){
  if(!strcmp(root->members[i].name,"scr00000065.isb"))program_node=root->members[i].node;
  else if(!strcmp(root->members[i].name,"anm00000065.afl"))animation=root->members[i].node;
 }
 if(!program_node||!animation){error=ENODATA;goto done;}
 stage="Script65 animation and program publication";
 if(ssx3_animation_assets_install(animations,65,animation->bytes,animation->size,&installed)!=SSX3_ANIMATION_DECODE_OK){error=installed.native_error?installed.native_error:EIO;goto done;}
 if(!ssx3_script_program_publish(&runtime->index,archive,program_node,65,&native)){error=native?native:EIO;goto done;}published=1;
 struct ssx3_native_script_object *program=runtime->index.slots[65].object;
 if(!program||program->asset.scope_count!=9||program->asset.scopes[0].source_command_count!=2){error=ENODATA;goto done;}
 /* Both real alternatives target Human0, resolve relative frame1 from that
  * Human's actual AIPaths spawn and select board-root projection. */
 stage="Script65 actual Rider metadata, spawn and Scene bone";
 for(size_t i=0;i<2;i++){const struct ssx3_script_program_command *c=&program->asset.scopes[0].commands[i];
  if(c->observer_key!=5||c->rider.target!=4||c->rider.relative_frame!=1||!c->rider.flags[3]){error=ENODATA;goto done;}}
 if(!ssx3_player_track_find(&f->game.process->ai_paths.data,1,p->selection_index)){
  fprintf(stderr,"ACTIVE_FRAME28_MISSING actual_AIPaths_spawn type=1 player=%d\n",p->selection_index);error=ENODATA;goto done;}
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 int32_t board=p->load_prefix.binding.board_root;
 if(!scene||!scene->bone_transforms||board<0||(size_t)board>=scene->pose_count){
  fprintf(stderr,"ACTIVE_FRAME28_MISSING actual_Scene_board_root_868 bone=%d\n",board);error=ENODATA;goto done;}
 if(hit_case){
  stage="real paired-Human reset and grounded Manager trail predecessors";
  struct ssx3_player *other=m->humans[1];
  if(m->human_count!=2||!other||other==p){error=ENODATA;goto done;}
  error=ssx3_player_reset(other,&f->reset);if(error)goto done;
  error=active28_warm_trail(f,p);if(error)goto done;
  error=active28_warm_trail(f,other);if(error)goto done;
 }
 const int32_t roles[3]={0,-1,-1};
 if(!ssx3_native_script_prepare_loaded(runtime,m,65,roles,&f->transition_context,&native)||
    !ssx3_native_script_start_loaded(runtime,f->transition_context,0,0,0,&native)){error=native?native:EIO;goto done;}
 stage="real task frame and Rider scope entry";
 const struct ssx3_script_selection_services selection={m,f->inputs.characters,f->inputs.service_data,f->world.render,f->sound};
 if(!ssx3_native_script_runtime_frame(runtime,&selection,&native)){error=native?native:EIO;goto done;}
 struct ssx3_native_script_task *task=f->transition_context->task;
 if(!task||task->scope_count!=9||!task->scopes[0].values.active||
    !task->scopes[1].values.observer||!task->scopes[7].values.observer||
    task->scopes[0].values.observer!=ssx3_player_human_script_handler(h)||
    !p->effect_owner_active||p->physics.mode!=3||p->physics.submode!=13){error=ENODATA;goto done;}
 error=ssx3_player_script_owned(p,&script);if(error)goto done;
 if(!h->replay_input||h->replay_input_owner!=&replay->input||replay->state!=15||
    replay->input_gate_601||replay->input_gate_602||replay->input_capacity_stop){
  fprintf(stderr,"ACTIVE_FRAME28_MISSING live_Replay channel=%d owner=%d state=%d gates=%u/%u stop=%u\n",
   h->replay_input!=NULL,h->replay_input_owner==&replay->input,replay->state,
   (unsigned)replay->input_gate_601,(unsigned)replay->input_gate_602,(unsigned)replay->input_capacity_stop);
  error=ENODATA;stage="live Human Replay channel with constructed state15";goto done;}
 struct ssx3_world_contact expected={0};float expected_speed=0.0f;int spray_accept=0;
 if(hit_case){
  /* Capture an actual World-selected seed while the real nearby patches are
   * still retained; the miss placement can move beyond that nearby window. */
  stage="authored terrain seed before Script65 miss";
  error=active28_patch_seed(f,p,&ground,&ground_found);
  if(error)goto done;if(!ground_found){error=ENODATA;goto done;}
  stage="real Script65 no-hit physical placement";
  error=active28_miss_placement(f,p,script);if(error)goto done;
  /* The real no-hit frame clears AAD before the later regained contact. */
  stage="real Script65 no-hit Manager frame";
  uint32_t prior_tick=m->tick;int prior_done=0;
  error=manager28_pump_frame(f,&prior_done);
  if(error||!prior_done||m->tick!=prior_tick+1u||m->frame.active||!p->effect_flag_aac||p->effect_flag_aad){if(!error)error=ENODATA;goto done;}
  stage="real terrain placement and 237D0 sweep precondition";
  error=active28_hit_placement(f,p,script,&ground,&expected);if(error)goto done;
  /* Physical velocity is an input; the Manager and Script produce all output. */
  for(unsigned i=0;i<3;i++)p->velocity[i]=expected.normal[i]*300.0f;p->velocity[3]=0.0f;
  expected_speed=sqrtf(p->velocity[0]*p->velocity[0]+p->velocity[1]*p->velocity[1]+p->velocity[2]*p->velocity[2]);
  /* 300C0 accepts only a stronger, sufficiently distant real impact.
   * The downstream spray update may consume/decay maximum, while its
   * accepted point/normal/material payload remains retained. */
  struct ssx3_player_spray *spray=&p->physics.effects.spray;
  __m128 v=_mm_loadu_ps(expected.auxiliary0),sq=_mm_mul_ps(v,v);
  sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0x4e));
  float strength=_mm_cvtss_f32(_mm_sqrt_ss(sq));
  v=_mm_sub_ps(_mm_loadu_ps(spray->impact_point),_mm_loadu_ps(expected.point));sq=_mm_mul_ps(v,v);
  sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));sq=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0x4e));
  float distance=_mm_cvtss_f32(_mm_sqrt_ss(sq));
  spray_accept=p->effect_flag_aac&&strength>spray->maximum&&distance>(spray->human?100.0f:180.0f);
 }
 uint64_t frames_before=0,frames_after=0;error=active28_replay_frames(h->replay_input,&frames_before);if(error)goto done;
 float normal_before[4],course_before=p->track.course_remaining,course_previous=p->track.course_remaining_previous;
 memcpy(normal_before,p->surface_normal,sizeof normal_before);
 struct ssx3_player_track_cursor course_cursor=p->track.course_cursor;
 uint32_t count_before=p->reset.value_5fc,tick=m->tick;
 if(f->game.process->camera.frame_flags&1u){error=EBUSY;stage="unpaused camera";goto done;}
 stage="real unpaused active Manager frame";
 int completed=0;error=manager28_pump_frame(f,&completed);
 if(error||!completed||m->tick!=tick+1u||m->frame.active){if(!error)error=EIO;goto done;}
 error=active28_replay_frames(h->replay_input,&frames_after);if(error)goto done;
 /* The real constructed Replay owner is state15. F0060 returns without
  * capturing or changing its channel; do not invent a recording entry. */
 if(replay->state!=15||frames_after!=frames_before||!p->effect_owner_active||p->physics.submode!=13||
    memcmp(normal_before,p->surface_previous_normal,sizeof normal_before)||
    memcmp(&course_before,&p->track.course_remaining,sizeof course_before)||
    memcmp(&course_previous,&p->track.course_remaining_previous,sizeof course_previous)||
    memcmp(&course_cursor,&p->track.course_cursor,sizeof course_cursor)||count_before!=p->reset.value_5fc){error=EIO;goto done;}
 /* The selected live hit is compared with what the Manager actually
  * published, including the normal/contact, patch and sound response. */
 if(hit_case){
 float stored_speed;memcpy(&stored_speed,&script->event_state_ab0,sizeof stored_speed);
 if(!p->effect_flag_aad||p->surface_material_index!=(expected.material==-1?0:expected.material)||
    p->surface_patch_key!=(int32_t)expected.patch->resource_key||
    p->surface_patch_flags!=(uint16_t)(expected.patch->spatial.kind>>16)||
    memcmp(p->surface_patch_coordinates,expected.coordinates,sizeof p->surface_patch_coordinates)||
    memcmp(p->surface_contact_position,expected.point,16)||memcmp(p->surface_normal,expected.normal,16)||
    memcmp(p->reset.vector_430,expected.auxiliary0,16)||
    !player_dynamic_finite(p->surface_tangent,4)||!player_dynamic_finite(p->surface_lateral,4)||
    !isfinite(p->surface_plane_offset_4b4)||p->ground_sound_pressure_728!=0.3f||
    p->ground_sound_side_724!=0.0f||!isfinite(p->ground_sound_turn_720)||
    !isfinite(p->vertical_speed)||fabsf(stored_speed-expected_speed)>0.01f){error=EIO;goto done;}
 if(spray_accept&&(memcmp(p->physics.effects.spray.impact_point,expected.point,16)||
    memcmp(p->physics.effects.spray.impact_normal,expected.normal,16)||
    p->physics.effects.spray.impact_material!=expected.material||p->physics.effects.spray.impact_flag!=0)){
  error=EIO;stage="first-regained 300C0 retained spray impact";goto done;}
 fprintf(stderr,"ACTIVE_FRAME28_HIT real_Script65_Manager_frame actual_patch_material_normal_contact_tangent_sound_speed first_regained_300C0 spray_accepted=%d\n",spray_accept);
 }else{
  if(p->effect_flag_aad&&p->surface_material_index<0){error=EIO;goto done;}
  fprintf(stderr,"ACTIVE_FRAME28_ACTIVE original_Script65 task_Rider scope active_mode13 actual_Replay15_no_capture Manager_tick real_237D0_%s course360E0_skipped\n",p->effect_flag_aad?"selected":"no_hit");
 }
 if(hit_case){
  stage="selected projection late Focus refusal and retained prefix";
  error=ssx3_native_gameplay_close_actor_registry(&f->game);if(error)goto done;registry_closed=1;
  tick=m->tick;completed=0;error=manager28_pump_frame(f,&completed);
  if(error!=ENODATA||completed||m->tick!=tick||m->frame.stage!=5||!p->effect_flag_aad||p->surface_patch_key<0){if(!error||error==ENODATA)error=EIO;goto done;}
  uint32_t retained_speed=script->event_state_ab0;float retained_impact=p->physics.effects.spray.maximum;
  completed=0;
  if(ssx3_player_manager_frame(m,&completed)!=ENODATA||completed||m->tick!=tick||
     script->event_state_ab0!=retained_speed||p->physics.effects.spray.maximum!=retained_impact){error=EIO;goto done;}
  error=ssx3_player_manager_frame_abort(m);if(error!=ENODATA||m->frame.active){if(!error||error==ENODATA)error=EIO;goto done;}
  error=ssx3_native_gameplay_open_actor_registry(&f->game);if(error)goto done;registry_closed=0;
  error=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);if(error)goto done;
  completed=0;error=manager28_pump_frame(f,&completed);
  if(error||!completed||m->tick!=tick+1u||m->frame.active||!p->effect_owner_active||!p->effect_flag_aad){if(!error)error=EIO;goto done;}
  fprintf(stderr,"ACTIVE_FRAME28_HIT_ERROR_PASS actual_late_Focus_no_tick retained_projection_prefix abort_registry_reopen active_task_hit_reuse\n");
 }
 stage="actual task cancellation and Rider leave";
 if(!ssx3_native_script_stop_loaded(runtime,f->transition_context,&native)){error=native?native:EIO;goto done;}
 f->transition_context=NULL;
 if(p->effect_owner_active||p->physics.submode!=6||p->reset.failure){error=EIO;goto done;}
 stage="normal Manager reuse after actual Script leave";
 tick=m->tick;completed=0;error=manager28_pump_frame(f,&completed);
 if(!error&&(!completed||m->tick!=tick+1u||m->frame.active))error=EIO;
 if(!error)fprintf(stderr,"ACTIVE_FRAME28_PASS real_task_leave normal_Manager_reuse\n");
 done:
 if(error)fprintf(stderr,"ACTIVE_FRAME28_RETAINED_STOP stage=%s error=%d outer=%u/%u/%u pre=%u/%u/%u/%d input=%u/%u/%d control=%u/%d physics=%u/%d effects=%u/%u/%d pose=%u/%u/%d active=%u aad=%u material=%d override=%u\n",
  stage,error,m->frame.stage,m->frame.index,m->frame.phase,m->state3_preframe.stage,m->state3_preframe.index,m->state3_preframe.phase,m->state3_preframe.error,
  m->state3_input.stage,m->state3_input.index,m->state3_input.error,m->state3_control.stage,m->state3_control.error,
  m->state3_through_physics_effects.stage,m->state3_through_physics_effects.error,m->state3_effect_frame.stage,m->state3_effect_frame.index,m->state3_effect_frame.error,
  m->state3_pose_frame.stage,m->state3_pose_frame.index,m->state3_pose_frame.error,p->effect_owner_active,p->effect_flag_aad,p->surface_material_index,p->pose_override);
 if(error)for(int i=0;i<m->human_count&&i<2;i++){
  const struct ssx3_player_board_trail *trail=&m->humans[i]->physics.effects.board_trail;
  unsigned cur=(unsigned)trail->cursor&63u,prev=(cur+63u)&63u,prior=(cur+62u)&63u,older=(cur+61u)&63u;
  fprintf(stderr,"ACTIVE_FRAME28_TRAIL_STOP player=%d active=%u phase=%u index=%u error=%d mode=%d cursor=%d used=%d written0=%u/%u/%u/%u written1=%u/%u/%u/%u\n",
   i,m->state3_physics_effects.active,m->state3_physics_effects.phase,m->state3_physics_effects.index,m->state3_physics_effects.error,
   trail->mode,trail->cursor,trail->used,trail->position_written[0][cur],trail->position_written[0][prev],trail->position_written[0][prior],trail->position_written[0][older],
   trail->position_written[1][cur],trail->position_written[1][prev],trail->position_written[1][prior],trail->position_written[1][older]);
 }
 if(m&&m->frame.active){int e=ssx3_player_manager_frame_abort(m);if(!error)error=e;}
 if(registry_closed){int e=ssx3_native_gameplay_open_actor_registry(&f->game);
  if(!e){registry_closed=0;e=ssx3_native_gameplay_bind_actor_script(&f->game,&f->world_scripts);}if(!error)error=e;}
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(runtime,f->transition_context,&e))f->transition_context=NULL;else if(!error)error=e?e:EIO;}
 /* Keep archive and its source bytes when a real scope or program remains. */
 if(!f->transition_context){
  int unpublish_ok=1;
  if(published&&!ssx3_script_program_unpublish(&runtime->index,program_node,&pending,&native)){
   unpublish_ok=0;if(!error)error=native?native:EIO;
  }
  if(unpublish_ok&&installed.committed){struct ssx3_animation_asset_removal removal={0};
   if(!ssx3_animation_assets_remove(animations,65,&removal)){unpublish_ok=0;if(!error)error=removal.native_error?removal.native_error:EIO;}}
  if(unpublish_ok)ssx3_native_owned_archive_release(&archive);
 }
 if((file.file||file.bytes)&&!ssx3_ui_file_close(&file,f->sound->files,*f->game.process->frontend->file_priority)&&!error)error=EIO;
 if(!m->frame.active&&p->nearby.functional_active){int e=ssx3_player_nearby_complete(&p->nearby,f->game.dynamic_objects);if(!error)error=e;}
 if(error)fprintf(stderr,"ACTIVE_FRAME28_FAILURE stage=%s error=%d active=%u mode=%d/%d Manager=%u/%u\n",stage,error,p?p->effect_owner_active:0,p?p->physics.mode:-1,p?p->physics.submode:-1,m?m->frame.stage:0,m?m->frame.index:0);
 return error;
}

/* 66E90 / class44 component on the actual View0, after real Script leave.
 * Every controller update follows a completed actual Manager frame. */
static int player_finish_camera28_probe(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_view_chase_controller *c=f->game.views?f->game.views->controllers[0]:NULL;
 if(!c||!c->algorithms||!c->chase||c->chase->calculation.target.player!=m->humans[0]||!f->game.replay)return ENODATA;
 ssx3_game_view_controller_clear_trigger(c); /* actual66E30 component request */
 int e=ssx3_game_view_controller_finish(c,m->tick);if(e)return e;
 if(c->flags&1u||c->last_added!=0x44)return EIO;
 for(unsigned n=0;n<80;n++){
  uint32_t tick=m->tick;int done=0;e=manager28_pump_frame(f,&done);
  if(e){fprintf(stderr,"FINISH_CAMERA28_FRAME_STOP n=%u tick=%u error=%d through=%u/%d physics=%u/%u/%u/%d spark=%u/%u/%d wake=%u/%u/%d post=%u/%u/%d effects=%u/%u/%d\n",
   n,tick,e,m->state3_through_physics_effects.stage,m->state3_through_physics_effects.error,
   m->state3_physics_effects.active,m->state3_physics_effects.phase,m->state3_physics_effects.index,m->state3_physics_effects.error,
   m->state3_spark_frame.stage,m->state3_spark_frame.index,m->state3_spark_frame.error,
   m->state3_wake_frame.stage,m->state3_wake_frame.index,m->state3_wake_frame.error,
   m->state3_post_effects.stage,m->state3_post_effects.index,m->state3_post_effects.error,
   m->state3_effect_frame.stage,m->state3_effect_frame.index,m->state3_effect_frame.error);return e;}
  if(!done||m->frame.active||m->tick!=tick+1u)return EIO;
  e=ssx3_game_view_controller_frame(c,m->tick,f->game.replay);if(e)return e;
 }
 if(c->algorithms->count!=1||!c->algorithms->first||
    ssx3_game_view_algorithm_selection(c->algorithms->first->algorithm)!=0x44||c->pending_algorithm||c->algorithms->retiring)return EIO;
 fprintf(stderr,"FINISH_CAMERA28_PASS actual66E30_66E90 native44 hips_orbit 80_real_Manager_ticks controller_updates actual_outgoing_retirement pending_parent_close\n");
 e=ssx3_game_view_controller_select(c,0x3d,0,1.0f,m->tick);if(e)return e;
 if(c->algorithms->count!=1||c->last_added!=0x3d)return EIO;
 return 0;
}
