#include "frontend/equipment/equipment.h"
#include "frontend/riders/character_setup.h"
#include "frontend/startup/owner.h"
#include "frontend/equipment/service.h"
#include "frontend/equipment/catalog.h"
#include "frontend/equipment/profile.h"
#include "frontend/equipment/icon.h"
#include "frontend/equipment/buy.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/render.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include "rendering/renderer/owner.h"
#include "rendering/commands/command_banks.h"
#include "scene/assets/poll.h"
#include "services/io/file_channel.h"
#include "frontend/ui/input.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/update.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
int ssx3_test_fe_wait_active(struct ssx3_native_first_state *,struct ssx3_ui_context *);
static int menu_choice(struct ssx3_ui_menu *menu,uint32_t command,int *error)
{unsigned i=0;for(struct ssx3_ui_object *v=menu->group.first;v;v=v->next,++i)
 if(v->command==command)return i<256&&ssx3_ui_menu_select_index(menu,(uint8_t)i,error);
 *error=ENOENT;return 0;}
/* Actual Setup action, actor/file owners and 12equ_char UI. Caller owns the
 * real input session and retires any published partial contexts on failure. */
int ssx3_test_fe_equipment(struct ssx3_native_first_state *s,struct ssx3_ui_context **setup,
 struct ssx3_command_banks *banks,struct ssx3_renderer_process *renderer)
{
 if(!s||!s->process||!s->process->renderer||!setup||!*setup||(*setup)->identity!=12||
    !(*setup)->registered||!banks||!renderer||s->equipment_context)return EINVAL;
 int error=0,success=0;const char *stage="Setup active";struct ssx3_ui_context *equipment=NULL;
 unsigned player=(uint8_t)(*setup)->equipment_category;int32_t character=0,credit=0;
 struct ssx3_bolt_equipment *profile=NULL;struct ssx3_menu_asset_identifier saved[0x20d];int saved_owner=0;
 struct ssx3_character_process *characters=NULL;uint32_t saved_credit=0;int credit_saved=0;
 struct ssx3_native_ui_controller *controllers[4]={0};struct ssx3_native_ui_input input={.controllers=controllers};
 struct timespec delay={0,1000000};
 if(player>=2||!ssx3_equipment_service_current(s->process->services,player,&character,&profile,&credit,&error))goto fail;
 memcpy(saved,profile->entries,sizeof saved);saved_owner=1;
 if((error=ssx3_test_fe_wait_active(s,*setup)))goto fail;
 struct ssx3_ui_object *choice=ssx3_ui_graph_find(&(*setup)->first_screen->graph,ssx3_ui_name_id("Option_Equip"));
 if(!choice||!choice->parent||!choice->parent->definition||choice->parent->definition->node_kind!=3){error=EINVAL;goto fail;}
 stage="Setup equipment action";struct ssx3_ui_menu *setup_menu=(void *)choice->parent;
 if(!menu_choice(setup_menu,choice->command,&error)||!ssx3_ui_menu_action(setup_menu,0,&error))goto fail;
 equipment=ssx3_fe_equipment_ui(s->equipment_context);
 if(!equipment||!equipment->registered||equipment->identity!=14||equipment->equipment_category!=(int8_t)player){error=EIO;goto fail;}
 *setup=NULL;stage="Equipment activation";if((error=ssx3_test_fe_wait_active(s,equipment)))goto fail;
 struct ssx3_ui_object *m=ssx3_ui_graph_find(&equipment->first_screen->graph,ssx3_ui_name_id("MnuGroups"));
 if(!m||!m->definition||m->definition->node_kind!=3){error=EINVAL;goto fail;}struct ssx3_ui_menu *menu=(void *)m;
 stage="initial real equipment actor";
 for(unsigned attempt=0;attempt<5000;attempt++){
  if(!ssx3_native_file_pump_actor(s->process->files,&error))goto fail;
  if(ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)goto fail;
  ssx3_native_renderer_frame(s->process->renderer,banks);
  if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error?s->process->renderer->native_error:EIO;goto fail;}
  if(!ssx3_scene_asset_poll(&s->scene_assets,s->process->files,NULL,s->process->file_priority)){error=EIO;goto fail;}
  error=ssx3_native_first_state_update_actors(s);if(error)goto fail;
  if(s->actors[player].state_flags[0]&&s->actors[player].state_flags[1]&&s->actors[player].state_flags[3]&&
     s->actors[player].effects_visible&&s->actors[player].draw_visible)break;
  if(attempt==4999){error=ETIMEDOUT;goto fail;}if(nanosleep(&delay,NULL)){error=errno;goto fail;}
 }

 /* Follow the actual sorted catalog and issue the corresponding real menu
  * actions until a source-admitted leaf is reached. */
 stage="normal category and item selection";
 int32_t category=-1;size_t indices[0x20d],count=0;unsigned depth=0;int toggled=0;
 for(;depth<20&&!toggled;depth++){
  error=ssx3_native_equipment_catalog_list(profile,category,0,-1,indices,0x20d,&count);if(error||!count)goto fail;
  size_t chosen=count;int32_t points=0;if((error=ssx3_native_equipment_profile_points(profile,&points)))goto fail;
  for(size_t i=0;i<count;i++){
   const struct ssx3_bolt_detail *detail=&profile->catalog->details[indices[i]];
   if(!(detail->flags&4u)||(detail->flags&0x20u))continue;
   int32_t id=profile->catalog->records[indices[i]].equipment_id;
   if(id<0||(size_t)id>=profile->reverse_count||profile->reverse[id]<0||
      (size_t)profile->reverse[id]>=profile->count||(profile->entries[profile->reverse[id]].attributes&4u))continue;
   int accepted=0;int32_t delta=0;
   error=ssx3_native_equipment_profile_preview(profile,id,&delta,&accepted);if(error)goto fail;
   uint32_t sum=(uint32_t)points+(uint32_t)delta;int32_t signed_sum;memcpy(&signed_sum,&sum,4);
   if(accepted&&signed_sum<=3392){chosen=i;break;}
  }
  if(chosen==count)for(size_t i=0;i<count;i++)if((profile->catalog->details[indices[i]].flags&0x20u)!=0){chosen=i;break;}
  if(chosen==count)for(size_t i=0;i<count;i++){
   const struct ssx3_bolt_detail *detail=&profile->catalog->details[indices[i]];
   if((detail->flags&0x24u)!=4u)continue;
   int accepted=0;int32_t delta=0,id=profile->catalog->records[indices[i]].equipment_id;
   error=ssx3_native_equipment_profile_preview(profile,id,&delta,&accepted);if(error)goto fail;
   uint32_t sum=(uint32_t)points+(uint32_t)delta;int32_t signed_sum;memcpy(&signed_sum,&sum,4);
   if(accepted&&signed_sum<=3392){chosen=i;break;}}
  if(chosen==count){error=ENODATA;goto fail;}if(chosen>255){error=EOVERFLOW;goto fail;}
  size_t record=indices[chosen];int16_t old_slot=profile->reverse[profile->catalog->records[record].equipment_id];
  if(old_slot<0||(size_t)old_slot>=profile->count){error=EINVAL;goto fail;}uint16_t old_flags=profile->entries[old_slot].attributes;
  if(!ssx3_ui_menu_select_index(menu,(uint8_t)chosen,&error)||!ssx3_ui_menu_action(menu,0,&error))goto fail;if(profile->catalog->details[record].flags&0x20u)category=profile->catalog->records[record].equipment_id;
  else {
   /* A mandatory default can reselect a previously inactive item. The real
    * accepted action still admits 81CB0 even when the stored bit is unchanged. */
   if(((old_flags^profile->entries[old_slot].attributes)&4u)==0&&
      (s->actors[player].state_flags[1]||s->actors[player].state_flags[3])){error=EIO;goto fail;}
   toggled=1;
  }
 }
 if(!toggled){error=EIO;goto fail;}
 stage="actual refreshed actor and image";
 for(unsigned attempt=0;attempt<5000;attempt++){
  if(!ssx3_native_file_pump_actor(s->process->files,&error))goto fail;
  if(ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)goto fail;
  ssx3_native_renderer_frame(s->process->renderer,banks);
  if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error?s->process->renderer->native_error:EIO;goto fail;}
  if(!ssx3_scene_asset_poll(&s->scene_assets,s->process->files,NULL,s->process->file_priority)){error=EIO;goto fail;}
  error=ssx3_native_first_state_update_actors(s);if(error)goto fail;
  int base_ready=0;const char *path=ssx3_equipment_icon_base((unsigned)character);
  for(unsigned i=0;i<256;i++){const struct ssx3_scene_asset_entry *entry=&s->scene_assets.groups[character][i];
   if(entry->state==1&&path&&!strcmp(entry->path,path)){base_ready=1;break;}}
  if(base_ready&&s->actors[player].state_flags[0]&&s->actors[player].state_flags[1]&&s->actors[player].state_flags[3]&&
     s->actors[player].effects_visible&&s->actors[player].draw_visible)break;
  if(attempt==4999){error=ETIMEDOUT;goto fail;}if(nanosleep(&delay,NULL)){error=errno;goto fail;}
 }
 stage="actual actor and screen draw";unsigned bank=(unsigned)(s->process->renderer->frame_number%2);size_t before=banks->bank[bank].used;
 error=ssx3_native_first_state_draw_actors(s,renderer);if(error)goto fail;
 if(banks->bank[bank].used<=before){error=EIO;goto fail;}
 if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&renderer->view)){error=EIO;goto fail;}
 for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(s->process->renderer,banks);if(ssx3_renderer_has_error(s->process->renderer)){error=EIO;goto fail;}}
 stage="nested back and actual Setup return";
 for(unsigned i=1;i<depth;i++)if(!ssx3_ui_menu_action(menu,1,&error))goto fail;
 if(!ssx3_ui_menu_action(menu,1,&error))goto fail;
 *setup=ssx3_fe_character_setup_context(s->character_setup);
 if(!*setup||!(*setup)->registered||(*setup)->identity!=12){error=EIO;goto fail;}
 if((error=ssx3_test_fe_wait_active(s,*setup)))goto fail;equipment=NULL;
 /* Exercise the real 86E50 purchase-mode arguments as a component input; this
  * does not claim that the separate Lodge caller has been converted. */
 stage="purchase-mode owner";
 if(!ssx3_game_services_characters(s->process->services,&characters,&error))goto fail;
 saved_credit=characters->profiles[player][character].progress[0];credit_saved=1;
 characters->profiles[player][character].progress[0]=1000000;
 /* This separate component supplies the real Lodge constructor arguments.
  * It has no Lodge menu action to transition Setup out: retire that isolated
  * predecessor through its allocation owner before registering the new root. */
 if(!ssx3_native_first_state_destroy_context(s,*setup)){error=EBUSY;goto fail;}
 *setup=NULL;
 if(!ssx3_fe_equipment_construct(&s->equipment_context,s,(uint8_t)player,1,1,&error))goto fail;
 equipment=ssx3_fe_equipment_ui(s->equipment_context);
 if(ssx3_ui_engine_register_primary(s->ui_engine,equipment)!=SSX3_UI_ENGINE_OK){error=EIO;goto fail;}*setup=NULL;
 if((error=ssx3_test_fe_wait_active(s,equipment)))goto fail;
 m=ssx3_ui_graph_find(&equipment->first_screen->graph,ssx3_ui_name_id("MnuGroups"));
 if(!m||!m->definition||m->definition->node_kind!=3){error=EINVAL;goto fail;}menu=(void *)m;
 uint32_t filter_value=0;if(!ssx3_game_services_equipment_filter_value(s->process->services,player,&filter_value,&error))goto fail;
 int32_t filter=(filter_value==19||filter_value==20)?2:filter_value==21?3:1;category=-1;depth=0;int opened=0;int32_t purchased=-1,price=0;
 for(;depth<20&&!opened;depth++){
  error=ssx3_native_equipment_catalog_list(profile,category,1,filter,indices,0x20d,&count);if(error||!count)goto fail;
  size_t chosen=count;for(size_t i=0;i<count;i++){
   const struct ssx3_bolt_detail *d=&profile->catalog->details[indices[i]];
   if((d->flags&0x24u)==4u&&d->names[7]&&ssx3_native_equipment_record_price(d)>0){chosen=i;break;}}
  if(chosen==count)for(size_t i=0;i<count;i++)if((profile->catalog->details[indices[i]].flags&0x20u)!=0){chosen=i;break;}
  if(chosen==count||chosen>255){error=ENODATA;goto fail;}size_t record=indices[chosen];
  if(!ssx3_ui_menu_select_index(menu,(uint8_t)chosen,&error))goto fail;
  if(!(profile->catalog->details[record].flags&0x20u)){
   stage="actual delayed purchase icon publication";int published=0;
   for(unsigned attempt=0;attempt<5000;attempt++){
    if(!ssx3_native_file_pump_actor(s->process->files,&error))goto fail;
    if(ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)goto fail;
    ssx3_native_renderer_frame(s->process->renderer,banks);
    if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error?s->process->renderer->native_error:EIO;goto fail;}
    if(!ssx3_scene_asset_poll(&s->scene_assets,s->process->files,NULL,s->process->file_priority)){error=EIO;goto fail;}
    struct ssx3_ui_object *icon=ssx3_ui_graph_find(&equipment->first_screen->graph,ssx3_ui_name_id("largeshape"));
    if(icon&&icon->definition&&icon->definition->node_kind==1&&(icon->flags&0x40u)&&
       ((struct ssx3_ui_sprite *)icon)->fallback_texture_selector>=0){published=1;break;}
    if(nanosleep(&delay,NULL)){error=errno;goto fail;}
   }
   if(!published){error=ETIMEDOUT;goto fail;}
   if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&renderer->view)){error=EIO;goto fail;}
   /* The first frame sorts this draw; the next executes its prior-bank tail.
    * Consume that actual work before the isolated UI-only modal/back pump
    * can retire the icon owner. Production renders between UI updates. */
   for(unsigned i=0;i<2;i++){ssx3_native_renderer_frame(s->process->renderer,banks);if(ssx3_renderer_has_error(s->process->renderer)){error=EIO;goto fail;}}
  }
  if(!ssx3_ui_menu_action(menu,0,&error))goto fail;
  if(profile->catalog->details[record].flags&0x20u)category=profile->catalog->records[record].equipment_id;
  else {purchased=profile->catalog->records[record].equipment_id;price=ssx3_native_equipment_record_price(&profile->catalog->details[record]);opened=1;}
 }
 if(!opened){error=ENODATA;goto fail;}
 struct ssx3_ui_context *modal=s->ui_engine->first_primary_context;
 if(!modal||modal==equipment||modal->identity!=7||modal->parent!=equipment){error=EIO;goto fail;}
 if((error=ssx3_test_fe_wait_active(s,modal)))goto fail;
 struct ssx3_ui_object *yes=ssx3_ui_graph_find(&modal->first_screen->graph,ssx3_ui_name_id("yes"));
 if(!yes||!yes->parent||!yes->parent->definition||yes->parent->definition->node_kind!=3){error=EINVAL;goto fail;}
 struct ssx3_ui_menu *yes_menu=(void *)yes->parent;unsigned yes_index=0;struct ssx3_ui_object *child=yes_menu->group.first;
 while(child&&child!=yes){child=child->next;++yes_index;}
 if(!child||yes_index>255||!ssx3_ui_menu_select_index(yes_menu,(uint8_t)yes_index,&error)||!ssx3_ui_menu_action(yes_menu,0,&error))goto fail;
 stage="actual purchase retirement";
 for(unsigned attempt=0;s->ui_engine->first_primary_context==modal;attempt++){
  if(!ssx3_native_file_pump_actor(s->process->files,&error)||ssx3_native_ui_engine_update(s->ui_engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK)goto fail;
  if(attempt==9999){error=ETIMEDOUT;goto fail;}if(nanosleep(&delay,NULL)){error=errno;goto fail;}}
 if(purchased<0||(size_t)purchased>=profile->reverse_count||profile->reverse[purchased]<0||
    !(profile->entries[profile->reverse[purchased]].attributes&2u)||
    characters->profiles[player][character].progress[0]!=(uint32_t)(1000000-price)){error=EIO;goto fail;}
 stage="purchase-mode return";for(unsigned i=1;i<depth;i++)if(!ssx3_ui_menu_action(menu,1,&error))goto fail;
 if(!ssx3_ui_menu_action(menu,1,&error))goto fail;
 *setup=ssx3_fe_character_setup_context(s->character_setup);
 if(!*setup||!(*setup)->registered||(*setup)->identity!=12){error=EIO;goto fail;}
 if((error=ssx3_test_fe_wait_active(s,*setup)))goto fail;equipment=NULL;success=1;
fail:
 if(!success&&!error)error=EIO;
 if(credit_saved)characters->profiles[player][character].progress[0]=saved_credit;
 if(saved_owner){memcpy(profile->entries,saved,sizeof saved);int restore=ssx3_native_first_state_refresh_equipment(s,player,profile);if(restore&&!error)error=restore;
  if(success&&!error)for(unsigned attempt=0;attempt<5000;attempt++){
   if(!ssx3_native_file_pump_actor(s->process->files,&error))break;
   ssx3_native_renderer_frame(s->process->renderer,banks);
   if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error?s->process->renderer->native_error:EIO;break;}
   if(!ssx3_scene_asset_poll(&s->scene_assets,s->process->files,NULL,s->process->file_priority)){error=EIO;break;}
   error=ssx3_native_first_state_update_actors(s);if(error)break;
   if(s->actors[player].state_flags[1]&&s->actors[player].state_flags[3])break;
   if(attempt==4999){error=ETIMEDOUT;break;}if(nanosleep(&delay,NULL)){error=errno;break;}
  }
 }
 if(error)fprintf(stderr,"Equipment fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
 return error;
}
