/* Runs under the existing real Rider, input, scene, and renderer owners. */
#include "frontend/lodge/rewards_room.h"
#include "frontend/menus/gallery.h"
#include "frontend/lodge/reward_preview.h"
#include "frontend/lodge/rewards_data.h"
#include "frontend/riders/character_setup.h"
#include "frontend/menus/bonus.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "scene/assets/poll.h"
#include "services/io/file_channel.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/input.h"
#include "frontend/ui/update.h"
#include "frontend/ui/render.h"
#include "frontend/ui/context_registration.h"
#include "services/game/game_action_owner.h"
#include "rendering/startup/graphics_owner.h"
#include "rendering/textures/texture_table.h"
#include "rendering/commands/strip_producer.h"
#include <string.h>
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
int ssx3_test_fe_wait_active(struct ssx3_native_first_state *,struct ssx3_ui_context *);
static int tick(struct ssx3_native_first_state *s,struct ssx3_command_banks *banks,struct ssx3_renderer_process *r)
{
 int error=0;if(!ssx3_native_file_pump_actor(s->process->files,&error))return error?error:EIO;
 if(!ssx3_scene_asset_poll(&s->scene_assets,s->process->files,NULL,s->process->file_priority))return EIO;
 struct ssx3_native_ui_controller *controllers[4]={0};struct ssx3_native_ui_input input={.controllers=s->process->actions?s->process->actions->controller_slots:controllers};
 if(ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)return error?error:EIO;
 if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&r->view))return s->process->renderer->native_error?s->process->renderer->native_error:EIO;
 ssx3_native_renderer_frame(s->process->renderer,banks);return ssx3_renderer_has_error(s->process->renderer)?s->process->renderer->native_error?s->process->renderer->native_error:EIO:0;
}
/* Exercise the real generic strip consumer across dynamic selector reuse.
 * Both images and both frames are actual renderer work; the last binding
 * establishes which retained image each command consumed. */
static int texture_reuse(struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 static const unsigned char red[16]={255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255};
 static const unsigned char green[16]={0,255,0,255,0,255,0,255,0,255,0,255,0,255,0,255};
 struct ssx3_vk_image_level level={.rgba=red,.width=2,.height=2,.bytes=16,.row_stride=8};
 struct ssx3_texture_load_outcome outcome;int32_t first=-1,second=-1;int error=0;
 struct ssx3_mesh_root_owner *held=NULL;
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r))return EIO;}
 struct ssx3_render_state saved=*r->current_draw_state;
 const struct ssx3_native_strip_vertex v[4]={
  {.u=0,.v=0,.red=128,.green=128,.blue=128,.alpha=128,.position={10,10,0}},
  {.u=1,.v=0,.red=128,.green=128,.blue=128,.alpha=128,.position={20,10,0}},
  {.u=0,.v=1,.red=128,.green=128,.blue=128,.alpha=128,.position={10,20,0}},
  {.u=1,.v=1,.red=128,.green=128,.blue=128,.alpha=128,.position={20,20,0}}};
 if(!ssx3_renderer_texture_create_rgba(r,-1,2,2,1,SSX3_GAME_TEXTURE_RGBA8,VK_IMAGE_USAGE_SAMPLED_BIT,&level,&first,&outcome)){error=EIO;goto done;}
 struct ssx3_native_texture *old=r->textures.entry[first]->image;
 r->current_draw_state->flags|=3u;r->current_draw_state->texture_id[0]=first;
 unsigned bank=(unsigned)(r->frame_number%2);size_t before=banks->bank[bank].used;
 ssx3_native_produce_strip(r,banks,4,v);if(ssx3_renderer_has_error(r)||banks->bank[bank].used!=before+1){error=EIO;goto done;}
 if(!ssx3_renderer_texture_remove(r,(unsigned)first)){error=EIO;goto done;}first=-1;
 level.rgba=green;
 if(!ssx3_renderer_texture_create_rgba(r,-1,2,2,1,SSX3_GAME_TEXTURE_RGBA8,VK_IMAGE_USAGE_SAMPLED_BIT,&level,&second,&outcome)){error=EIO;goto done;}
 if(r->current_draw_state->texture_id[0]!=second||r->textures.entry[second]->image==old){error=EIO;goto done;}
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r)){error=EIO;goto done;}}
 if(r->graphics->bound_texture[0]!=old){error=EIO;goto done;}
 r->current_draw_state->flags|=3u;r->current_draw_state->texture_id[0]=second;
 bank=(unsigned)(r->frame_number%2);before=banks->bank[bank].used;
 ssx3_native_produce_strip(r,banks,4,v);if(ssx3_renderer_has_error(r)||banks->bank[bank].used!=before+1){error=EIO;goto done;}
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r)){error=EIO;goto done;}}
 if(r->graphics->bound_texture[0]!=r->textures.entry[second]->image){error=EIO;goto done;}
 /* Admit one more real strip, then discard its actual unexecuted bank root. */
 r->current_draw_state->flags|=3u;r->current_draw_state->texture_id[0]=second;
 bank=(unsigned)(r->frame_number%2);before=banks->bank[bank].used;
 ssx3_native_produce_strip(r,banks,4,v);if(ssx3_renderer_has_error(r)||banks->bank[bank].used!=before+1){error=EIO;goto done;}
 struct ssx3_game_texture *discarded=r->textures.entry[second];
 if(!ssx3_renderer_texture_remove(r,(unsigned)second)){error=EIO;goto done;}second=-1;
 if(!discarded->command_readers||!ssx3_command_bank_preserve_root(banks,bank,&held)||!held){error=EIO;goto done;}
 if(!ssx3_command_bank_reset(banks,bank)){error=EIO;goto done;}
 ssx3_command_bank_release_preserved(banks,held);held=NULL;
 if(discarded->command_readers){error=EIO;goto done;}
 ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r)){error=EIO;goto done;}
done:
 if(held)ssx3_command_bank_release_preserved(banks,held);
 *r->current_draw_state=saved;
 if(first>=0&&r->textures.entry[first]&&!ssx3_renderer_texture_remove(r,(unsigned)first)&&!error)error=EIO;
 if(second>=0&&r->textures.entry[second]&&!ssx3_renderer_texture_remove(r,(unsigned)second)&&!error)error=EIO;
 return error;
}
static int action_command(struct ssx3_ui_context *context,unsigned command,int *error)
{
 if(!context||!context->first_screen){*error=EINVAL;return 0;}
 for(size_t i=0;i<context->first_screen->graph.count;i++){struct ssx3_ui_object *v=context->first_screen->graph.objects[i];
  if(!v||v->command!=command||!v->parent||!v->parent->definition||v->parent->definition->node_kind!=3)continue;
  struct ssx3_ui_menu *m=(void *)v->parent;unsigned index=0;struct ssx3_ui_object *n=m->group.first;while(n&&n!=v){n=n->next;index++;}
  if(n&&index<=255)return ssx3_ui_menu_select_index(m,(uint8_t)index,error)&&ssx3_ui_menu_action(m,0,error);
 }
 *error=ENODATA;return 0;
}
static int named_confirm(struct ssx3_ui_context *c,const char *name,int *error)
{
 struct ssx3_ui_object *v=c&&c->first_screen?ssx3_ui_graph_find(&c->first_screen->graph,ssx3_ui_name_id(name)):NULL;
 if(!v||!v->parent||!v->parent->definition||v->parent->definition->node_kind!=3){*error=EINVAL;return 0;}
 struct ssx3_ui_menu *m=(void *)v->parent;unsigned index=0;struct ssx3_ui_object *n=m->group.first;
 while(n&&n!=v){n=n->next;index++;}if(!n||index>255){*error=EINVAL;return 0;}
 return ssx3_ui_menu_select_index(m,(uint8_t)index,error)&&ssx3_ui_menu_action(m,0,error);
}
/* Actual purchase-mode constructor arguments are a component input, as in the
 * Equipment fixture. This does not claim that the Lodge caller is connected. */
static int purchase_poster(struct ssx3_native_first_state *s,struct ssx3_ui_context **room,
 struct ssx3_character_process *c,unsigned player,unsigned character,
 struct ssx3_command_banks *banks,struct ssx3_renderer_process *render)
{
 int error=0,unlocked=0;int32_t price=0,peak=0;uint32_t filter=0;
 if(!ssx3_fe_rewards_item(c,player,character,3,0,&unlocked,&price,&peak,&error)||
    !ssx3_game_services_equipment_filter_value(s->process->services,player,&filter,&error))return error?error:EIO;
 int allowed=(filter==19||filter==20)?2:filter==21?3:1;
 if(unlocked||price<1||peak!=allowed)return ENODATA;
 if(!ssx3_native_first_state_destroy_context(s,*room))return EBUSY;*room=NULL;
 if(!ssx3_fe_gallery_construct(&s->gallery_context,s,(uint8_t)player,3,1,&error))return error?error:EIO;
 struct ssx3_fe_gallery *g=s->gallery_context;struct ssx3_ui_context *base=ssx3_fe_gallery_ui(g);
 if(ssx3_ui_engine_register_primary(s->ui_engine,base)!=SSX3_UI_ENGINE_OK)return EIO;
 if((error=ssx3_test_fe_wait_active(s,base)))return error;
 struct timespec delay={0,1000000};
 for(unsigned i=0;!ssx3_fe_gallery_ready(g);i++){
  if(i==5000)return ETIMEDOUT;if((error=tick(s,banks,render)))return error;
  if(nanosleep(&delay,NULL))return errno;
 }
 for(unsigned i=0;i<2;i++)if((error=tick(s,banks,render)))return error;
 for(unsigned accepted=0;accepted<2;accepted++){
  if(!ssx3_fe_gallery_choose_current(g,&error))return error?error:EIO;
  struct ssx3_ui_context *modal=s->ui_engine->first_primary_context;
  if(!modal||modal==base||modal->identity!=7||modal->parent!=base)return EIO;
  if((error=ssx3_test_fe_wait_active(s,modal)))return error;
  if(!named_confirm(modal,accepted?"yes":"no",&error))return error?error:EIO;
  if((error=ssx3_test_fe_wait_active(s,base)))return error;
  int32_t actual_price=0,actual_peak=0;
  if(!ssx3_fe_rewards_item(c,player,character,3,0,&unlocked,&actual_price,&actual_peak,&error))return error?error:EIO;
  if(unlocked!=(int)accepted||c->profiles[player][character].progress[0]!=(uint32_t)(1000000-(accepted?price:0)))return EIO;
 }
 for(unsigned i=0;i<2;i++)if((error=tick(s,banks,render)))return error;
 if(!ssx3_fe_gallery_back(g,&error))return error?error:EIO;
 *room=ssx3_fe_rewards_room_ui(s->rewards_room_context);
 if(!*room)return EIO;return ssx3_test_fe_wait_active(s,*room);
}
/* The caller retains the real rwrdxbx.big provider through failure cleanup.
 * The real profile supplies explicit isolated inputs. Its poster unlock is
 * produced by the real buy modal; other positive preview inputs are produced
 * by the actual reward operation. Original fields are restored at the end.
 * No controller sample or completion is manufactured. */
int ssx3_test_fe_rewards(struct ssx3_native_first_state *s,struct ssx3_ui_context **rider,struct ssx3_command_banks *banks,struct ssx3_renderer_process *render,struct ssx3_native_file_provider *archive)
{
 if(!s||!s->process||!rider||!*rider||(*rider)->identity!=13||!(*rider)->registered||!banks||!render||!archive||s->rewards_room_context||s->gallery_context)return EINVAL;
 int error=0,saved=0;uint32_t saved_detail[20],saved_credit=0;const char *stage="profile";
 unsigned player=(uint8_t)(*rider)->equipment_category;struct ssx3_character_process *characters=NULL;int32_t character=-1;
 if(player>=2||!ssx3_game_services_characters(s->process->services,&characters,&error)||!ssx3_game_services_current_character(s->process->services,player,&character,&error)||character<0||character>=10){if(!error)error=EINVAL;goto done;}
 memcpy(saved_detail,characters->profiles[player][character].detail,sizeof saved_detail);
 saved_credit=characters->profiles[player][character].progress[0];saved=1;
 characters->profiles[player][character].progress[0]=1000000;
 characters->profiles[player][character].detail[0]&=~UINT32_C(1);
 stage="Rider to Rewards";if((error=ssx3_test_fe_wait_active(s,*rider)))goto done;if(!action_command(*rider,5,&error))goto done;
 struct ssx3_ui_context *room=ssx3_fe_rewards_room_ui(s->rewards_room_context);if(!room||!room->registered||room->identity!=46){error=EIO;goto done;}*rider=NULL;
 if((error=ssx3_test_fe_wait_active(s,room)))goto done;
 stage="actual reward purchase No/Yes and debit/unlock";
 if((error=purchase_poster(s,&room,characters,player,(unsigned)character,banks,render)))goto done;
 stage="queued texture selector reuse";if((error=texture_reuse(s->process->renderer,banks)))goto done;
 for(unsigned kind=3;kind<=8;kind++){
  /* Positive viewer inputs come from the real native reward mutation, not
   * substituted gallery decisions or a fabricated image/movie completion. */
  if(kind>=4&&kind<=7&&characters->rewards.categories[kind].count){
   int32_t remaining=0;if(!ssx3_fe_rewards_purchase(characters,player,(unsigned)character,kind,0,&remaining,&error))goto done;
  }
  stage="Rewards to actual gallery";if(!action_command(room,kind,&error))goto done;
  struct ssx3_fe_gallery *gallery=s->gallery_context;struct ssx3_ui_context *g=ssx3_fe_gallery_ui(gallery);
  if(!g||!g->registered||g->identity!=47){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,g)))goto done;
  struct timespec delay={0,1000000};unsigned i;stage="actual icon load and GPU";
  for(i=0;i<5000&&!ssx3_fe_gallery_ready(gallery);i++){if((error=tick(s,banks,render)))goto done;if(nanosleep(&delay,NULL)){error=errno;goto done;}}
  if(!ssx3_fe_gallery_ready(gallery)){error=ETIMEDOUT;goto done;}
  for(i=0;i<2;i++)if((error=tick(s,banks,render)))goto done;
  /* Actual first-item selection follows the real profile decision. */
  if(characters->rewards.categories[kind].count){int unlocked=0;int32_t price=0,peak=0;
   if(!ssx3_fe_rewards_item(characters,player,(unsigned)character,kind,0,&unlocked,&price,&peak,&error)||!ssx3_fe_gallery_choose_current(gallery,&error))goto done;
   if(unlocked&&kind!=8){if(kind==6){struct ssx3_fe_video *video=s->video_context;struct ssx3_ui_context *v=ssx3_fe_video_ui(video);
      if(!v||!v->registered){error=EIO;goto done;}
      /* Authenticated video6 owns a movie and may have no LUI screen. Wait
       * for its real activation, pumping actual UI/movie/GPU work. */
      stage="actual video activation";
      for(i=0;i<5000;i++){
       if(v->registered&&(v->state_flags&0x20u)&&((v->state_flags>>8)&63u)==5u)break;
       if((error=tick(s,banks,render)))goto done;if(nanosleep(&delay,NULL)){error=errno;goto done;}}
      if(i==5000){error=ETIMEDOUT;goto done;}
      for(i=0;i<2;i++)if((error=tick(s,banks,render)))goto done;int consumed=0;if(!ssx3_fe_video_request_skip(video,&consumed)||!consumed){error=EIO;goto done;}
     }else {struct ssx3_fe_reward_preview *preview=ssx3_fe_gallery_preview(gallery);struct ssx3_ui_context *v=ssx3_fe_reward_preview_ui(preview);
      if(!v||!v->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,v)))goto done;
      for(i=0;i<5000&&!ssx3_fe_reward_preview_ready(preview);i++){if((error=tick(s,banks,render)))goto done;if(nanosleep(&delay,NULL)){error=errno;goto done;}}
      if(!ssx3_fe_reward_preview_ready(preview)){error=ETIMEDOUT;goto done;}
      for(i=0;i<2;i++)if((error=tick(s,banks,render)))goto done;if(!ssx3_fe_reward_preview_back(preview,&error))goto done;}
    for(i=0;i<5000;i++){
     if(g->registered&&(g->state_flags&0x20u)&&((g->state_flags>>8)&63u)==5u)break;
     if((error=tick(s,banks,render)))goto done;if(nanosleep(&delay,NULL)){error=errno;goto done;}}
    if(i==5000){error=ETIMEDOUT;goto done;}}
  }
  for(i=0;i<2;i++)if((error=tick(s,banks,render)))goto done;
  stage="actual gallery Back";if(!ssx3_fe_gallery_back(gallery,&error))goto done;
  room=ssx3_fe_rewards_room_ui(s->rewards_room_context);if(!room||!room->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,room)))goto done;
 }
 memcpy(characters->profiles[player][character].detail,saved_detail,sizeof saved_detail);
 characters->profiles[player][character].progress[0]=saved_credit;saved=0;
 stage="Rewards to Rider";{struct ssx3_ui_object *n=ssx3_ui_graph_find(&room->first_screen->graph,ssx3_ui_name_id("Menu"));
  if(!n||!n->definition||n->definition->node_kind!=3||!ssx3_ui_menu_action((void *)n,1,&error)){if(!error)error=EINVAL;goto done;}}
 *rider=ssx3_fe_character_setup_context(s->character_setup);if(!*rider||!(*rider)->registered||(*rider)->identity!=13){error=EIO;goto done;}error=ssx3_test_fe_wait_active(s,*rider);
done:
 if(error){
  fprintf(stderr,"Rewards fixture stage=%s error=%d engine=%d renderer=%d asset=%d\n",stage,error,s->ui_engine->native_error,s->process->renderer->native_error,s->scene_assets.last_failure.native_error);
  const struct ssx3_graphics *graphics=s->process->renderer->graphics;
  if(graphics&&graphics->failed)fprintf(stderr,"Rewards graphics code=%d native=%d image=%d operation=%s detail=%s\n",
   graphics->first_failure.code,graphics->first_failure.native_error,graphics->first_image_failure.status,
   graphics->first_image_failure.operation,graphics->first_image_failure.detail);
  *rider=NULL;
  if(!ssx3_native_first_state_title_context_release(s)){fprintf(stderr,"Rewards fixture retained primary owners\n");_Exit(1);}
 }
 if(saved){memcpy(characters->profiles[player][character].detail,saved_detail,sizeof saved_detail);characters->profiles[player][character].progress[0]=saved_credit;}
 if(!error)fprintf(stderr,"REWARDS_PASS actual_Rider_room_six_galleries_icons_GPU_purchase_No_Yes_debit_unlock_static_previews_movie_skip_Back_reentry_retirement\n");
 return error;
}
