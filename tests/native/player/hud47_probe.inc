#include "gameplay/hud_notice.h"
#include "gameplay/hud_draw.h"
#include "gameplay/hud_layout.h"
#include "gameplay/game_view_layout.h"
#include "services/renderer_numeric.h"
#include "gameplay/rider_award_notices.h"
#include "gameplay/gameplay_screen9.h"
#include "gameplay/gameplay_ordering.h"
#include "frontend/ui_text.h"
#include "frontend/ui_textures.h"
#include "gameplay/gameplay_viewport_effect.h"
#include "rendering/font_resource.h"
#include "frontend/ui_context_lookup.h"
#include "rendering/gameplay_actor_registry.h"
#include "gameplay/gameplay_ui_runtime.h"
#include "gameplay/gameplay_message_center.h"
#include "gameplay/gameplay_course_input.h"
#include <time.h>
struct hud47_text_driver {
 struct ssx3_fe_ui_context fe;
 struct ssx3_hud_text *text;
 struct ssx3_hud_notice *hud;
 struct ssx3_ui_context *child;
 int error;
 unsigned methods;
};
static void hud47_text_driver_draw(struct ssx3_ui_context *base,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks)
{
 struct hud47_text_driver *driver=(void *)base;
 const float position[2]={620,460},scale[2]={0x1.666666p+0f,0x1.666666p+0f},color[4]={1,1,1,1};
 if(driver->child){ssx3_fe_ui_context_draw_screens(driver->child,r,banks);return;}
 if(driver->methods==2){driver->error=ssx3_hud_notice_draw_skip(driver->hud,r,banks);return;}
 if(driver->methods==3||driver->methods==4){
  ssx3_hud_notice_draw_callback(&driver->hud->context,r,banks);
  if(ssx3_renderer_has_error(r))driver->error=r->native_error?r->native_error:EIO;return;
 }
 if(driver->methods){
  struct ssx3_hud_notice *h=driver->hud;struct ssx3_native_gameplay_state *g=h->game;
  unsigned count=g->views->active_count;const struct ssx3_hud_draw_scope scope={ssx3_hud_layouts(count),count};
  int32_t id=h->player_view_id[0];
  if(id<0||id>=g->players->player_count||id>=6||!g->players->players[id]){driver->error=ENODATA;return;}
  struct ssx3_player *player=g->players->players[id];float bounds[4];size_t before;
  if(!player->metrics||!player->metrics->hud||player->metrics->hud_count<=24||player->metrics->hud[24].kind!=52){driver->error=ENOTSUP;return;}
  enum ssx3_numeric_order meter_order=ssx3_native_original_compare_f32(h->view_activation[0].source_64,0.0f);
  const float *meter_color=meter_order==SSX3_NUM_EQUAL||meter_order==SSX3_NUM_GREATER?
   h->view_activation[0].source_54:scope.layouts[4].color;
  before=banks->bank[banks->selected].used;
  driver->error=ssx3_hud_meter_full(h,0,4,0,1.0f,meter_color,r,banks,bounds,&scope);
  if(driver->error||banks->bank[banks->selected].used<=before){if(!driver->error)driver->error=EIO;return;}
  before=banks->bank[banks->selected].used;
  driver->error=ssx3_hud_notice_draw_speed(h,0,player,r,banks,&scope);
  if(driver->error||banks->bank[banks->selected].used<=before){if(!driver->error)driver->error=EIO;return;}
  before=banks->bank[banks->selected].used;
  driver->error=ssx3_hud_notice_draw_stance_icon(h,0,player,r,banks,&scope);
  if(driver->error||banks->bank[banks->selected].used<=before){if(!driver->error)driver->error=EIO;return;}
  before=banks->bank[banks->selected].used;
  driver->error=ssx3_hud_notice_draw_clock(h,r,banks,&scope);
  if(!driver->error&&banks->bank[banks->selected].used<=before)driver->error=EIO;
  return;
 }
 driver->error=driver->hud?ssx3_hud_notice_draw_prefix(driver->hud,r,banks):
  ssx3_hud_text_draw(driver->text,r,banks,position,scale,color,1,1,28);
}
static const struct ssx3_ui_context_ops hud47_text_driver_ops={.draw=hud47_text_driver_draw};
static int hud47_text_draw_method(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 struct ssx3_hud_notice *h)
{
 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_hud_text *text=&h->text_objects[3];
 if(!render||render->renderer!=r->owner||!text->font||!text->font->constructed||text->piece_count<3)return ENODATA;
 unsigned texts=0,icons=0;
 for(unsigned i=0;i<text->piece_count;i++){
  if(text->pieces[i].text&&*text->pieces[i].text)++texts;
  if(text->pieces[i].button)++icons;
 }
 if(!texts||!icons)return ENODATA;
 float shadow[4];memcpy(shadow,text->font->style.shadow_color,sizeof shadow);
 struct ssx3_ui_engine scope;ssx3_ui_engine_construct(&scope);
 struct hud47_text_driver driver={0};ssx3_fe_ui_context_construct(&driver.fe,&scope);
 driver.fe.base.ops=&hud47_text_driver_ops;driver.text=text;
 if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK)return EINVAL;
 size_t before=banks->bank[banks->selected].used;
 int ok=ssx3_ui_engine_draw(&scope,r,banks,&render->view);
 int drew=banks->bank[banks->selected].used>before;
 ssx3_ui_context_unlink(&driver.fe.base);
 if(!ok||driver.error||ssx3_renderer_has_error(r))return driver.error?driver.error:r->native_error?r->native_error:EIO;
 if(!drew||memcmp(shadow,text->font->style.shadow_color,sizeof shadow)||
    text->font->style.scale_x!=text->font->style.base_scale_x||
    text->font->style.scale_y!=text->font->style.base_scale_y)return EIO;
 for(unsigned i=0;i<2;i++){
  ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 }
 fprintf(stderr,"HUD47_TEXT_GPU_PASS real_activated_text_object texts=%u icons=%u Original_A6C30_template_command_banks_Vulkan_two_frames font_state_restored no_natural_ready_prompt_claim\n",texts,icons);
 return 0;
}
static int player_hud47_wait_tick(struct player_speech_fixture *f,uint32_t *previous)
{
 struct ssx3_process_callbacks *callbacks=f->sound->process->callbacks;
 for(unsigned wait=0;wait<5000;wait++){
  uint32_t current=atomic_load(&callbacks->elapsed_ticks);
  if(current!=*previous){*previous=current;return 0;}
  int native=0;
  if(!ssx3_native_file_pump_actor(f->sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(callbacks,0);
  int e=atomic_load(&callbacks->error);if(e)return e;
  struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
 }
 return ETIMEDOUT;
}
static int hud47_prefix_method(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 struct ssx3_hud_notice *h)
{
 const uint16_t *text=h->text_objects[3].pieces[0].text;
 if(!text||!*text)return ENODATA;
 size_t units=0;while(units<128&&text[units])++units;if(units==128)return EOVERFLOW;
 int e=ssx3_ui_context_text_event(&h->context,12,text,1);
 if(e!=ENODATA||h->text_ready[0]||!(h->hud_flags&UINT32_C(0x20000))||h->source_944[0]!=text[0])return EIO;
 e=ssx3_rider_notice_hud_event(&h->context,13,0);if(e)return e;
 e=ssx3_ui_context_text_event(&h->context,12,text,units+1);if(e)return e;
 e=ssx3_ui_context_text_event(&h->context,14,text,units+1);if(e)return e;
 if(!h->text_ready[0]||!h->text_ready[1]||memcmp(h->source_944,text,(units+1)*sizeof *text)||
    memcmp(h->source_a48,text,(units+1)*sizeof *text))return EIO;
 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_ui_engine scope;ssx3_ui_engine_construct(&scope);
 struct hud47_text_driver driver={0};ssx3_fe_ui_context_construct(&driver.fe,&scope);
 driver.fe.base.ops=&hud47_text_driver_ops;driver.hud=h;
 if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK)return EINVAL;
 unsigned inhibited=h->inhibited;
 e=ssx3_rider_notice_hud_event(&h->context,0,0);
 size_t before=banks->bank[banks->selected].used;
 int ok=e?0:ssx3_ui_engine_draw(&scope,r,banks,&render->view);
 int drew=banks->bank[banks->selected].used>before;
 ssx3_ui_context_unlink(&driver.fe.base);
 int restore=ssx3_rider_notice_hud_event(&h->context,inhibited?0:1,0);if(!e)e=restore;
 if(!e&&(!ok||driver.error||ssx3_renderer_has_error(r)))e=driver.error?driver.error:r->native_error?r->native_error:EIO;
 if(!e&&!drew)e=EIO;
 int clear=ssx3_rider_notice_hud_event(&h->context,13,0);if(!e)e=clear;
 clear=ssx3_rider_notice_hud_event(&h->context,15,0);if(!e)e=clear;
 if(!e&&((h->hud_flags&UINT32_C(0x60000))||h->source_944[0]||h->source_a48[0]))e=EIO;
 if(e)return e;
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;}
 fprintf(stderr,"HUD47_PREFIX_GPU_PASS actual_locale_UTF16_typed_events12_14_AA4D0_background_source_inhibit_method renderer_state_camera_view_restored_Vulkan no_natural_event_writer_claim\n");
 return 0;
}
static int hud47_start_music(struct player_speech_fixture *f)
{
 int e=0,done=0;double deadline=active_draw_time()+15;
 do{
  e=ssx3_sound_gameplay_start_music(f->sound,36,&done);
  if(done||(e!=EBUSY&&e!=EAGAIN))break;
  e=active_draw_pump(f);if(e)break;if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
 }while(!done);
 if(e||!done){
  int stopped=0;int first=e?e:EBUSY;
  double end=active_draw_time()+15;
  while(!stopped){int x=ssx3_sound_countdown_music_one_abort(f->sound,&stopped);
   if(stopped||(x!=EBUSY&&x!=EAGAIN))break;
   if(active_draw_time()>end)break;x=active_draw_pump(f);if(x)break;
  }
  return first;
 }
 return 0;
}
static int hud47_race_pre_event(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_game_mode_process *mode=&g->process->game_mode;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_ui_context *child=NULL;int e=0,native=0,accepted=0,selected=0,viewport_owned=0;
 unsigned depth=f->gameplay_hud.hud.hud->inhibit_depth;
 f->stage="HUD47 actual Race selection and competitor assignment producer";
 if(!ssx3_game_services_mode_category(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_mode_event(services,0,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 e=ssx3_game_mode_select_race(mode,0,g->players,services,f->inputs.characters,f->inputs.service_data);selected=1;if(e)goto done;
 if(!g->viewport_effect){e=ssx3_native_gameplay_open_viewport_effect(g,f->world.render->renderer);viewport_owned=g->viewport_effect!=NULL;if(e)goto done;}
 f->stage="HUD47 C7E00 actual event0 selects context8 and scheduler activation";
 e=ssx3_gameplay_hud_select_state2_context(g,&child);if(e)goto done;
 if(!child){e=ENODATA;goto done;}
 uint32_t tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
 double deadline=active_draw_time()+10;
 while(((child->state_flags>>8)&63u)!=5u){
  e=player_hud47_wait_tick(f,&tick);if(e)goto done;
  native=0;
  if(ssx3_native_ui_engine_update(g->ui,f->gameplay_hud.input,&native)!=SSX3_NATIVE_UI_UPDATE_OK){e=native?native:EIO;goto done;}
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
 }
 struct ssx3_ui_screen *race_screen=child->first_screen;
 if(!race_screen){e=ENODATA;goto done;}
 const char *required[3]={"track_event","rider1","topTime"};
 for(unsigned i=0;i<3;i++){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&race_screen->graph,ssx3_ui_name_id(required[i]));
  if(!object||!object->definition||object->definition->node_kind!=7){e=ENODATA;goto done;}
  struct ssx3_ui_text *text=(void *)object;
  if(!text->text_buffer||!*text->text_buffer){e=ENODATA;goto done;}
 }

 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=g->process->startup->renderer_process;
 struct ssx3_ui_engine scope;ssx3_ui_engine_construct(&scope);
 struct hud47_text_driver driver={0};ssx3_fe_ui_context_construct(&driver.fe,&scope);
 driver.fe.base.ops=&hud47_text_driver_ops;driver.child=child;
 if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK){e=EINVAL;goto done;}
 size_t before=banks->bank[banks->selected].used;
 int ok=ssx3_ui_engine_draw(&scope,r,banks,&render->view);
 int drew=banks->bank[banks->selected].used>before;
 ssx3_ui_context_unlink(&driver.fe.base);
 if(!ok||!drew||ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;goto done;}
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;goto done;}}
 fprintf(stderr,"HUD47_RACE_PRE_EVENT_GPU_PASS actual_Race_competitor_assignments C7E00_event0_C4BE0_8_BF830_track_riders_objective_best_time_BFC40_animation_UI_scheduler_real_screens_Vulkan no_physical_navigation_or_full_HUD_draw_claim\n");
done:
 if(child){
  int closed=child->ops&&child->ops->close_screens&&child->ops->close_screens(child,&native);
  if(!closed){if(!e)e=native?native:EIO;}
  else {int x=ssx3_gameplay_screen9_retire_context(g,child);if(!e)e=x;}
 }
 if(!e&&f->gameplay_hud.hud.hud->inhibit_depth!=(int32_t)depth)e=EIO;
 if(viewport_owned){int x=ssx3_native_gameplay_close_viewport_effect(g);if(!e)e=x;}
 if(!ssx3_game_services_mode_category(services,saved.category,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_event(services,saved.event,&accepted,&native)&&!e)e=native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 {int x=ssx3_game_mode_selection_set_variant(&mode->selection,saved.variant);if(!e)e=x;}
 if(selected){int x=ssx3_game_mode_select_handler0(mode,saved.event,g->players,services,f->inputs.characters,f->inputs.service_data);if(!e)e=x;}
 return e;
}
static int hud47_rival_pre_event(struct player_speech_fixture *f,struct ssx3_command_banks *banks,int event)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_game_mode_process *mode=&g->process->game_mode;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_ui_context *child=NULL;int e=0,native=0,accepted=0,viewport_owned=0;
 unsigned depth=f->gameplay_hud.hud.hud->inhibit_depth;
 f->stage="HUD47 rival pre-event actual mode selection methods";
 int category=mode->selection.title->event_category[event];
 if(!ssx3_game_services_mode_category(services,category,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_mode_event(services,event,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 if(!g->viewport_effect){e=ssx3_native_gameplay_open_viewport_effect(g,f->world.render->renderer);viewport_owned=g->viewport_effect!=NULL;if(e)goto done;}
 f->stage="HUD47 C7E00 events4..11 select context20 and scheduler activation";
 e=ssx3_gameplay_hud_select_state2_context(g,&child);if(e)goto done;
 if(!child){e=ENODATA;goto done;}
 uint32_t tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
 double deadline=active_draw_time()+10;
 while(((child->state_flags>>8)&63u)!=5u){
  e=player_hud47_wait_tick(f,&tick);if(e)goto done;
  native=0;
  if(ssx3_native_ui_engine_update(g->ui,f->gameplay_hud.input,&native)!=SSX3_NATIVE_UI_UPDATE_OK){e=native?native:EIO;goto done;}
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
 }
 struct ssx3_ui_screen *race_screen=child->first_screen;
 if(!race_screen){e=ENODATA;goto done;}
 const char *required[3]={"title2","name","title1"};
 for(unsigned i=0;i<3;i++){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&race_screen->graph,ssx3_ui_name_id(required[i]));
  if(!object||!object->definition||object->definition->node_kind!=7){e=ENODATA;goto done;}
  struct ssx3_ui_text *text=(void *)object;
  if(!text->text_key&&(!text->text_buffer||!*text->text_buffer)){e=ENODATA;goto done;}
 }

 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=g->process->startup->renderer_process;
 struct ssx3_ui_engine scope;ssx3_ui_engine_construct(&scope);
 struct hud47_text_driver driver={0};ssx3_fe_ui_context_construct(&driver.fe,&scope);
 driver.fe.base.ops=&hud47_text_driver_ops;driver.child=child;
 if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK){e=EINVAL;goto done;}
 size_t before=banks->bank[banks->selected].used;
 int ok=ssx3_ui_engine_draw(&scope,r,banks,&render->view);
 int drew=banks->bank[banks->selected].used>before;
 ssx3_ui_context_unlink(&driver.fe.base);
 if(!ok||!drew||ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;goto done;}
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;goto done;}}
 fprintf(stderr,"HUD47_RIVAL_PRE_EVENT_GPU_PASS event=%d actual_mode_selection_methods C7E00_C4BE0_20_C0C70_C0CF0 retained_real_GameMode_goals_UI_scheduler_real_screens_Vulkan no_Continue_or_physical_navigation_claim\n",event);
done:
 if(child){
  int closed=child->ops&&child->ops->close_screens&&child->ops->close_screens(child,&native);
  if(!closed){if(!e)e=native?native:EIO;}
  else {int x=ssx3_gameplay_screen9_retire_context(g,child);if(!e)e=x;}
 }
 if(!e&&f->gameplay_hud.hud.hud->inhibit_depth!=(int32_t)depth)e=EIO;
 if(viewport_owned){int x=ssx3_native_gameplay_close_viewport_effect(g);if(!e)e=x;}
 if(!ssx3_game_services_mode_category(services,saved.category,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_event(services,saved.event,&accepted,&native)&&!e)e=native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 {int x=ssx3_game_mode_selection_set_variant(&mode->selection,saved.variant);if(!e)e=x;}

 return e;
}
static int hud47_freestyle_pre_event(struct player_speech_fixture *f,struct ssx3_command_banks *banks,int event)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_game_mode_process *mode=&g->process->game_mode;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 struct ssx3_game_mode_selection saved=mode->selection;
 struct ssx3_ui_context *child=NULL;int e=0,native=0,accepted=0,viewport_owned=0,selected=0;
 unsigned depth=f->gameplay_hud.hud.hud->inhibit_depth;
 f->stage="HUD47 freestyle pre-event actual mode and round setup";
 int category=mode->selection.title->event_category[event];
 if(!ssx3_game_services_mode_category(services,category,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 if(!ssx3_game_services_mode_event(services,event,&accepted,&native)||!accepted){e=native?native:ENODATA;goto done;}
 e=ssx3_game_mode_select_handler0(mode,event,g->players,services,f->inputs.characters,f->inputs.service_data);selected=1;if(e)goto done;
 if(!g->viewport_effect){e=ssx3_native_gameplay_open_viewport_effect(g,f->world.render->renderer);viewport_owned=g->viewport_effect!=NULL;if(e)goto done;}
 f->stage="HUD47 C7E00 events1..3 select context9 and scheduler activation";
 e=ssx3_gameplay_hud_select_state2_context(g,&child);if(e)goto done;
 if(!child){e=ENODATA;goto done;}
 uint32_t tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
 double deadline=active_draw_time()+10;
 while(((child->state_flags>>8)&63u)!=5u){
  e=player_hud47_wait_tick(f,&tick);if(e)goto done;
  native=0;
  if(ssx3_native_ui_engine_update(g->ui,f->gameplay_hud.input,&native)!=SSX3_NATIVE_UI_UPDATE_OK){e=native?native:EIO;goto done;}
  if(active_draw_time()>deadline){e=ETIMEDOUT;goto done;}
 }
 struct ssx3_ui_screen *race_screen=child->first_screen;
 if(!race_screen){e=ENODATA;goto done;}
 const char *required[3]={"track_event","p0rider","topScore"};
 for(unsigned i=0;i<3;i++){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&race_screen->graph,ssx3_ui_name_id(required[i]));
  if(!object||!object->definition||object->definition->node_kind!=7){e=ENODATA;goto done;}
  struct ssx3_ui_text *text=(void *)object;
  if(!text->text_key&&(!text->text_buffer||!*text->text_buffer)){e=ENODATA;goto done;}
 }

 struct ssx3_character_process *characters=f->inputs.characters;
 struct ssx3_game_services_data *data=f->inputs.service_data;int32_t selected_player;
 e=ssx3_gameplay_ordering_first_selected(characters,data,&selected_player);if(e)goto done;
 if(selected_player<0||selected_player>=19||characters->active_selections[selected_player]>=6){e=ERANGE;goto done;}
 const struct ssx3_character_selection *active=&data->current_selections[characters->active_selections[selected_player]];
 const char *expected=NULL;
 if(active->variant>=10&&active->variant<30)expected=characters->variant_names[(unsigned)active->variant-10];
 else if(active->character>=0&&active->character<10)expected=characters->characters[(unsigned)active->character].primary;
 struct ssx3_ui_text *name=(void *)ssx3_ui_graph_find(&race_screen->graph,ssx3_ui_name_id("p0rider"));
 if(!expected||!name||!name->text_buffer){e=ENODATA;goto done;}
 size_t units=0;while(expected[units]){if(name->text_buffer[units]!=(uint16_t)(int16_t)(int8_t)expected[units]){e=EIO;goto done;}++units;}
 if(name->text_buffer[units]){e=EIO;goto done;}

 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=g->process->startup->renderer_process;
 struct ssx3_ui_engine scope;ssx3_ui_engine_construct(&scope);
 struct hud47_text_driver driver={0};ssx3_fe_ui_context_construct(&driver.fe,&scope);
 driver.fe.base.ops=&hud47_text_driver_ops;driver.child=child;
 if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK){e=EINVAL;goto done;}
 size_t before=banks->bank[banks->selected].used;
 int ok=ssx3_ui_engine_draw(&scope,r,banks,&render->view);
 int drew=banks->bank[banks->selected].used>before;
 ssx3_ui_context_unlink(&driver.fe.base);
 if(!ok||!drew||ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;goto done;}
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r)){e=r->native_error?r->native_error:EIO;goto done;}}
 fprintf(stderr,"HUD47_FREESTYLE_PRE_EVENT_GPU_PASS event=%d category=%d actual_mode_setters_handler0_rounds C7E00_C4BE0_9_BFD00_track_objective_primary_riders_score UI_scheduler_real_screens_Vulkan no_Continue_or_physical_input_claim\n",event,category);
done:
 if(child){
  int closed=child->ops&&child->ops->close_screens&&child->ops->close_screens(child,&native);
  if(!closed){if(!e)e=native?native:EIO;}
  else {int x=ssx3_gameplay_screen9_retire_context(g,child);if(!e)e=x;}
 }
 if(!e&&f->gameplay_hud.hud.hud->inhibit_depth!=(int32_t)depth)e=EIO;
 if(viewport_owned){int x=ssx3_native_gameplay_close_viewport_effect(g);if(!e)e=x;}
 if(!ssx3_game_services_mode_category(services,saved.category,&accepted,&native)&&!e)e=native?native:EIO;
 if(!ssx3_game_services_mode_event(services,saved.event,&accepted,&native)&&!e)e=native?native:EIO;
 ssx3_game_mode_selection_set_base(&mode->selection,saved.base);
 {int x=ssx3_game_mode_selection_set_variant(&mode->selection,saved.variant);if(!e)e=x;}

 if(selected){int x=ssx3_game_mode_select_handler0(mode,saved.event,g->players,services,f->inputs.characters,f->inputs.service_data);if(!e)e=x;}
 return e;
}
static int hud47_draw_methods(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_hud_notice *h=f->gameplay_hud.hud.hud;struct ssx3_native_gameplay_state *g=&f->game;
 if(!h||!g->views||!g->players||g->views->active_count!=1)return ENODATA;
 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=g->process->startup->renderer_process;
 struct ssx3_ui_engine scope;ssx3_ui_engine_construct(&scope);
 struct hud47_text_driver driver={0};ssx3_fe_ui_context_construct(&driver.fe,&scope);
 driver.fe.base.ops=&hud47_text_driver_ops;driver.hud=h;driver.methods=1;
 if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK)return EINVAL;
 int ok=ssx3_ui_engine_draw(&scope,r,banks,&render->view);
 ssx3_ui_context_unlink(&driver.fe.base);
 if(!ok||driver.error||ssx3_renderer_has_error(r))return driver.error?driver.error:r->native_error?r->native_error:EIO;
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;}
 fprintf(stderr,"HUD47_DRAW_METHODS_GPU_PASS actual_loaded_reset_Human_HUD_scope_ACC40_full_meter_AB2A0_speed_stance_AE3F0_clock real_fonts_textures_commands_Vulkan no_seeded_FX_timing_or_unrestricted_callback_claim\n");
 return 0;
}
static int hud47_restricted_callback(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_hud_notice *h=f->gameplay_hud.hud.hud;
 unsigned unrestricted=getenv("SSX3_NATIVE_TEST_HUD47_UNRESTRICTED")!=NULL;
 unsigned mode=unrestricted?0u:2u;
 f->stage="HUD47 retained actual UI setting and complete callback";
 if(!h||!h->configuration||(h->configuration->current.values&3u)!=mode||
    (h->configuration->stored.values&3u)!=mode||h->inhibited||h->inhibit_depth||
    !g->replay||(g->replay->state!=0&&g->replay->state<10))return ENODATA;
 int native=0;
 if(ssx3_native_ui_engine_update(g->ui,f->gameplay_hud.input,&native)!=SSX3_NATIVE_UI_UPDATE_OK)return native?native:EIO;
 struct ssx3_rider_metrics *metrics=g->players->players[0]->metrics;
 if(!h->frame_native_completed||!metrics||!metrics->hud||metrics->hud_count<=24||metrics->hud[24].kind!=52||
    !metrics->hud[24].timing_initialized)return ENODATA;
 float elapsed=metrics->hud[24].elapsed,duration=metrics->hud[24].duration;
 if(unrestricted&&(elapsed!=0.0f||duration!=1.0f))return ENODATA;
 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=g->process->startup->renderer_process;
 size_t before=banks->bank[banks->selected].used;
 if(!ssx3_ui_engine_draw(g->ui,r,banks,&render->view)||ssx3_renderer_has_error(r)||banks->bank[banks->selected].used<=before)return r->native_error?r->native_error:EIO;
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;}
 if(metrics->hud[24].kind!=52||metrics->hud[24].elapsed!=elapsed||metrics->hud[24].duration!=duration)return EIO;
 fprintf(stderr,"HUD47_CALLBACK_PASS mode=%u actual_FE_21hud_opt_menu_setting_A7170_full_AE9A0_callback_Font_view_slot24_kind52_real_music_Vulkan\n",mode);
 return 0;
}
static int hud47_shared_body_retire(void *payload)
{
 struct ssx3_gameplay_hud_ui *hud=payload;
 return hud&&hud->game?ssx3_gameplay_hud_ui_close(hud):0;
}
static int player_hud47_probe(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_native_game_process_context *p=g->process;
 if(!p||!g->players||g->players->human_count!=1||g->players->player_count!=1||
    !g->views||g->views->camera_count!=1||g->ui||g->actor_registry||
    f->world_scripts.map_process||(p->camera.frame_flags&1u))return ENODATA;
 int e=0,native=0,matched=0,event_changed=0;
 struct shared_fixture *shared=&f->shared_fixture;
 int32_t saved_event=p->game_mode.selection.event;
 int32_t saved_variant=p->game_mode.selection.variant;
 struct ssx3_game_configuration *config=NULL;
 int selected=ssx3_game_services_mode_event(f->sound->process->services,1,&matched,&native);
 event_changed=p->game_mode.selection.event!=saved_event;
 if(!selected){e=native?native:EIO;goto done;}
 if(!ssx3_game_services_configuration(f->sound->process->services,&config,&native)){e=native?native:EIO;goto done;}
 e=shared_fixture_open(shared,f,banks,-1,0);if(e)goto done;
 shared->body_payload=&f->gameplay_hud;shared->body_retire=hud47_shared_body_retire;
 e=ssx3_native_gameplay_open_actor_registry(g);shared->actor_owned=g->actor_registry!=NULL;if(e)goto done;
 e=ssx3_native_gameplay_bind_actor_script(g,&f->world_scripts);if(e)goto done;
 uint32_t tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
 for(unsigned cycle=0;cycle<2;cycle++){
  f->stage="HUD47 register actual one-Human HUD";
  e=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,g,config);if(e)goto done;
  struct ssx3_hud_notice *h=f->gameplay_hud.hud.hud;
  if(!h||h->active_view_count!=1||h->player_view_id[0]!=0||h->player_view_id[1]!=-1||
     ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))!=&h->context){e=EIO;goto done;}
  f->stage="HUD47 real UI caller complete frame and score list";
  for(unsigned frame=0;frame<2;frame++){
   e=player_hud47_wait_tick(f,&tick);if(e)goto done;
   native=0;
   enum ssx3_native_ui_update_status st=ssx3_native_ui_engine_update(g->ui,f->gameplay_hud.input,&native);
   if(st!=SSX3_NATIVE_UI_UPDATE_OK){e=native?native:EIO;goto done;}
   fprintf(stderr,"HUD47_FRAME_OBSERVED completed=%u flags=%08x state=%d counts=%d/%d/%d camera_flags=%08x Script_phase=%d contact=%g font_scale=%g/%g base=%g/%g width=%g lines=%s/%s/%s\n",
    h->frame_native_completed,(unsigned)h->hud_flags,g->players->state,g->players->human_count,g->players->player_count,g->players->computer_count,
    (unsigned)p->camera.frame_flags,atomic_load(&g->script_channels->execution_phase),
    (double)g->players->players[0]->contact_elapsed_4d0,(double)h->hud_font->style.scale_x,(double)h->hud_font->style.scale_y,
    (double)h->hud_font->style.base_scale_x,(double)h->hud_font->style.base_scale_y,(double)h->score_max_width,
    h->score_lines[0].text,h->score_lines[1].text,h->score_lines[2].text);
   if(!h->frame_native_completed||!(h->hud_flags&UINT32_C(0x10))||
      !h->score_lines[0].text[0]||!h->score_lines[1].text[0]||!h->score_lines[2].text[0]||
      !(h->score_max_width>0.0f)||h->hud_font->style.scale_x!=h->hud_font->style.base_scale_x||
      h->hud_font->style.scale_y!=h->hud_font->style.base_scale_y){e=EIO;goto done;}
   fprintf(stderr,"HUD47_FRAME_SCORE_PASS cycle=%u frame=%u actual_humans=%d lines=%s/%s/%s players=%d/%d/%d width=%g live_UI_source_flags_profile_metrics_course\n",
    cycle,frame,g->players->human_count,h->score_lines[0].text,h->score_lines[1].text,h->score_lines[2].text,
    h->score_lines[0].player,h->score_lines[1].player,h->score_lines[2].player,(double)h->score_max_width);
  }
  f->stage="HUD47 actual music selection and HUD event5 producer";
  e=hud47_start_music(f);if(e)goto done;
  int slide_drawn=0,visible_drawn=0;
  double banner_deadline=active_draw_time()+10;
  while(!visible_drawn){
   e=player_hud47_wait_tick(f,&tick);if(e)goto done;
   native=0;
   if(ssx3_native_ui_engine_update(g->ui,f->gameplay_hud.input,&native)!=SSX3_NATIVE_UI_UPDATE_OK){e=native?native:EIO;goto done;}
   int visible=ssx3_native_original_compare_f32(h->source_198,0.5f)==SSX3_NUM_GREATER;
   int sliding=ssx3_native_original_compare_f32(h->source_194,0)==SSX3_NUM_GREATER&&
    ssx3_native_original_compare_f32(h->source_194,1)==SSX3_NUM_LESS;
   if((sliding&&!slide_drawn)||visible){
    fprintf(stderr,"HUD47_MUSIC_OBSERVED song=%d flags=%08x lines=%d time=%g slide=%g fade=%g\n",
     f->sound->music.current_song,(unsigned)h->hud_flags,h->source_3a4,(double)h->source_190,(double)h->source_194,(double)h->source_198);
    if(!(h->hud_flags&UINT32_C(0x10000))||h->source_3a4<=0||!(h->source_190>0)){e=ENODATA;goto done;}
    f->stage="HUD47 typed UTF16 and actual music prefix Vulkan method";
    e=hud47_prefix_method(f,banks,h);if(e)goto done;
    if(sliding)slide_drawn=1;if(visible)visible_drawn=1;
   }
   if(active_draw_time()>banner_deadline){e=ETIMEDOUT;goto done;}
  }
  if(!slide_drawn){e=ENODATA;goto done;}
  fprintf(stderr,"HUD47_MUSIC_GPU_PASS actual_10C110_selection36_event5_A7170_metadata_AB530_slide_and_visible_text_fade_viewport_fonts_textures_Vulkan\n");
  f->stage="HUD47 actual initialized text/icon method and Vulkan consumption";
  e=hud47_text_draw_method(f,banks,h);if(e)goto done;
  e=hud47_race_pre_event(f,banks);if(e)goto done;
  for(int event=4;event<=11;event++){e=hud47_rival_pre_event(f,banks,event);if(e)goto done;}
  for(int event=1;event<=3;event++){e=hud47_freestyle_pre_event(f,banks,event);if(e)goto done;}
  e=hud47_draw_methods(f,banks);if(e)goto done;
  e=hud47_restricted_callback(f,banks);if(e)goto done;
  f->stage="HUD47 actual HUD resource retirement";
  e=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(e)goto done;
  if(g->ui||f->gameplay_hud.hud.hud||p->hud.course.instances||g->state_service.initialized){e=EIO;goto done;}
 }
 fprintf(stderr,"HUD47_FRAME_REUSE_PASS actual_one_Human Source_score_list two_UI_frames_two_HUD_lifetimes no_physical_input_or_row_closure_claim\n");
 done:
 if(e)shared_fixture_fail(shared,e);
 {int x=shared_fixture_close(shared);if(!e)e=x;}
 if(event_changed){
  int restored=ssx3_game_services_mode_event(f->sound->process->services,saved_event,&matched,&native);
  if(!restored&&!e)e=native?native:EIO;
 }
 {int x=ssx3_game_mode_selection_set_variant(&p->game_mode.selection,saved_variant);if(!e)e=x;}
 if(e)fprintf(stderr,"HUD47_FRAME_STOP stage=%s error=%d ui_error=%d actor=%d map=%d\n",
  f->stage?f->stage:"?",e,g->ui?g->ui->native_error:0,g->actor_registry!=NULL,f->world_scripts.map_process!=NULL);
 return e;
}

static int hud47_ready_draw_skip(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 struct ssx3_hud_notice *h)
{
 struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_hud_text *text=&h->text_objects[3];
 if(!r||!render||render->renderer!=r->owner||!text->font||!text->font->constructed||!r->mapped_quad_vertices||
    !r->glyph_cursor||!r->strip_cursor)return ENODATA;
 unsigned texts=0,buttons=0;
 for(unsigned i=0;i<text->piece_count;i++){
  if(!(i&1u)&&text->pieces[i].text&&*text->pieces[i].text)++texts;
  if((i&1u)&&text->pieces[i].button)++buttons;
 }
 if(!texts||!buttons)return ENODATA;
 struct ssx3_native_font_instance *font=&text->font->style;
 float shadow[4];memcpy(shadow,font->shadow_color,sizeof shadow);
 struct ssx3_render_state *state=r->current_draw_state;struct ssx3_camera_state *camera=r->camera;
 size_t view=render->view.current,before=banks->bank[banks->selected].used;
 struct ssx3_glyph_command *glyph=r->glyph_cursor;
 struct ssx3_strip_chain_command *strip=r->strip_cursor;
 struct ssx3_ui_engine scope;ssx3_ui_engine_construct(&scope);
 struct hud47_text_driver driver={0};ssx3_fe_ui_context_construct(&driver.fe,&scope);
 driver.fe.base.ops=&hud47_text_driver_ops;driver.hud=h;driver.methods=2;
 if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK)return EINVAL;
 int ok=ssx3_ui_engine_draw(&scope,r,banks,&render->view);
 ssx3_ui_context_unlink(&driver.fe.base);
 if(!ok||driver.error||ssx3_renderer_has_error(r))return driver.error?driver.error:r->native_error?r->native_error:EIO;
 if(r->current_draw_state!=state||r->camera!=camera||render->view.current!=view||
    banks->bank[banks->selected].used<=before||r->glyph_cursor<=glyph||r->strip_cursor<=strip||
    font->scale_x!=font->base_scale_x||font->scale_y!=font->base_scale_y||
    font->shadow_x!=2.0f||font->shadow_y!=2.0f||memcmp(shadow,font->shadow_color,sizeof shadow)||
    !(font->color[0]>0.0f)||font->color[1]!=1.0f||font->color[2]!=1.0f||font->color[3]!=1.0f)return EIO;
 struct ssx3_glyph_vertex *vertices=r->mapped_quad_vertices;int glyph_alpha=0,button_alpha=0;
 for(struct ssx3_glyph_command *it=glyph;it<r->glyph_cursor;it++){
  if(it->first_vertex<0||(unsigned)it->first_vertex>=r->quad_vertices_used)return EIO;
  if(vertices[(unsigned)it->first_vertex].color>>24)glyph_alpha=1;
 }
 for(struct ssx3_strip_chain_command *it=strip;it<r->strip_cursor;it++){
  if(it->first_vertex>=r->quad_vertices_used)return EIO;
  if(vertices[it->first_vertex].color>>24)button_alpha=1;
 }
 if(!glyph_alpha||!button_alpha)return EIO;
 for(unsigned i=0;i<2;i++){
  ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;
 }
 fprintf(stderr,"HUD47_READY_SKIP_GPU_PASS timer=%g text_pieces=%u button_pieces=%u glyph_and_button_commands_nonzero_alpha two_real_Vulkan_frames font_and_renderer_scope_restored\n",(double)h->source_c94,texts,buttons);
 return 0;
}
static int hud47_draw_countdown_go(struct player_speech_fixture *f,struct ssx3_command_banks *banks,
 struct ssx3_hud_notice *h,int go,int32_t ticks)
{
 struct ssx3_renderer *r=f->world.render->renderer;struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 if(!r||!render||render->renderer!=r->owner||!h||!h->game||!h->game->views||!h->game->views->active_count||
    !r->strip_cursor||!r->mapped_quad_vertices||!h->configuration||(h->configuration->current.values&3u)!=2u)return ENODATA;
 int32_t slot=go?0:(ticks/60+(ticks%60!=0));
 if(slot<0||slot>=16||!h->number_slots[slot])return ENODATA;
 const struct ssx3_ui_texture_element *texture=h->number_slots[slot];
 if(texture->texture_selector<0||!ssx3_renderer_texture_image(&r->textures,(unsigned)texture->texture_selector))return ENODATA;
 struct ssx3_render_state *state=r->current_draw_state;struct ssx3_camera_state *camera=r->camera;
 size_t view=render->view.current,before=banks->bank[banks->selected].used;
 struct ssx3_strip_chain_command *strip=r->strip_cursor;
 struct ssx3_ui_engine scope;ssx3_ui_engine_construct(&scope);
 struct hud47_text_driver driver={0};ssx3_fe_ui_context_construct(&driver.fe,&scope);
 driver.fe.base.ops=&hud47_text_driver_ops;driver.hud=h;driver.methods=go?4:3;
 if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK)return EINVAL;
 int ok=ssx3_ui_engine_draw(&scope,r,banks,&render->view);ssx3_ui_context_unlink(&driver.fe.base);
 if(!ok||driver.error||ssx3_renderer_has_error(r))return driver.error?driver.error:r->native_error?r->native_error:EIO;
 if(r->current_draw_state!=state||r->camera!=camera||render->view.current!=view||
    banks->bank[banks->selected].used<=before||r->strip_cursor<=strip)return EIO;
 struct ssx3_glyph_vertex *vertices=r->mapped_quad_vertices;int visible=0;
 for(struct ssx3_strip_chain_command *it=strip;it<r->strip_cursor;it++){
  if(it->count!=4||it->first_vertex>=r->quad_vertices_used||r->quad_vertices_used-it->first_vertex<4)continue;
  struct ssx3_glyph_vertex *v=&vertices[it->first_vertex];
  if((it->source_flags&2u)&&(v[0].color>>24)&&
     !memcmp(&v[0].u,&texture->coordinate[1],sizeof(float))&&!memcmp(&v[0].v,&texture->coordinate[0],sizeof(float))&&
     !memcmp(&v[1].u,&texture->coordinate[2],sizeof(float))&&!memcmp(&v[3].v,&texture->coordinate[3],sizeof(float)))visible=1;
 }
 if(!visible)return EIO;
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;}
 fprintf(stderr,"HUD47_%s_GPU_PASS manager_count=%d progress=%g actual_restricted_AE9A0_number_texture_strip_nonzero_alpha two_Vulkan_frames\n",go?"GO":"COUNTDOWN",ticks,(double)h->source_3c0);
 return 0;
}
static int hud47_mission_draw(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_hud_notice *h=f->gameplay_hud.hud.hud;
 struct ssx3_renderer *r=f->world.render->renderer;struct ssx3_renderer_process *render=g->process->startup->renderer_process;
 if(!h||!g->ui||!g->ui->input||!g->players||g->players->human_count!=1||g->players->player_count!=1||
    !g->views||g->views->active_count!=1||!h->configuration||
    (h->configuration->current.values&3u)!=(getenv("SSX3_NATIVE_TEST_HUD47_UNRESTRICTED")?0u:2u)||
    !r||!render||render->renderer!=r->owner||!r->glyph_cursor||!r->mapped_quad_vertices||
    !h->hud_font||!h->hud_font->constructed)return ENODATA;
 struct ssx3_player *player=g->players->humans[0];
 if(!player||!player->metrics||!player->metrics->hud||player->metrics->hud_count<=27||
    h->player_view_id[0]<0||h->player_view_id[0]>=g->players->player_count||
    g->players->players[h->player_view_id[0]]!=player||h->player_view_id[1]>=0)return ENODATA;
 struct ssx3_rider_hud_effect *fx=player->metrics->hud;
 if(fx[26].kind!=52||fx[27].kind!=27||!fx[27].timing_initialized||fx[27].value<=0||
    ssx3_native_original_compare_f32(fx[27].elapsed,0.0f)!=SSX3_NUM_EQUAL||
    ssx3_native_original_compare_f32(fx[27].duration,0.0f)!=SSX3_NUM_GREATER)return ENODATA;
 int native=0;enum ssx3_native_ui_update_status status=ssx3_native_ui_engine_update(g->ui,g->ui->input,&native);
 if(status!=SSX3_NATIVE_UI_UPDATE_OK||native||g->ui->native_error||!h->frame_native_completed||
    h->source_3c4!=58||h->source_3c8!=fx[27].value||
    ssx3_native_original_compare_f32(h->source_3c0,0.0f)!=SSX3_NUM_EQUAL){
  fprintf(stderr,"HUD47_MISSION_FRAME_STOP status=%d error=%d ui=%d completed=%u selector=%d value=%d fx=%d/%d elapsed=%g camera=%08x roster=%d/%d ids=%d/%d\n",
   status,native,g->ui->native_error,h->frame_native_completed,h->source_3c4,h->source_3c8,fx[26].kind,fx[27].kind,
   (double)fx[27].elapsed,(unsigned)g->process->camera.frame_flags,g->players->human_count,g->players->player_count,h->player_view_id[0],h->player_view_id[1]);
  return native?native:g->ui->native_error?g->ui->native_error:EIO;
 }
 struct ssx3_native_font_instance *font=&h->hud_font->style;
 if(!font->asset)return ENODATA;
 char currency[32];int e=ssx3_hud_currency_format(h,h->source_3c8,currency);if(e)return e;
 unsigned char currency_first=0;for(size_t i=0;currency[i];i++)if(currency[i]!=' '){currency_first=(unsigned char)currency[i];break;}
 const struct ssx3_native_glyph *mission=ssx3_native_font_find_glyph(&font->asset->lookup,'M');
 const struct ssx3_native_glyph *amount=ssx3_native_font_find_glyph(&font->asset->lookup,currency_first);
 if(!mission||!amount||mission==amount)return ENODATA;
 float mission_u=ssx3_native_original_mul_f32((float)mission->u,font->asset->uv_scale);
 float mission_v=ssx3_native_original_mul_f32((float)mission->v,font->asset->uv_scale);
 float amount_u=ssx3_native_original_mul_f32((float)amount->u,font->asset->uv_scale);
 float amount_v=ssx3_native_original_mul_f32((float)amount->v,font->asset->uv_scale);
 struct ssx3_render_state *state=r->current_draw_state;struct ssx3_camera_state *camera=r->camera;
 size_t view=render->view.current,before=banks->bank[banks->selected].used;
 struct ssx3_glyph_command *glyph=r->glyph_cursor;
 struct ssx3_ui_engine scope;ssx3_ui_engine_construct(&scope);
 struct hud47_text_driver driver={0};ssx3_fe_ui_context_construct(&driver.fe,&scope);
 driver.fe.base.ops=&hud47_text_driver_ops;driver.hud=h;driver.methods=3;
 if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK)return EINVAL;
 int ok=ssx3_ui_engine_draw(&scope,r,banks,&render->view);ssx3_ui_context_unlink(&driver.fe.base);
 if(!ok||driver.error||ssx3_renderer_has_error(r))return driver.error?driver.error:r->native_error?r->native_error:EIO;
 if(r->current_draw_state!=state||r->camera!=camera||render->view.current!=view||
    banks->bank[banks->selected].used<=before||r->glyph_cursor<=glyph||
    font->scale_x!=font->base_scale_x||font->scale_y!=font->base_scale_y)return EIO;
 struct ssx3_glyph_vertex *vertices=r->mapped_quad_vertices;int saw_mission=0,saw_amount=0;
 for(struct ssx3_glyph_command *it=glyph;it<r->glyph_cursor;it++){
  if(it->first_vertex<0||(unsigned)it->first_vertex>=r->quad_vertices_used)return EIO;
  struct ssx3_glyph_vertex *v=&vertices[(unsigned)it->first_vertex];if(!(v->color>>24))continue;
  if(!memcmp(&v->u,&mission_u,sizeof(float))&&!memcmp(&v->v,&mission_v,sizeof(float)))saw_mission=1;
  if(!memcmp(&v->u,&amount_u,sizeof(float))&&!memcmp(&v->v,&amount_v,sizeof(float)))saw_amount=1;
 }
 if(!saw_mission||!saw_amount)return EIO;
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;}
 if(getenv("SSX3_NATIVE_TEST_HUD47_UNRESTRICTED")){
  if(fx[27].kind!=27||!fx[27].timing_initialized)return ENODATA;
  before=banks->bank[banks->selected].used;
  if(ssx3_ui_engine_register_ordinary(&scope,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK)return EINVAL;
  ok=ssx3_ui_engine_draw(&scope,r,banks,&render->view);ssx3_ui_context_unlink(&driver.fe.base);
  if(!ok||driver.error||ssx3_renderer_has_error(r)||banks->bank[banks->selected].used<=before)
   return driver.error?driver.error:r->native_error?r->native_error:EIO;
  for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;}
  fprintf(stderr,"HUD47_UNRESTRICTED_MISSION_PASS actual_FE_menu0 authored_challenge_FX27 two_draws two_Vulkan_frames_each no_synthetic_timing\n");
 }
 fprintf(stderr,"HUD47_MISSION_GPU_PASS amount=%d authored_challenge_FX27_A7170_AE9A0_mission_and_currency_glyphs_nonzero_alpha two_Vulkan_frames\n",h->source_3c8);
 return 0;
}
struct hud47_ready_observation {unsigned positive,resets,rollovers,drawn;float previous;};
static int hud47_ready_observe(struct player_speech_fixture *f,struct ssx3_command_banks *banks,struct hud47_ready_observation *observed)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 if(!g->ui||!g->ui->input)return ENODATA;
 struct ssx3_ui_context *context=ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"));
 if(!context)return ENODATA;
 struct ssx3_hud_notice *h=(void *)context;
 int native=0;
 enum ssx3_native_ui_update_status status=ssx3_native_ui_engine_update(g->ui,g->ui->input,&native);
 if(status!=SSX3_NATIVE_UI_UPDATE_OK){
  fprintf(stderr,"HUD47_READY_STOP error=%d actor=%d script_loan=%d map=%d flags=%08x completed=%u phase=%d channel=%d camera=%08x roster=%d/%d state=%d\n",
   native,g->actor_registry!=NULL,g->actor_registry&&g->actor_registry->script_loan!=NULL,
   f->world_scripts.map_process!=NULL,(unsigned)h->hud_flags,h->frame_native_completed,
   atomic_load(&g->script_channels->execution_phase),g->script_channels->course.channels[0].state,
   (unsigned)g->process->camera.frame_flags,g->players->human_count,g->players->player_count,g->players->state);
  return native?native:EIO;
 }
 if(!h->frame_native_completed)return EIO;
 if(ssx3_native_original_compare_f32(h->source_c94,0)==SSX3_NUM_LESS)++observed->resets;
 else{
  ++observed->positive;
  if(ssx3_native_original_compare_f32(h->source_c94,observed->previous)==SSX3_NUM_LESS&&
     ssx3_native_original_compare_f32(observed->previous,0)==SSX3_NUM_GREATER)++observed->rollovers;
 }
 observed->previous=h->source_c94;
 if(getenv("SSX3_NATIVE_TEST_HUD47_READY_GPU")&&!observed->drawn){
  enum ssx3_numeric_order lo=ssx3_native_original_compare_f32(h->source_c94,0.25f);
  enum ssx3_numeric_order hi=ssx3_native_original_compare_f32(h->source_c94,0.75f);
  if((lo==SSX3_NUM_EQUAL||lo==SSX3_NUM_GREATER)&&(hi==SSX3_NUM_EQUAL||hi==SSX3_NUM_LESS)){
   int e=hud47_ready_draw_skip(f,banks,h);if(e)return e;observed->drawn=1;
  }
 }
 return 0;
}

static int hud47_frame_package_draw(struct player_speech_fixture *f,struct ssx3_ui_context *context,struct ssx3_command_banks *banks)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_renderer *r=f->world.render->renderer;
 struct ssx3_renderer_process *render=g->process->startup->renderer_process;
 if(!context||context->engine!=g->ui||!context->first_screen||!r->glyph_cursor||!r->mapped_quad_vertices)return ENODATA;
 struct ssx3_ui_context *pda=g->process->message_center.pda;
 if(!pda||!pda->registered||pda->primary_registered||pda->engine!=g->ui||!pda->first_screen||pda->first_screen==pda->last_screen)return ENODATA;
 struct ssx3_glyph_command *first=r->glyph_cursor;size_t before=banks->bank[banks->selected].used;
 int ok=ssx3_ui_engine_draw(g->ui,r,banks,&render->view);
 if(!ok||g->ui->native_error||ssx3_renderer_has_error(r))return g->ui->native_error?g->ui->native_error:r->native_error?r->native_error:EIO;
 if(banks->bank[banks->selected].used<=before||r->glyph_cursor<=first)return ENODATA;
 int visible=0;struct ssx3_glyph_vertex *vertices=r->mapped_quad_vertices;
 for(struct ssx3_glyph_command *it=first;it<r->glyph_cursor;it++){
  if(it->first_vertex<0||(unsigned)it->first_vertex>=r->quad_vertices_used)return EIO;
  if(vertices[(unsigned)it->first_vertex].color>>24)visible=1;
 }
 if(!visible)return ENODATA;
 const char *name=ssx3_gameplay_message_center_is_context(context)?"Subject0":"MessageLine0";
 struct ssx3_ui_object *object=ssx3_ui_graph_find(&context->first_screen->graph,ssx3_ui_name_id(name));
 if(!object||!object->definition||object->definition->node_kind!=7)return ENODATA;
 struct ssx3_ui_text *text=(void *)object;if(!text->text_buffer||!text->text_buffer[0]||text->line_count<=0)return ENODATA;
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(r,banks);if(ssx3_renderer_has_error(r))return r->native_error?r->native_error:EIO;}
 return 0;
}
static int hud47_frame_package_input(struct player_speech_fixture *f)
{
 double deadline=active_draw_time()+5.0;
 struct ssx3_native_process_input *input=f->game.process->frontend->actions->input;
 for(;;){
  if(ssx3_native_process_input_consume(input))return 0;
  int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);
  int error=atomic_load(&f->sound->process->callbacks->error);if(error)return error;
  if(active_draw_time()>deadline){fprintf(stderr,"HUD47_FRAME_INPUT_STOP real_replay_empty elapsed=%u error=%d\n",atomic_load(&f->sound->process->callbacks->elapsed_ticks),error);return ETIMEDOUT;}
  struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
 }
}
static int hud47_frame_package_attach(struct player_speech_fixture *f)
{
 struct ssx3_native_gameplay_state *g=&f->game;
 if(!g->process||!g->process->frontend||!g->process->frontend->actions||!g->players||g->players->human_count!=1)return ENODATA;
 fprintf(stderr,"HUD47_FRAME_PACKAGE_ATTACH_READY real_one_Human_port0_wait_for_host_device\n");fflush(stderr);
 double deadline=active_draw_time()+15.0;
 struct ssx3_native_ui_controller *c=g->process->frontend->actions->controller_slots[0];
 while(!c||!ssx3_native_controller_has_handle(c->device)){
  int e=hud47_frame_package_input(f);if(e)return e;
  c=g->process->frontend->actions->controller_slots[0];if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 return hud47_frame_package_input(f);
}
static int hud47_frame_package_join(struct player_speech_fixture *f,struct ssx3_command_banks *banks)
{
 (void)banks;struct ssx3_native_gameplay_state *g=&f->game;
 const char *stage="admission";int e=0,advance=0,accepted=0,pending=0,ready=0;unsigned cycle=0;
 if(!g->ui||!g->ui->input||!g->course_input||!g->players||g->players->player_count!=1||
    g->state_service.current!=4||g->process->game_mode.selection.session!=0||g->process->game_mode.selection.category!=4){e=ENODATA;goto failed;}
 struct ssx3_player_manager *m=g->players;
 int32_t course=g->process->game_mode.selection.course,identifier=-1;
 if(course<0||course>=23){e=ERANGE;goto failed;}
 for(unsigned i=0;i<88;i++)if(g->process->game_mode.map_catalog.descriptor_courses[i]==course){identifier=g->process->game_mode.map_catalog.descriptor_ids[i];break;}
 if(identifier<0){e=ENODATA;goto failed;}
 for(cycle=0;cycle<2;cycle++){
  stage="ordinary frame";f->stage="HUD47 ordinary frame and playback tail";e=hud47_frame_package_input(f);if(e)goto failed;
  advance=0;e=ssx3_gameplay_frame_ui(g,&advance);if(e||!advance||g->ui_frame.stage||g->ui_frame.error){if(!e)e=EIO;goto failed;}
  stage="roster motors";e=ssx3_player_manager_update_vibration(m);if(e)goto failed;
  stage="request authentic absent playback";accepted=0;pending=0;ready=0;
  e=ssx3_native_gameplay_course_input_request_playback(g,identifier,&accepted);if(e||!accepted){if(!e)e=ENODATA;goto failed;}
  e=ssx3_native_gameplay_course_input_playback_pending(g,&pending);if(e||!pending){if(!e)e=EIO;goto failed;}
  double deadline=active_draw_time()+15.0;stage="real async file-miss completion";
  while(pending){
   e=hud47_frame_package_input(f);if(e)goto failed;
   advance=0;e=ssx3_gameplay_frame_ui(g,&advance);if(e||!advance){if(!e)e=EIO;goto failed;}
   e=ssx3_native_gameplay_course_input_playback_pending(g,&pending);if(e)goto failed;
   if(active_draw_time()>deadline){e=ETIMEDOUT;goto failed;}
  }
  e=ssx3_native_gameplay_course_input_playback_ready(g,identifier,&ready);if(e||ready){if(!e)e=EIO;goto failed;}
  stage="cancel retained request and ED960 reuse";
  e=ssx3_native_gameplay_course_input_request_playback(g,identifier,&accepted);if(e||!accepted){if(!e)e=ENODATA;goto failed;}
  e=ssx3_native_gameplay_course_input_reset(g);if(e)goto failed;
  e=ssx3_native_gameplay_course_input_playback_pending(g,&pending);if(e||pending){if(!e)e=EIO;goto failed;}
  e=ssx3_native_gameplay_course_input_prepare_challenge(g,g->process->game_mode.map_catalog.course_section[course]);if(e)goto failed;
 }
 stage="retirement";
 if(m->sound_start_borrowers||g->message_sound.stage||g->ui_frame.stage||g->ui_frame.error){e=EBUSY;goto failed;}
 fprintf(stderr,"HUD47_FRAME_PACKAGE_TAIL_PASS two_ordinary_CBE60_cycles_actual_UI_controller_roster_motors_Source_false_true_result_real_Playback_file_miss_cancel_reuse positive_payload_unqualified\n");return 0;
 failed:
 fprintf(stderr,"HUD47_FRAME_PACKAGE_TAIL_STOP stage=%s cycle=%u error=%d continue=%d accepted=%d pending=%d ready=%d frame=%u/%d sound=%u UI=%d selection=%d state=%d\n",stage,cycle,e,advance,accepted,pending,ready,g->ui_frame.stage,g->ui_frame.error,g->message_sound.stage,g->ui?g->ui->native_error:0,g->process?g->process->hud.screen_selection:-1,g->state_service.current);
 return e;
}
