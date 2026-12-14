#include "frontend/riders/rider_bio.h"
#include "frontend/riders/character_setup.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/selector.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/text_list.h"
#include "frontend/ui/render.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include <errno.h>
#include <stdio.h>
int ssx3_test_fe_wait_active(struct ssx3_native_first_state *,struct ssx3_ui_context *);

/* Caller supplies an actual registered Rider owner. On success it receives
 * the real Rider returned by the Bio back factory. Player is never fabricated. */
int ssx3_test_fe_rider_bio(struct ssx3_native_first_state *s,struct ssx3_ui_context **rider,
 struct ssx3_command_banks *banks,struct ssx3_renderer_process *renderer)
{
 if(!s||!rider||!*rider||!(*rider)->registered||(*rider)->identity!=13||!banks||!renderer||s->rider_bio_context)return EINVAL;
 int error=0;const char *stage="real rider factory";struct ssx3_ui_context *bio=NULL;int32_t character=-1;
 unsigned player=(uint8_t)(*rider)->equipment_category;
 if(player>=2||!ssx3_game_services_current_character(s->process->services,player,&character,&error)||character<0||character>=10)goto fail;
 stage="actual Rider activation after modal retirement";
 error=ssx3_test_fe_wait_active(s,*rider);if(error)goto fail;
 if(!(*rider)->first_screen){error=EINVAL;goto fail;}
 struct ssx3_ui_object *choice=NULL;struct ssx3_ui_menu *menu=NULL;unsigned index=0;
 for(size_t i=0;i<(*rider)->first_screen->graph.count;i++){struct ssx3_ui_object *item=(*rider)->first_screen->graph.objects[i];
  if(item&&item->command==9&&item->parent&&item->parent->definition&&item->parent->definition->node_kind==3){choice=item;menu=(void *)item->parent;break;}}
 if(!choice||!menu){error=EINVAL;goto fail;}struct ssx3_ui_object *entry=menu->group.first;
 while(entry&&entry!=choice){entry=entry->next;++index;}
 if(!entry||index>255||!ssx3_ui_menu_select_index(menu,(uint8_t)index,&error)||!ssx3_ui_menu_action(menu,0,&error))goto fail;
 bio=ssx3_fe_rider_bio_ui(s->rider_bio_context);
 if(!bio||!bio->registered||bio->identity!=15||bio->equipment_category!=(int8_t)player){error=EIO;goto fail;}
 *rider=NULL;
 stage="real Bio activation and Rider retirement";error=ssx3_test_fe_wait_active(s,bio);if(error)goto fail;
 struct ssx3_ui_object *v=ssx3_ui_graph_find(&bio->first_screen->graph,ssx3_ui_name_id("ListBox0000"));
 if(!v||!v->definition||v->definition->node_kind!=2){error=EINVAL;goto fail;}struct ssx3_ui_selector *selector=(void *)v;
 if(selector->count!=4){error=EIO;goto fail;}
 static const char *const names[]={"Moby","Kaori","Allegra","Mac","Zoe","Griff","Elise","Nate","Psymon","Viggo"};
 static const char *const family[]={"DNA","FAVES","QNA"};
 for(unsigned tab=0;tab<4;tab++){
  stage="real tab selection";if(tab&&!ssx3_ui_selector_choose(selector,(uint8_t)tab,&error))goto fail;
  if(tab<3){char node[24],key[48];snprintf(node,sizeof node,"%s1",family[tab]);snprintf(key,sizeof key,"kT_%s1%s",family[tab],names[character]);
   struct ssx3_ui_object *text=ssx3_ui_graph_find(&bio->first_screen->graph,ssx3_ui_name_id(node));
   if(!text||!text->definition||text->definition->node_kind!=7||((struct ssx3_ui_text *)text)->text_key!=ssx3_ui_name_id(key)){error=EIO;goto fail;}
  }else{struct ssx3_ui_object *text=ssx3_ui_graph_find(&bio->first_screen->graph,ssx3_ui_name_id("BIOAutoScrollText"));
   if(!text||!text->definition||text->definition->node_kind!=16||!((struct ssx3_ui_text_list *)text)->row_count){error=EIO;goto fail;}}
  stage="actual Bio GPU draw";if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&renderer->view)){error=s->ui_engine->native_error?s->ui_engine->native_error:EIO;goto fail;}
  ssx3_native_renderer_frame(s->process->renderer,banks);if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error;goto fail;}
 }
 stage="actual Bio back operation";if(!ssx3_ui_selector_back(selector,&error))goto fail;
 *rider=ssx3_fe_character_setup_context(s->character_setup);
 if(!*rider||!(*rider)->registered||(*rider)->identity!=13||(*rider)->equipment_category!=(int8_t)player){error=EIO;goto fail;}
 error=ssx3_test_fe_wait_active(s,*rider);if(error)goto fail;
 bio=NULL;
 return 0;
fail:
 if(!error)error=EIO;fprintf(stderr,"Rider Bio fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
 bio=ssx3_fe_rider_bio_ui(s->rider_bio_context);
 if(bio&&!ssx3_native_first_state_destroy_context(s,bio))fprintf(stderr,"Rider Bio fixture retained live context\n");
 return error;
}
