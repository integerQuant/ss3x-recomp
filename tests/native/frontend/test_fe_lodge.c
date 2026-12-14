/* Component continuation under the actual first-state, input, file, UI, sound,
 * scene and renderer owners. The caller owns all contexts on error. */
#include "frontend/lodge/lodge.h"
#include "frontend/lodge/lodge_rider.h"
#include "frontend/lodge/attributes_screen.h"
#include "frontend/lodge/stats_screen.h"
#include "frontend/mountain/mountain.h"
#include "frontend/mountain/peak.h"
#include "frontend/lodge/trophy.h"
#include "frontend/mountain/mountain_data.h"
#include "frontend/mountain/map.h"
#include "services/process/game_process_context.h"
#include "frontend/riders/character_setup.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/lodge/attributes.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/render.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/sprite.h"
#include "rendering/textures/texture_table.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/input.h"
#include "frontend/ui/update.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include "scene/assets/poll.h"
#include "services/io/file_channel.h"
#include "services/game/game_action_owner.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
int ssx3_test_fe_wait_active(struct ssx3_native_first_state *,struct ssx3_ui_context *);
static int tick(struct ssx3_native_first_state *s,struct ssx3_command_banks *banks,struct ssx3_renderer_process *r)
{int e=0;if(!ssx3_native_file_pump_actor(s->process->files,&e))return e?e:EIO;
 if(!ssx3_scene_asset_poll(&s->scene_assets,s->process->files,NULL,s->process->file_priority))return EIO;
 struct ssx3_native_ui_controller *controllers[4]={0};struct ssx3_native_ui_input input={.controllers=s->process->actions?s->process->actions->controller_slots:controllers};
 if(ssx3_native_ui_engine_update(s->ui_engine,&input,&e)!=SSX3_NATIVE_UI_UPDATE_OK)return e?e:EIO;
 if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&r->view))return s->process->renderer->native_error?s->process->renderer->native_error:EIO;
 ssx3_native_renderer_frame(s->process->renderer,banks);return ssx3_renderer_has_error(s->process->renderer)?s->process->renderer->native_error?s->process->renderer->native_error:EIO:0;}
static struct ssx3_ui_object *node(struct ssx3_ui_context *u,const char *name)
{return u&&u->first_screen?ssx3_ui_graph_find(&u->first_screen->graph,ssx3_ui_name_id(name)):NULL;}
static int selected(struct ssx3_ui_context *u,const char *name,int *error)
{struct ssx3_ui_object *v=node(u,name);if(!v||!v->parent||!v->parent->definition||v->parent->definition->node_kind!=3){*error=EINVAL;return 0;}
 struct ssx3_ui_menu *m=(void *)v->parent;unsigned index=0;struct ssx3_ui_object *n=m->group.first;while(n&&n!=v){n=n->next;index++;}
 if(!n||index>255){*error=EINVAL;return 0;}return ssx3_ui_menu_select_index(m,(uint8_t)index,error)&&ssx3_ui_menu_action(m,0,error);}
static int back(struct ssx3_ui_context *u,const char *name,int *error)
{struct ssx3_ui_object *v=node(u,name);if(!v||!v->definition||v->definition->node_kind!=3){*error=EINVAL;return 0;}return ssx3_ui_menu_action((void *)v,1,error);}
static int popup(struct ssx3_native_first_state *s,struct ssx3_command_banks *banks,struct ssx3_renderer_process *renderer,struct ssx3_ui_context *parent,unsigned choice)
{for(unsigned i=0;i<10000;i++){struct ssx3_ui_context *child=s->ui_engine->first_primary_context;
  if(child&&child!=parent&&child->parent==parent&&child->first_screen&&(child->state_flags&0x20u)&&((child->state_flags>>8)&63u)==5u){
   char label[24];snprintf(label,sizeof label,"Option%u",choice);struct ssx3_ui_object *v=node(child,label);
   if(v&&(v->flags&0x40u)&&!(v->flags&0x20u)){int error=0;if(!child->ops||!child->ops->menu_notify||!child->ops->menu_notify(child,v,5,&error))return error?error:EIO;return 0;}}
  int error=tick(s,banks,renderer);if(error)return error;}
 return ETIMEDOUT;}
/* The local fixture does not fabricate gameplay or a saved profile; it uses
 * whatever live values the enclosing test has admitted. */
int ssx3_test_fe_lodge(struct ssx3_native_first_state *s,struct ssx3_command_banks *banks,struct ssx3_renderer_process *renderer,
 int (*save_profile)(void *,struct ssx3_ui_context *),void *save_owner)
{
 if(!s||!s->process||!banks||!renderer||!save_profile||!save_owner||s->lodge_context)return EINVAL;int error=0;const char *stage="construct Lodge";
 const void *bytes=NULL;size_t length=0;if(!ssx3_game_services_encode_state(s->process->services,&s->process->frontend_rules,&bytes,&length,&error))goto done;
 if(!bytes||length!=0xbb90){error=EIO;goto done;}
 if(!ssx3_fe_lodge_construct(&s->lodge_context,s,&error))goto done;struct ssx3_ui_context *lodge=ssx3_fe_lodge_ui(s->lodge_context);
 if(ssx3_ui_engine_register_primary(s->ui_engine,lodge)!=SSX3_UI_ENGINE_OK){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto done;}
 if((error=ssx3_test_fe_wait_active(s,lodge)))goto done;
 stage="Lodge to attributes";if(!selected(lodge,"option_3",&error))goto done;
 struct ssx3_ui_context *attribute=ssx3_fe_lodge_attributes_ui(s->lodge_attributes_context);if(!attribute||!attribute->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,attribute)))goto done;
 struct ssx3_ui_object *attribute_menu=node(attribute,"AttribMenu");if(!attribute_menu||!attribute_menu->definition||attribute_menu->definition->node_kind!=3){error=EINVAL;goto done;}
 struct ssx3_character_process *characters=NULL;struct ssx3_lodge_attributes initial;
 if(!ssx3_game_services_characters(s->process->services,&characters,&error)||!ssx3_game_services_lodge_attributes_open(s->process->services,&initial,&error))goto done;
 unsigned slot=characters->active_selections[0];if(slot>=6){error=EINVAL;goto done;}int character=characters->selections[slot].character;if(character<0||character>=10){error=EINVAL;goto done;}
 struct ssx3_character_settings *profile=&characters->profiles[0][character];static const unsigned order[7]={1,3,0,4,6,5,2};
 int accepted=0;unsigned row;for(row=0;row<7;row++){if(!ssx3_ui_menu_select_index((void *)attribute_menu,(uint8_t)row,&error)||!ssx3_fe_lodge_attributes_adjust(s->lodge_attributes_context,1,&accepted,&error))goto done;if(accepted>0)break;}
 if(row==7){error=ENODATA;goto done;}int32_t price=0;if(!ssx3_lodge_attributes_price(&initial,row,&price,&error))goto done;uint8_t previous=profile->values[order[row]];
 if(!ssx3_ui_menu_action((void *)attribute_menu,0,&error))goto done;struct ssx3_ui_context *buy=s->ui_engine->first_primary_context;
 if(!buy||buy==attribute||buy->identity!=7||buy->parent!=attribute){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,buy)))goto done;
 if(!selected(buy,"yes",&error))goto done;
 for(unsigned i=0;i<10000;i++){if(s->ui_engine->first_primary_context!=buy&&(attribute->state_flags&0x20u)&&((attribute->state_flags>>8)&63u)==5u)break;
  if((error=tick(s,banks,renderer)))goto done;if(i==9999){error=ETIMEDOUT;goto done;}}
 if(profile->values[order[row]]!=(uint8_t)(previous+1)||profile->progress[0]!=(uint32_t)(1000000-price)){error=EIO;goto done;}
 int32_t current[7];if(!ssx3_game_services_current_values(s->process->services,0,(unsigned)character,current,&error)||current[row]!=(int8_t)(previous+1)){if(!error)error=EIO;goto done;}
 for(unsigned i=0;i<2;i++)if((error=tick(s,banks,renderer)))goto done;
 stage="attributes Back";if(!back(attribute,"AttribMenu",&error))goto done;lodge=ssx3_fe_lodge_ui(s->lodge_context);if(!lodge||!lodge->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,lodge)))goto done;
 stage="Lodge to rider";if(!selected(lodge,"option_4",&error))goto done;struct ssx3_ui_context *rider=ssx3_fe_lodge_rider_ui(s->lodge_rider_context);
 if(!rider||!rider->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,rider)))goto done;
 stage="rider to actual Mountain";if(!selected(rider,"Option_2",&error))goto done;
 struct ssx3_ui_context *mountain=ssx3_fe_mountain_ui(s->mountain_context);
 if(!mountain||!mountain->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,mountain)))goto done;
 stage="Mountain pass image and real GPU draw";
 for(unsigned i=0;i<10000&&!ssx3_fe_mountain_ready(s->mountain_context);i++){if((error=tick(s,banks,renderer)))goto done;if(i==9999){error=ETIMEDOUT;goto done;}}
 if(!selected(mountain,"Peak pass text",&error))goto done;
 struct ssx3_ui_object *pass_group=node(mountain,"Group peak pass"),*front=node(mountain,"Front"),*image=node(mountain,"peak pass");
 if(!pass_group||!front||!image||!image->definition||image->definition->node_kind!=1||
    !(pass_group->flags&0x40u)||!(front->flags&0x40u)||!(image->flags&0x40u)){error=EIO;goto done;}
 int32_t pass_selector=((struct ssx3_ui_sprite *)image)->fallback_texture_selector;
 if(pass_selector<=0||pass_selector>=2048||!s->process->renderer->textures.entry[pass_selector]||
    !s->process->renderer->textures.entry[pass_selector]->image){error=EIO;goto done;}
 for(unsigned i=0;i<2;i++)if((error=tick(s,banks,renderer)))goto done;
 if(!ssx3_fe_mountain_pass_dismiss(s->mountain_context,&error))goto done;
 if((pass_group->flags&0x40u)||s->ui_engine->first_primary_context!=mountain||!mountain->registered){error=EIO;goto done;}
 stage="Mountain to initially locked Peak";if(!selected(mountain,"peak1",&error))goto done;
 struct ssx3_ui_context *peak=ssx3_fe_peak_ui(s->peak_context);if(!peak||!peak->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,peak)))goto done;
 const struct ssx3_frontend_map_catalog *map=&s->process->process_context->game_mode.map_catalog;
 const struct ssx3_character_reward *reward=NULL;int complete=0;
 if(!ssx3_mountain_peak_reward(s->process->services,map,0,0,0,&reward,&complete,&error))goto done;
 if(complete){error=ENODATA;goto done;}
 int32_t peak_character=-1;if(!ssx3_game_services_current_character(s->process->services,0,&peak_character,&error))goto done;
 if(peak_character<0||peak_character>=10){error=EINVAL;goto done;}
 struct ssx3_character_settings *peak_profile=&characters->profiles[0][peak_character];
 /* This isolated saved profile is restored by the enclosing Save fixture.
  * Use the real score owner and actual authored goal pairs, including the
  * course/kind ordering that the previous map consumer had reversed. */
 for(unsigned i=0;i<5;i++){
  int kind=map->score_requirements[0][0][i][0],course=map->score_requirements[0][0][i][1];if(kind<0)break;
  struct ssx3_character_score *score=ssx3_character_score_for_event(peak_profile,course,kind);
  if(!score){error=EINVAL;goto done;}if(score->selection<0&&!ssx3_character_score_update_rank(characters,peak_profile,course,kind,0)){error=EIO;goto done;}
 }
 if(!ssx3_mountain_peak_reward(s->process->services,map,0,0,0,&reward,&complete,&error)||!complete){if(!error)error=EIO;goto done;}
 stage="Peak Back and completed reentry";if(!back(peak,"Menu",&error))goto done;
 mountain=ssx3_fe_mountain_ui(s->mountain_context);if(!mountain||!mountain->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,mountain)))goto done;
 /* Authenticated97010 routes the newly completed Jam race to backcountry,
  * leaving the unrelated uncompleted superpipe marker at its real texture. */
 struct ssx3_ui_object *race_marker=node(mountain,"mrk_racebackcountry_0"),*pipe_marker=node(mountain,"mrk_superpipe_0");
 if(!race_marker||!pipe_marker||!race_marker->definition||!pipe_marker->definition||
    race_marker->definition->node_kind!=1||pipe_marker->definition->node_kind!=1){error=EIO;goto done;}
 const struct ssx3_ui_texture_element *race_texture=((struct ssx3_ui_sprite *)race_marker)->texture,*pipe_texture=((struct ssx3_ui_sprite *)pipe_marker)->texture;
 if(!race_texture||!pipe_texture||race_texture->identifier!=ssx3_ui_name_id("dot_visit arrow")||
    pipe_texture->identifier!=ssx3_ui_name_id("dot_loc arrow")){error=EIO;goto done;}
 if(!selected(mountain,"peak1",&error))goto done;peak=ssx3_fe_peak_ui(s->peak_context);
 if(!peak||!peak->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,peak)))goto done;
 stage="completed Peak to actual Trophy";if(!selected(peak,"race",&error))goto done;
 struct ssx3_ui_context *trophy=ssx3_fe_trophy_ui(s->trophy_context);if(!trophy||!trophy->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,trophy)))goto done;
 for(unsigned i=0;i<10000&&!ssx3_fe_trophy_ready(s->trophy_context);i++){if((error=tick(s,banks,renderer)))goto done;if(i==9999){error=ETIMEDOUT;goto done;}}
 if(!selected(trophy,"event_0",&error))goto done;for(unsigned i=0;i<2;i++)if((error=tick(s,banks,renderer)))goto done;
 stage="Trophy Back to Peak";if(!back(trophy,"Menu",&error))goto done;peak=ssx3_fe_peak_ui(s->peak_context);
 if(!peak||!peak->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,peak)))goto done;
 stage="Peak Back to Mountain";if(!back(peak,"Menu",&error))goto done;mountain=ssx3_fe_mountain_ui(s->mountain_context);
 if(!mountain||!mountain->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,mountain)))goto done;
 stage="Mountain Back";if(!back(mountain,"Menu",&error))goto done;
 if(s->process->special_frontend){rider=ssx3_fe_lodge_rider_ui(s->lodge_rider_context);if(!rider||!rider->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,rider)))goto done;}
 else {
  struct ssx3_ui_context *setup=ssx3_fe_character_setup_context(s->character_setup);if(!setup||!setup->registered){error=EIO;goto done;}
  if((error=ssx3_test_fe_wait_active(s,setup)))goto done;
  /* The fixture constructed Lodge independently; after proving the source's
   * ordinary Setup return, retire it and reconstruct the real Rider owner. */
  if(!ssx3_native_first_state_destroy_context(s,setup)){error=EBUSY;goto done;}
  if(!ssx3_fe_lodge_rider_construct(&s->lodge_rider_context,s,&error))goto done;rider=ssx3_fe_lodge_rider_ui(s->lodge_rider_context);
  if(ssx3_ui_engine_register_primary(s->ui_engine,rider)!=SSX3_UI_ENGINE_OK){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,rider)))goto done;
 }
 stage="rider to career statistics";if(!selected(rider,"Option_5",&error))goto done;struct ssx3_ui_context *stats=ssx3_fe_lodge_stats_ui(s->lodge_stats_context);
 if(!stats||!stats->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,stats)))goto done;
 for(unsigned page=0;page<4;page++){for(unsigned i=0;i<2;i++)if((error=tick(s,banks,renderer)))goto done;
  if(page<3&&!ssx3_fe_lodge_stats_page(s->lodge_stats_context,1,&error))goto done;}
 stage="statistics Back";if(!back(stats,"ridersbestDummyMenu",&error))goto done;rider=ssx3_fe_lodge_rider_ui(s->lodge_rider_context);if(!rider||!rider->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,rider)))goto done;
 stage="rider Back";if(!back(rider,"Menu",&error))goto done;lodge=ssx3_fe_lodge_ui(s->lodge_context);if(!lodge||!lodge->registered){error=EIO;goto done;}if((error=ssx3_test_fe_wait_active(s,lodge)))goto done;
 for(unsigned i=0;i<2;i++)if((error=tick(s,banks,renderer)))goto done;
 stage="quit and save-before-quit dialogs";if(!selected(lodge,"option_6",&error))goto done;
 if((error=popup(s,banks,renderer,lodge,0)))goto done;
 if((error=popup(s,banks,renderer,lodge,0)))goto done;
 stage="real save-before-quit profile";struct ssx3_ui_context *profile_ui=NULL;
 for(unsigned i=0;i<10000;i++){profile_ui=s->ui_engine->first_primary_context;
  if(profile_ui&&profile_ui->identity==35&&profile_ui->registered)break;
  if((error=tick(s,banks,renderer)))goto done;profile_ui=NULL;}
 if(!profile_ui){error=ETIMEDOUT;goto done;}if((error=ssx3_test_fe_wait_active(s,profile_ui)))goto done;
 if((error=save_profile(save_owner,profile_ui)))goto done;
 for(unsigned i=0;i<10000&&!s->title_context;i++)if((error=tick(s,banks,renderer)))goto done;
 if(!s->title_context||!s->title_context->base.registered){error=EIO;goto done;}
 if((error=ssx3_test_fe_wait_active(s,&s->title_context->base)))goto done;
done:if(error)fprintf(stderr,"Lodge fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);return error;
}
