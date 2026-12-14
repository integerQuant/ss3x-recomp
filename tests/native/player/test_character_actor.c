/* Component continuation of the existing actual-character-UI fixture. The
 * UI's real apply callback has already requested group 4; this admits the
 * same file/scene/effect/animation owners used by the first-state worker. */
#include "frontend/startup/owner.h"
#include "frontend/riders/character_select.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/screen.h"
#include "player/animation/runtime.h"
#include "rendering/renderer/owner.h"
#include "rendering/frames/frame.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_pose.h"
#include "scene/mesh/secondary_pool.h"
#include "scene/assets/poll.h"
#include "scene/lighting/palette_file.h"
#include "rendering/startup/process.h"
#include "rendering/commands/command_banks.h"
#include "services/process/game_process_context.h"
#include "services/process/process_startup.h"
#include "services/game/game_camera.h"
#include "services/process/game_scheduler.h"
#include "services/numeric/renderer_numeric.h"
#include "player/loading/scene_load.h"
#include "player/state/owner.h"
#include "player/loading/load.h"
#include "player/physics/transform.h"
#include "frontend/scenes/particles.h"
#include "services/io/async_file_load.h"
#include "player/presentation/texture_sample.h"
#include "rendering/textures/texture_table.h"
#include "frontend/scenes/scene_lifetime.h"
#include "services/game/game_services.h"
#include "gameplay/metrics/metrics.h"
#include <math.h>
int ssx3_test_derived_particle(struct ssx3_native_first_state *,struct ssx3_renderer_process *,float);
int ssx3_test_player_wake(struct ssx3_native_first_state *,struct ssx3_renderer_process *);
int ssx3_test_gameplay_animation_source(struct ssx3_animation_runtime *,struct ssx3_native_file_channel *,const int *);
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "animation_join.inc"

static int character_file_job(struct ssx3_native_file_channel *files,struct ssx3_native_file_request *q)
{
 int error=0;if(!ssx3_native_file_submit(files,q))return EIO;
 int waited=ssx3_native_file_wait(files,q,&error);
 if(!ssx3_native_file_retire(files,q)){fprintf(stderr,"character fixture retained file request\n");_Exit(1);}
 if(!waited)return error?error:EIO;
 return q->result.status==SSX3_NATIVE_FILE_OK?0:(q->result.native_error?q->result.native_error:EIO);
}
static int animation_error(const struct ssx3_animation_runtime *a,enum ssx3_animation_runtime_result result)
{return result==SSX3_ANIMATION_RUNTIME_NOMEM?ENOMEM:(a->native_error?a->native_error:EIO);}
/* Exercise the real loaded Player scene, collision consumer and authored
 * pose branches. These are component inputs, not a constructed GameModule. */
static int check_player_pose(struct ssx3_player *player,struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_render_world *world)
{
 int error=ssx3_player_pose_binding_resolve(&player->load_prefix.binding,scene);if(error)return error;
 if(!player->motion.rider){error=ssx3_player_rider_collision_open(&player->motion);if(error)return error;}
 error=ssx3_player_rider_collision_setup(&player->motion,scene,scene->scale[0]);if(error)return error;
 memcpy(player->motion.position,world->homogeneous_origin,16);
 memcpy(player->orientation,world->identity_transform+4,16);
 memcpy(player->surface_lateral,world->unit_axes[1],16);
 memcpy(player->surface_normal,world->unit_axes[2],16);
 memcpy(player->pose_twist_axis_3f0,world->unit_axes[1],16);
 ssx3_player_channels_reset(player->channels);player->physics.submode=13;
 error=ssx3_player_compose_placement_pose(player,scene,world,13);if(error)return error;
 if(player->board_transform[12]!=0.0f||player->board_transform[13]!=0.0f||!player->motion.rider->configured)return EIO;
 /* Combined bend suppresses both pivot rotations, while the original
  * lateral 45*scale*front translation still executes. */
 player->channels[SSX3_PLAYER_BEND_260].current=1.0f;
 player->channels[SSX3_PLAYER_BEND_284].current=1.0f;
 error=ssx3_player_compose_pose(player,scene,world);if(error)return error;
 if(player->board_transform[13]!=45.0f*scene->scale[0]||player->board_transform[0]!=1.0f||player->board_transform[5]!=1.0f)return EIO;
 player->channels[SSX3_PLAYER_BEND_278].current=0.125f;
 player->channels[SSX3_PLAYER_BEND_284].current=0.0f;
 player->channels[SSX3_PLAYER_ROLL_2C0].current=-0.5f;
 error=ssx3_player_compose_pose(player,scene,world);if(error)return error;
 if(player->board_transform[5]==1.0f)return EIO;
 for(unsigned i=0;i<16;i++)if(!isfinite(player->board_transform[i]))return EIO;
 ssx3_player_channels_reset(player->channels);
 error=ssx3_player_compose_pose(player,scene,world);if(error)return error;
 const struct ssx3_player_pose_binding *binding=&player->load_prefix.binding;
 float inverse[8];ssx3_player_transform_inverse(inverse,scene->bone_transforms[binding->board_child],world->homogeneous_origin,world->zero_vector);
 ssx3_player_transform_multiply(player->load_prefix.pose.right_foot_relative,inverse,scene->bone_transforms[binding->right_foot],world->homogeneous_origin);
 ssx3_player_transform_multiply(player->load_prefix.pose.left_foot_relative,inverse,scene->bone_transforms[binding->left_foot],world->homogeneous_origin);
 float original_hips_z=scene->bone_transforms[binding->hips][2];
 player->physics.submode=9;player->channels[SSX3_PLAYER_CHANNEL_18].current=10.0f;
 error=ssx3_player_compose_pose(player,scene,world);if(error)return error;
 if(fabsf(scene->bone_transforms[binding->hips][2]-original_hips_z-10.0f)>0.0001f||player->board_transform[14]!=0.0f)return EIO;
 player->pose_feet_weight_384=1.0f;
 error=ssx3_player_compose_pose(player,scene,world);if(error)return error;
 player->pose_feet_weight_384=0.5f;
 error=ssx3_player_compose_pose(player,scene,world);if(error)return error;
 player->channels[SSX3_PLAYER_TWIST_32C].current=0.5f;player->pose_twist_lift_388=2.0f;
 error=ssx3_player_compose_pose(player,scene,world);if(error)return error;
 for(size_t i=0;i<scene->pose_count;i++)for(unsigned j=0;j<8;j++)if(!isfinite(scene->bone_transforms[i][j]))return EIO;
 ssx3_player_channels_reset(player->channels);player->pose_feet_weight_384=0.0f;player->physics.submode=5;
 player->rotation_348=player->rotation_34c=7.0f;
 player->physics.rotation_pose.angle_current[0]=0.2f;player->physics.rotation_pose.angle_current[1]=0.3f;
 error=ssx3_player_compose_pose(player,scene,world);if(error)return error;
 if(!(player->physics.rotation_pose.axis_blend>0.0f))return EIO;
 for(unsigned i=0;i<16;i++)if(!isfinite(player->board_transform[i]))return EIO;
 for(int32_t i=0;i<player->motion.rider->count;i++)if(memcmp(player->motion.rider->parts[i].center,
   scene->bone_transforms[player->motion.rider->bone_indices[i]],16))return EIO;
 float saved[2][8];const int32_t board_indices[2]={binding->board_root,binding->board_child};
 for(unsigned i=0;i<2;i++){memcpy(saved[i],scene->bone_positions[board_indices[i]],16);memcpy(saved[i]+4,scene->bone_rotations[board_indices[i]],16);}
 memcpy(player->pose_override_transform,world->identity_transform,sizeof player->pose_override_transform);
 player->pose_override_transform[0]=7.0f;player->pose_override_transform[1]=4.0f;player->pose_override_transform[2]=3.0f;
 player->pose_override=1;player->physics.submode=9;
 error=ssx3_player_compose_pose(player,scene,world);
 for(unsigned i=0;!error&&i<2;i++)if(memcmp(scene->bone_transforms[board_indices[i]],player->pose_override_transform,8*sizeof(float)))error=EIO;
 player->pose_override=0;
 for(unsigned i=0;i<2;i++){memcpy(scene->bone_positions[board_indices[i]],saved[i],16);memcpy(scene->bone_rotations[board_indices[i]],saved[i]+4,16);}
 if(error)return error;
 return 0;
}
/* Run against the existing mounted XISO assets and Source renderer owner.
 * No Player readiness or gameplay lifecycle is asserted by this fixture. */
int ssx3_test_player_scene_owner(struct ssx3_player *player,
 struct ssx3_game_services_owner *services,struct ssx3_native_file_channel *files,
 struct ssx3_command_banks *banks,const struct ssx3_game_mode_selection *mode,const int *priority)
{
 struct ssx3_renderer *r=player->shadow.renderer;
 struct ssx3_character_process *characters=NULL;
 int error=0,service_error=0;
 if(!ssx3_game_services_characters(services,&characters,&service_error)||!characters)
  return service_error?service_error:EIO;
 struct ssx3_player_scene_load *load=&player->scene_load;
 struct ssx3_player_shadow *shadow=&player->shadow;
  int ready=0,saw_request=0;
  const struct ssx3_game_texture *previous[2048];
  for(unsigned i=0;i<2048;i++)previous[i]=r->textures.entry[i];
  for(unsigned attempt=0;!error&&!ready&&attempt<5000;attempt++){
   int pump=0;
   if(!ssx3_native_file_pump_actor(files,&pump)){error=pump?pump:EIO;break;}
   ssx3_native_renderer_frame(r,banks);
   if(ssx3_renderer_has_error(r)){error=r->native_error?r->native_error:EIO;break;}
   int before=player->load_state;
   error=ssx3_player_load_scene(player,characters,files,r->owner->world->zero_vector,
    r->owner->world->unit_axes[2],r->owner->world->contact_coordinates_default,&ready);
   if(!error&&ready&&before!=6)error=EIO;
   for(size_t i=0;i<load->assets.model_count+load->assets.texture_count;i++)
    if(load->assets.records[i].operation)saw_request=1;
   if(!error&&!ready){struct timespec delay={0,1000000};if(nanosleep(&delay,NULL))error=errno;}
  }
  if(!error&&(!ready||!saw_request))error=ready?EIO:ETIMEDOUT;
  if(!error){
   struct ssx3_menu_mesh_scene *scene=load->scene;size_t calls=0;
   if(!scene||!scene->ready||shadow->selector<0||shadow->width!=128||shadow->height!=128)error=EIO;
   if(!error)for(size_t g=0;g<scene->group_count;g++)for(unsigned pass=0;pass<4;pass++){
    struct ssx3_menu_mesh_scene_group *group=&scene->groups[g];
    for(size_t i=0;i<group->pass_count[pass];i++){
     struct ssx3_menu_mesh_call *call=&group->passes[pass][i];
     /* Original pass slots can be empty. Only actual mesh calls own a
      * backing; an empty slot must not publish a constructed mesh. */
     if(!call->asset&&!call->backing){
      if(call->mesh.started||call->mesh.ready){error=EIO;break;}
      continue;
     }
     if(!call->backing||!call->mesh.ready){error=EIO;break;}
     calls++;
    }
   }
   if(!error&&!calls)error=ENODATA;
   /* A real scene image provides both the retained sampling backing and
    * an independently checked first-texel numeric result. */
   int sampled=0;
   for(size_t i=0;!error&&i<scene->saved_texture_count;i++){
    int32_t selector=scene->saved_texture_cache[i].selector;
    if(selector<0||selector>=2048)continue;
    const struct ssx3_game_texture *t=r->textures.entry[selector];
    if(!t||t==previous[selector]||!t->sample.pixels||t->sample.size<4||
       !t->sample.width||!t->sample.height)continue;
    const unsigned char *b=t->sample.pixels;uint32_t packed=0;
    if(t->sample.kind==SSX3_GAME_TEXTURE_RGBA8)
     packed=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
    else if(t->sample.kind==SSX3_GAME_TEXTURE_RGB565||t->sample.kind==SSX3_GAME_TEXTURE_RGBA5551||
            t->sample.kind==SSX3_GAME_TEXTURE_RGBA4444){
     uint16_t pixel=(uint16_t)(b[0]|(uint16_t)b[1]<<8);
     if(t->sample.kind==SSX3_GAME_TEXTURE_RGB565)
      packed=((uint32_t)((pixel>>11)&31)<<19)|((uint32_t)((pixel>>5)&63)<<10)|((uint32_t)(pixel&31)<<3);
     else if(t->sample.kind==SSX3_GAME_TEXTURE_RGBA5551)
      packed=((uint32_t)((pixel>>10)&31)<<19)|((uint32_t)((pixel>>5)&31)<<11)|((uint32_t)(pixel&31)<<3);
     else packed=((uint32_t)((pixel>>8)&15)<<20)|((uint32_t)((pixel>>4)&15)<<12)|((uint32_t)(pixel&15)<<4);
    }else if((t->sample.kind==SSX3_GAME_TEXTURE_BC1&&t->sample.size>=8)||
             (t->sample.kind==SSX3_GAME_TEXTURE_BC2&&t->sample.size>=16)){
     size_t base=t->sample.kind==SSX3_GAME_TEXTURE_BC1?0:8;
     uint16_t a=(uint16_t)(b[base]|(uint16_t)b[base+1]<<8);
     uint16_t d=(uint16_t)(b[base+2]|(uint16_t)b[base+3]<<8);
     unsigned index=b[0]&3u,weight=index==2?2u:1u;
     unsigned red,green,blue;
     if(index<2){uint16_t pixel=index?d:a;red=(pixel>>11)&31u;green=(pixel>>5)&63u;blue=pixel&31u;}
     else {red=(((a>>11)&31u)*weight+((d>>11)&31u)*(3-weight))/3;
      green=(((a>>5)&63u)*weight+((d>>5)&63u)*(3-weight))/3;
      blue=((a&31u)*weight+(d&31u)*(3-weight))/3;}
     packed=red<<19|green<<10|blue<<3;
    }else if(t->sample.kind==SSX3_GAME_TEXTURE_BC3){
     /* Source 1D3240's BC3 branch retains its initial integer Y, zero
      * at this first texel center. This is not decoded GPU BC3 color. */
     packed=0;
    }else continue;
    float got[4];float u=0.5f/(float)t->sample.width,v=0.5f/(float)t->sample.height;
    error=ssx3_player_renderer_sample_texture(r,selector,u,v,got);if(error)break;
    for(unsigned c=0;c<3;c++)
     if(fabsf(got[c+1]-(float)((packed>>(16-8*c))&255u)/255.0f)>0.00001f)error=EIO;
    if(got[0]!=1.0f)error=EIO;
    sampled=1;break;
   }
   if(!error&&!sampled)error=ENODATA;
    if(!error)error=ssx3_test_player_animation_join(player,characters,mode,files,priority,r->owner->world);
    if(!error)error=check_player_pose(player,scene,r->owner->world);
   if(!error)error=ssx3_player_load_adopt_scene(player);
   if(!error&&!ssx3_menu_particles_resolve_bones(player->attached_effects.collection))error=EIO;
  }
 if(error)fprintf(stderr,"Player scene/pose fixture: error=%d load=%d scene_stage=%u scene_error=%d renderer_error=%d meshes=%zu\n",
  error,player->load_state,load->stage,load->failure,r->native_error,load->scene?load->scene->mesh_backing_count:0);
 if(error)for(size_t i=0;i<load->assets.model_count+load->assets.texture_count&&i<10;i++){
  struct ssx3_player_asset_path *asset=&load->assets.records[i];int ready=0;
  struct ssx3_native_file_result result={0};
  int polled=asset->operation?ssx3_native_async_file_poll(asset->operation,&ready,&result):0;
  fprintf(stderr,"Player asset: %s phase=%u bytes=%zu attach=%zu/%zu poll=%d ready=%d status=%d errno=%d cancelled=%d\n",
   asset->path,asset->phase,asset->bytes,asset->attach_detail,asset->attach_part,polled,ready,result.status,result.native_error,result.cancelled);
 }
 return error;
}
/* Change the actual menu selection and reuse the same scene/animation/file
 * owners. Every readiness flag and draw comes from production operations. */
static int check_character_switching(struct ssx3_native_first_state *state,
 struct ssx3_command_banks *banks,struct ssx3_renderer_process *render)
{
 static const int32_t order[10]={4,0,8,5,9,6,7,3,2,1};
 struct ssx3_native_first_state_process *p=state->process;
 struct ssx3_ui_context *context=ssx3_fe_character_select_context(state->character_select);
 struct ssx3_ui_object *object=context&&context->first_screen?
  ssx3_ui_graph_find(&context->first_screen->graph,ssx3_ui_name_id("Menu")):NULL;
 if(!object||!object->definition||object->definition->node_kind!=3)return EINVAL;
 struct ssx3_ui_menu *menu=(struct ssx3_ui_menu *)object;
 for(unsigned choice=1;choice<=10;choice++){
  unsigned index=choice%10;int32_t group=order[index];int error=0,ready=0;
  if(!ssx3_ui_menu_select_index(menu,(unsigned char)index,&error))return error?error:EIO;
  struct ssx3_menu_actor *actor=&state->actors[0];
  if(actor->requested_asset_group!=group&&actor->asset_group!=group){
   fprintf(stderr,"character switch request not published: menu=%u group=%d\n",index,group);return EIO;}
  for(unsigned attempt=0;attempt<5000;attempt++){
   int pump=0;if(!ssx3_native_file_pump_actor(p->files,&pump))return pump?pump:EIO;
   ssx3_native_renderer_frame(p->renderer,banks);
   if(ssx3_renderer_has_error(p->renderer))return p->renderer->native_error?p->renderer->native_error:EIO;
   if(!ssx3_scene_asset_poll(&state->scene_assets,p->files,NULL,p->file_priority))
    return state->scene_assets.last_failure.native_error?state->scene_assets.last_failure.native_error:EIO;
   if(!ssx3_fe_character_select_update_pose(state->character_select,&error))return error?error:EIO;
   error=ssx3_native_first_state_update_actors(state);if(error)return error;
   if(actor->asset_group==group&&actor->state_flags[0]&&actor->state_flags[1]&&
      actor->state_flags[2]&&actor->state_flags[3]&&actor->effects_visible&&actor->draw_visible){
    unsigned bank=(unsigned)(p->renderer->frame_number%2);if(bank>1)return EINVAL;
    size_t before=banks->bank[bank].used;
    error=ssx3_native_first_state_draw_actors(state,render);if(error)return error;
    if(banks->bank[bank].used<=before)return EIO;
    for(unsigned frame=0;frame<2;frame++){
     ssx3_native_renderer_frame(p->renderer,banks);
     if(ssx3_renderer_has_error(p->renderer))return p->renderer->native_error?p->renderer->native_error:EIO;
    }
    ready=1;break;
   }
   struct timespec delay={0,1000000};if(nanosleep(&delay,NULL))return errno;
  }
  if(!ready){fprintf(stderr,"character switch timeout: menu=%u group=%d\n",index,group);return ETIMEDOUT;}
 }
 return 0;
}
int ssx3_test_character_actor(struct ssx3_native_first_state *state,struct ssx3_command_banks *banks,
 int (*check_composite)(struct ssx3_native_first_state *,struct ssx3_renderer_process *,struct ssx3_native_file_provider *,void *),void *context,int score_scope)
{
 if(!state||!state->process||!state->process->renderer||!state->process->renderer->owner||
    !state->process->files||!state->process->file_priority||!banks)return EINVAL;
 struct ssx3_native_first_state_process *p=state->process;
 int32_t selected_group=state->actors[0].requested_asset_group;
 if(p->animation||p->lookup||p->published_scene_manager||state->scene_constructed||state->effect_constructed||
    selected_group<0||selected_group>=10||(!score_scope&&selected_group!=4)||state->actors[0].asset_category!=0)return EINVAL;
 struct ssx3_animation_runtime animation={0};struct ssx3_native_file_provider *models=NULL,*rewards=NULL;
 static const char *const character_paths[]={"data/char/mobytxx.big","data/char/kaoritxx.big",
  "data/char/allegtxx.big","data/char/mactxx.big","data/char/zoetxx.big",
  "data/char/grifftxx.big","data/char/elisetxx.big","data/char/natetxx.big",
  "data/char/psymotxx.big","data/char/viggotxx.big","data/char/othertxx.big"};
 struct ssx3_native_file_provider *character_archives[11]={0};
 struct ssx3_scene_light_palette_file palette={0};
 struct ssx3_scene_light_palette_file *previous_palette=p->light_palette;
 int palette_owned=0,draw_attempted=0;
 struct ssx3_mesh_root_owner *old_root=NULL,*new_root=NULL;
 struct ssx3_native_file_request q={.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={.path="data/char/mdlxbx.big",.prefix="data/char/mdlxbx.big"}};
 int error=0;const char *stage="model archive";enum ssx3_animation_runtime_result result;
 error=character_file_job(p->files,&q);if(q.result.status==SSX3_NATIVE_FILE_OK)models=q.result.provider;
 if(error||!models){if(!error)error=EIO;goto done;}
 stage="character texture archives";
 for(unsigned i=0;i<11;i++){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
   .input.mount={character_paths[i],character_paths[i]}};
  error=character_file_job(p->files,&q);if(q.result.provider)character_archives[i]=q.result.provider;
  if(error||!character_archives[i]){if(!error)error=EIO;goto done;}
 }
 stage="reward archive";
 q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_MOUNT_BIGF,.priority=100,
  .input.mount={"data/char/rwrdxbx.big","data/char/rwrdxbx.big"}};
 error=character_file_job(p->files,&q);if(q.result.provider)rewards=q.result.provider;
 if(error||!rewards){if(!error)error=EIO;goto done;}
 stage="scene owner";
 if(ssx3_native_first_state_scene_construct(state)!=SSX3_SCENE_LOOKUP_OK){error=EIO;goto done;}
 stage="particle effects";
 if(!ssx3_native_first_state_effect_construct(state)){error=EIO;goto done;}
 stage="animation selection";result=ssx3_animation_runtime_open_selection(&animation);
 if(result!=SSX3_ANIMATION_RUNTIME_OK){error=animation_error(&animation,result);goto done;}
 stage="animation mapping";result=ssx3_animation_runtime_open_mapping(&animation);
 if(result!=SSX3_ANIMATION_RUNTIME_OK){error=animation_error(&animation,result);goto done;}
 stage="animation registry";result=ssx3_animation_runtime_open_registry(&animation);
 if(result!=SSX3_ANIMATION_RUNTIME_OK){error=animation_error(&animation,result);goto done;}
 p->animation=&animation;
 stage="real front-end animation";result=ssx3_animation_runtime_load_front_end(&animation,p->files,p->file_priority);
 if(result!=SSX3_ANIMATION_RUNTIME_OK){error=animation_error(&animation,result);goto done;}
 stage="real lighting palette";
 if(!previous_palette){palette_owned=1;p->light_palette=&palette;
  if(!ssx3_scene_light_palette_file_open(&palette,p->files,*p->file_priority)){error=EIO;goto done;}}
 stage="Player scene, shadow, sampler and metrics";
 stage="real group-4 load and pose";
 for(unsigned i=0;i<5000;i++){
  int pump=0;if(!ssx3_native_file_pump_actor(p->files,&pump)){error=pump?pump:EIO;break;}
  ssx3_native_renderer_frame(p->renderer,banks);
  if(ssx3_renderer_has_error(p->renderer)){error=p->renderer->native_error?p->renderer->native_error:EIO;break;}
  if(!ssx3_scene_asset_poll(&state->scene_assets,p->files,NULL,p->file_priority)){
   error=state->scene_assets.last_failure.native_error?state->scene_assets.last_failure.native_error:EIO;break;}
  /* The real UI model operation observes the previous actor readiness, then
   * the same production pair update advances loading/animation/particles. */
  if(!ssx3_fe_character_select_update_pose(state->character_select,&error)){if(!error)error=EIO;break;}
  error=ssx3_native_first_state_update_actors(state);if(error)break;
  struct ssx3_menu_actor *actor=&state->actors[0];
  if(actor->asset_group==selected_group&&actor->state_flags[0]&&actor->state_flags[1]&&actor->state_flags[2]&&actor->state_flags[3]&&actor->effects_visible&&actor->draw_visible){
   if(!actor->scene||!actor->lifetime||!actor->animation||!actor->pose_bones_resolved||!actor->draw_visible||!actor->effects_visible){error=EIO;break;}
   struct ssx3_renderer_process *render=p->process_context&&p->process_context->startup?p->process_context->startup->renderer_process:NULL;
   if(!render||render->renderer!=p->renderer_owner){error=EINVAL;break;}
   if(score_scope){stage="actual scoring Player owner";
    if(!check_composite){error=EINVAL;break;}
    error=check_composite(state,render,rewards,context);goto done;
   }
   ssx3_native_game_camera_update_view(&state->camera,p->renderer->owner->world->game_camera_basis);
   stage="real frontend actor draw";draw_attempted=1;
   unsigned bank=(unsigned)(p->renderer->frame_number%2);
   if(bank>1){error=EINVAL;break;}
   size_t queued_before=banks->bank[bank].used;
   error=ssx3_native_first_state_draw_actors(state,render);
   if(error)break;
   if(banks->bank[bank].used<=queued_before){error=EIO;break;}
   /* Use the same last group/variant whose real draw produced the live
    * palette, and enqueue the real secondary consumer as well. */
   struct ssx3_native_mesh *secondary=NULL;struct ssx3_menu_mesh_scene_group *secondary_group=NULL;
   for(size_t g=0;g<actor->scene->group_count;g++){
    struct ssx3_menu_mesh_scene_group *group=&actor->scene->groups[g];
    size_t variant=actor->scene->separate_variants?group->selected_variant:0;
    if(group->draw_enabled[0]&&variant<group->pass_count[0]&&group->passes[0]&&group->passes[0][variant].mesh.ready)
     {secondary=&group->passes[0][variant].mesh.mesh;secondary_group=group;}
   }
   if(!secondary||secondary->part_count<=0){error=EIO;break;}
   static const float draw_vector[4]={1.0f,1.0f,1.0f,1.0f};
   queued_before=banks->bank[bank].used;
   struct ssx3_menu_pose_snapshot *pose=ssx3_menu_scene_pose_borrow(actor->scene);
   if(!pose||!secondary_group||secondary_group->morph_weight_count<0||secondary_group->first_weight>pose->weight_count||
      (size_t)secondary_group->morph_weight_count>pose->weight_count-secondary_group->first_weight){ssx3_menu_scene_pose_release(&pose);error=EIO;break;}
   ssx3_native_produce_mesh_secondary(p->renderer,banks,actor->lifetime,secondary,pose->weights+secondary_group->first_weight,
    (size_t)secondary_group->morph_weight_count,draw_vector);
   ssx3_menu_scene_pose_release(&pose);
   if(ssx3_renderer_has_error(p->renderer)||banks->bank[bank].used<=queued_before){error=p->renderer->native_error?p->renderer->native_error:EIO;break;}
   stage="old root ownership";
   if(!ssx3_renderer_frame_lock(p->renderer)){error=EIO;break;}
   int preserved=ssx3_command_bank_preserve_root(banks,bank,&old_root);
   int unlocked=ssx3_renderer_frame_unlock(p->renderer);
   if(!preserved||!unlocked||!old_root){error=EIO;break;}
   /* Real frames consume the initial commands and rotate away their root. */
   for(unsigned frame=0;frame<2;frame++){ssx3_native_renderer_frame(p->renderer,banks);
    if(ssx3_renderer_has_error(p->renderer)){error=p->renderer->native_error?p->renderer->native_error:EIO;break;}}
   if(error)break;
   stage="new root identity";
   unsigned live=(unsigned)(p->renderer->frame_number%2);
   if(live>1){error=EINVAL;break;}
   size_t before=banks->bank[live].used;
   error=ssx3_native_first_state_draw_actors(state,render);if(error)break;
   size_t queued=banks->bank[live].used;
   if(queued<=before){error=EIO;break;}
   if(!ssx3_renderer_frame_lock(p->renderer)){error=EIO;break;}
   preserved=ssx3_command_bank_preserve_root(banks,live,&new_root);
   if(preserved&&new_root&&new_root!=old_root){
    ssx3_command_bank_discard_preserved(banks,old_root);old_root=NULL;
    if(banks->bank[live].root_owner!=new_root||banks->bank[live].used!=queued)error=EIO;
    if(ssx3_command_banks_destroy(banks)){fprintf(stderr,"character fixture destroyed borrowed root\n");_Exit(1);}
    if(ssx3_command_banks_abandon(banks)){fprintf(stderr,"character fixture abandoned borrowed root\n");_Exit(1);}
   }else error=EIO;
   if(!error){ssx3_command_bank_release_preserved(banks,new_root);new_root=NULL;}
   unlocked=ssx3_renderer_frame_unlock(p->renderer);
   if(!unlocked&&!error)error=EIO;
   if(error)break;
   /* Execute the replacement root and its real GPU work before teardown. */
   for(unsigned frame=0;frame<2;frame++){ssx3_native_renderer_frame(p->renderer,banks);
    if(ssx3_renderer_has_error(p->renderer)){error=p->renderer->native_error?p->renderer->native_error:EIO;break;}}
   if(!error){stage="all-character menu selection/replacement";error=check_character_switching(state,banks,render);}
   if(!error){
    stage="derived particle actual preset and queued ownership";
    struct ssx3_native_game_scheduler *scheduler=p->renderer->owner->world->scheduler;
    uint32_t frequency=scheduler?ssx3_native_game_scheduler_frequency(scheduler):0;
    if(!frequency)error=EINVAL;
    else {
     float rate=ssx3_native_original_u32_f32(frequency);
     error=ssx3_test_derived_particle(state,render,ssx3_native_original_div_f32(1.0f,rate));
    }
   }
   static int wake_checked;
   if(!error&&!wake_checked){stage="native Player wake/material/strip ownership";error=ssx3_test_player_wake(state,render);if(!error)wake_checked=1;}
   if(!error&&check_composite){stage="actual frontend model visibility";error=check_composite(state,render,rewards,context);}
   goto done;
  }
  struct timespec delay={0,1000000};if(nanosleep(&delay,NULL)){error=errno;break;}
 }
 if(!error)error=ETIMEDOUT;
done:
 if(old_root||new_root){
  if(!ssx3_renderer_frame_lock(p->renderer)){fprintf(stderr,"character fixture retained root operations\n");_Exit(1);}
  if(old_root){ssx3_command_bank_release_preserved(banks,old_root);old_root=NULL;}
  if(new_root){ssx3_command_bank_release_preserved(banks,new_root);new_root=NULL;}
  if(!ssx3_renderer_frame_unlock(p->renderer)){fprintf(stderr,"character fixture root unlock failed\n");_Exit(1);}
 }
 if(error)fprintf(stderr,"character actor fixture: stage=%s error=%d group=%d flags=%u/%u/%u/%u renderer=%d asset=%d\n",stage,error,state->actors[0].asset_group,state->actors[0].state_flags[0],state->actors[0].state_flags[1],state->actors[0].state_flags[2],state->actors[0].state_flags[3],p->renderer->native_error,state->scene_assets.last_failure.native_error);
 /* The actual GPU work must be retired before dropping both bank roots. */
 if(draw_attempted){
  if(ssx3_renderer_has_error(p->renderer)||!ssx3_renderer_frame_lock(p->renderer)){fprintf(stderr,"character fixture retained renderer work\n");_Exit(1);}
  int retired=ssx3_command_bank_reset(banks,0)&&ssx3_command_bank_reset(banks,1);
  int unlocked=ssx3_renderer_frame_unlock(p->renderer);
  if(!retired||!unlocked){fprintf(stderr,"character fixture retained command banks\n");_Exit(1);}
 }
 if(palette_owned){if(!ssx3_scene_light_palette_file_close(&palette,p->files)){fprintf(stderr,"character fixture retained palette\n");_Exit(1);}p->light_palette=previous_palette;}
 /* 82390 releases the actual actor before scene assets and animation bank. */
 if(state->scene_constructed){
  for(unsigned player=0;player<2;player++)
   if(!ssx3_menu_actor_stop(&state->actors[player],p->renderer)){fprintf(stderr,"character fixture retained actor %u\n",player);_Exit(1);}
  if(!ssx3_native_first_state_scene_destruct(state)){fprintf(stderr,"character fixture retained scene assets\n");_Exit(1);}
 }
 if(animation.front_end.bank||animation.front_end.file.file||animation.front_end.file.bytes||animation.front_end.archive_request_live){
  result=ssx3_animation_runtime_unload_front_end(&animation,p->files);if(result!=SSX3_ANIMATION_RUNTIME_OK){fprintf(stderr,"character fixture retained animation bank: %d\n",result);_Exit(1);}
 }
 if(animation.front_end.archive||animation.front_end.archive_request_live){result=ssx3_animation_runtime_cleanup_archive(&animation,p->files);if(result!=SSX3_ANIMATION_RUNTIME_OK){fprintf(stderr,"character fixture retained animation archive: %d\n",result);_Exit(1);}}
 static int gameplay_animation_checked;
 if(!error&&!gameplay_animation_checked){
  error=ssx3_test_gameplay_animation_source(&animation,p->files,p->file_priority);
  if(!error)gameplay_animation_checked=1;
 }
 if(animation.registry&&ssx3_animation_runtime_close_registry(&animation)!=SSX3_ANIMATION_RUNTIME_OK){fprintf(stderr,"character fixture retained animation registry\n");_Exit(1);}
 if(animation.mapping&&ssx3_animation_runtime_close_mapping(&animation)!=SSX3_ANIMATION_RUNTIME_OK){fprintf(stderr,"character fixture retained animation mapping\n");_Exit(1);}
 ssx3_animation_runtime_close_selection(&animation);p->animation=NULL;
 if(state->effect_result||state->effect_constructed){int e=0;if(!ssx3_native_first_state_effect_destroy(state,&e)){fprintf(stderr,"character fixture retained particle effects: %d\n",e);_Exit(1);}}
 if(rewards){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={rewards}};
  int e=character_file_job(p->files,&q);if(!error)error=e;
  if(q.input.unmount.provider){fprintf(stderr,"character fixture retained reward archive\n");_Exit(1);}}
 if(models){q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={models}};
  int e=character_file_job(p->files,&q);if(!error)error=e;if(q.input.unmount.provider){fprintf(stderr,"character fixture retained model archive\n");_Exit(1);}}
 for(unsigned i=0;i<11;i++)if(character_archives[i]){
  q=(struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT,.priority=100,.input.unmount={character_archives[i]}};
  int e=character_file_job(p->files,&q);if(!error)error=e;
  if(q.input.unmount.provider){fprintf(stderr,"character fixture retained texture archive %u\n",i);_Exit(1);}
 }
 return error;
}
