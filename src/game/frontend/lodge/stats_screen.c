#include "frontend/lodge/stats_screen.h"
#include "frontend/lodge/stats.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/modes/game_mode.h"
#include "services/game/game_music.h"
#include "frontend/riders/character_process.h"
#include "frontend/mountain/map.h"
#include "frontend/ui/context_registration.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/text.h"
#include "frontend/ui/input.h"
#include "frontend/ui/preferences.h"
#include "frontend/ui/controller_overlay.h"
#include "services/game/game_action_owner.h"
#include "input/controller.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_fe_lodge_stats {struct ssx3_fe_ui_context context;struct ssx3_fe_lodge_stats **slot;struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;struct ssx3_ui_context *successor;struct ssx3_lodge_stats values;struct ssx3_character_settings *mapped,*raw,*live;
 unsigned phase,transfer;int sticky_error;};
static const struct ssx3_ui_context_ops ops;
static int destroy(struct ssx3_ui_context_owner *owner,struct ssx3_ui_context *base)
{struct ssx3_fe_lodge_stats *o=(void *)base;if(!o||owner!=&o->frontend->context_owner)return 0;int e=0;return ssx3_fe_lodge_stats_close(&o,&e);}
struct ssx3_ui_context *ssx3_fe_lodge_stats_ui(struct ssx3_fe_lodge_stats *o){return o?&o->context.base:NULL;}
int ssx3_fe_lodge_stats_construct(struct ssx3_fe_lodge_stats **slot,struct ssx3_native_first_state *f,int *error)
{if(!error)return 0;*error=0;if(!slot||(*slot&&!(*slot)->context.base.registered)||!f||!f->process||!f->ui_engine||!f->fe_delegate||!f->process->selected_cursor||!f->process->process_context){*error=EINVAL;return 0;}
 struct ssx3_fe_lodge_stats *o=calloc(1,sizeof *o);if(!o){*error=ENOMEM;return 0;}ssx3_fe_ui_context_construct(&o->context,f->ui_engine);o->slot=slot;o->frontend=f;
 o->context.base.identity=42;o->context.base.equipment_category=0;o->context.base.ops=&ops;o->context.base.allocation_owner=&f->context_owner;o->context.base.destroy_allocation=destroy;*slot=o;*f->process->selected_cursor=-1;
 return ssx3_fe_ui_delegate_player_controller(f->fe_delegate,0,&o->context.base.controller_mask,error);}
int ssx3_fe_lodge_stats_close(struct ssx3_fe_lodge_stats **slot,int *error)
{if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}struct ssx3_fe_lodge_stats *o=*slot;if(!o)return 1;if(o->context.base.registered){*error=EBUSY;return 0;}
 if(o->successor&&o->transfer<2){if(!ssx3_ui_context_retire(o->successor)){*error=EBUSY;return 0;}o->successor=NULL;}
 ssx3_ui_context_close(&o->context.base);if(o->slot&&*o->slot==o)*o->slot=NULL;free(o);*slot=NULL;return 1;}
static struct ssx3_ui_object *node(struct ssx3_fe_lodge_stats *o,const char *name){return o->screen?ssx3_ui_graph_find(&o->screen->graph,ssx3_ui_name_id(name)):NULL;}
static void visible(struct ssx3_fe_lodge_stats *o,const char *name,int show){struct ssx3_ui_object *v=node(o,name);if(v)ssx3_ui_object_set_visible(v,show);}
static int text(struct ssx3_fe_lodge_stats *o,const char *name,const char *value,int *error)
{struct ssx3_ui_object *v=node(o,name);if(!v)return 1;if(!v->definition||v->definition->node_kind!=7||!value||!o->frontend->process->text_globals){*error=EINVAL;return 0;}
 size_t n=strlen(value);if(n>=512){*error=EOVERFLOW;return 0;}uint16_t wide[512];for(size_t i=0;i<=n;i++)wide[i]=(uint8_t)value[i];((struct ssx3_ui_text *)v)->text_key=0;return ssx3_ui_text_set_wide((void *)v,wide,n,&o->frontend->process->text_globals->separator,error);}
static int key(struct ssx3_fe_lodge_stats *o,const char *name,const char *value,int *error)
{struct ssx3_ui_object *v=node(o,name);if(!v)return 1;if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(value);v->flags&=~UINT32_C(4);return 1;}
static int target_rows(struct ssx3_fe_lodge_stats *o,int freestyle,int *error)
{
 static const int32_t race[]={14,0,1,15,2,3,16,4},fs[]={14,5,8,11,15,6,9,12,16,7,10,13};
 static const int peaks[]={0,0,0,1,1,1,2,2};const struct ssx3_frontend_map_catalog *cat=&o->frontend->process->process_context->game_mode.map_catalog;
 int offset=freestyle?o->values.freestyle_offset:o->values.race_offset,count=freestyle?o->values.freestyle_count:o->values.race_count;
 int gold=freestyle?o->values.freestyle_gold:o->values.race_gold;uint32_t mask=freestyle?o->values.freestyle_gold_mask:o->values.race_gold_mask;
 visible(o,freestyle?"fs_arrowup":"race_arrowup",offset>0);visible(o,freestyle?"fs_arrowdown":"race_arrowdown",offset+5<count);
 char value[128];snprintf(value,sizeof value,"%d / %d",gold,count);if(!text(o,freestyle?"fs_medals":"race_medals",value,error))return 0;
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(o->frontend->process->services,&config,error))return 0;
 for(int row=0;row<5;row++){int index=offset+row,show=index<count;char peak[32],track[32],score[32],medal[32];
  snprintf(peak,sizeof peak,freestyle?"fs_peakNum%d":"race_peakNum%d",row);snprintf(track,sizeof track,freestyle?"fs_track%d":"race_track%d",row);
  snprintf(score,sizeof score,freestyle?"fs_points%d":"time%d",row);snprintf(medal,sizeof medal,freestyle?"fs_medal%d":"race_medal%d",row);
  if(!show){visible(o,peak,0);visible(o,track,0);visible(o,score,0);visible(o,medal,0);continue;}
  int course=freestyle?fs[index]:race[index];if(course<0||course>=23){*error=EINVAL;return 0;}
  snprintf(value,sizeof value,"%d",freestyle?index/4+1:peaks[index]+1);if(!text(o,peak,value,error))return 0;
  snprintf(value,sizeof value,(freestyle?index%4==0:index%3==0)?(freestyle?"%s Jam":"%s Race"):"%s",cat->course_name[course]);if(!text(o,track,value,error))return 0;
  int type=freestyle?(index%4==0?5:ssx3_frontend_map_event_type(course)):(index%3==0?4:0);int32_t target;
  if(!ssx3_lodge_stats_target(cat,course,type,&target)){*error=EINVAL;return 0;}
  if(freestyle){snprintf(value,sizeof value,"%d",target);if(!text(o,score,value,error))return 0;}
  else {const char *time=NULL;int e=ssx3_frontend_map_format_time(&o->frontend->process->process_context->game_mode,config,target,&time);if(e){*error=e;return 0;}if(!text(o,score,time,error))return 0;}
  visible(o,medal,(mask&(1u<<(unsigned)index))!=0);
 }
 return 1;
}
/* The catalog owns the eight 31BE0/31E20 strings decoded from actual title data. */
static int highlights(struct ssx3_fe_lodge_stats *o,int *error)
{
 static const char *const family[]={"kT_STATStayOnRail","kT_STATHoldHandplt","kT_STATStayInAir","kT_STATKOPeopleRace","kT_STATDoUberGrind","kT_STATDoSupUber","kT_STATGetPoints","kT_CMNDoXCombo"};
 const struct ssx3_frontend_map_catalog *catalog=&o->frontend->process->process_context->game_mode.map_catalog;
 int off=o->values.high_offset;visible(o,"HL_arrowup",off>0);visible(o,"HL_arrowdown",off+3<24);
 for(int row=1;row<=3;row++){int index=off+row-1,group=index/3,level=index%3;char node_name[32],value[128],locale[64];
  if(group<0||group>=8){*error=EINVAL;return 0;}
  snprintf(node_name,sizeof node_name,"hl%d",row);snprintf(locale,sizeof locale,"%s%d",family[group],level+1);if(!key(o,node_name,locale,error))return 0;
  uint32_t word=o->live->secondary_counters[group/4];uint8_t byte=(uint8_t)(word>>(8u*(group%4)));int8_t unlocked;memcpy(&unlocked,&byte,1);int have=level<unlocked;
  snprintf(node_name,sizeof node_name,"checkmark%d",row);visible(o,node_name,have);snprintf(node_name,sizeof node_name,"checkbox%d",row);visible(o,node_name,!have);
  snprintf(node_name,sizeof node_name,"hlsec%d",row);snprintf(value,sizeof value,"%s Monster Trick",catalog->lodge_trick_name[group]);if(!text(o,node_name,value,error))return 0;
  snprintf(node_name,sizeof node_name,"hlsec%da",row);if(have){if(!text(o,node_name,catalog->lodge_trick_detail[group],error))return 0;}else if(!key(o,node_name,"kT_FEUnlockMonsterTrick",error))return 0;
 }
 return 1;
}
static int signed_result(const struct ssx3_character_settings *s,unsigned index)
{int32_t n;memcpy(&n,&s->results[index],4);return n;}
static int personal(struct ssx3_fe_lodge_stats *o,int *error)
{
 static const char *const names[]={"ko","handplants","ubers","superubers","ubergrinds","longrail","airtime"};
 static const unsigned values[]={0,10,2,4,6,12,14},events[]={1,11,3,5,7,13,15};
 const struct ssx3_frontend_map_catalog *cat=&o->frontend->process->process_context->game_mode.map_catalog;
 for(unsigned i=0;i<7;i++){int32_t n=signed_result(o->live,values[i]);char number[64],event_name[160],node_name[48];
  if(n<=0){strcpy(number,"-");strcpy(event_name,"- - -");}
  else {if(i==1||i==6)snprintf(number,sizeof number,"%d sec.",n);else if(i==5)snprintf(number,sizeof number,"%0.1f m.",ssx3_native_pc24_divide_memory((double)ssx3_native_original_i32_f32(n),100.0f));else snprintf(number,sizeof number,"%d",n);
   int32_t course=signed_result(o->live,events[i]);if(course<0||course>=23){*error=EINVAL;return 0;}snprintf(event_name,sizeof event_name,"[%s]",cat->course_name[course]);}
  if(!text(o,names[i],number,error))return 0;snprintf(node_name,sizeof node_name,"%s_event",names[i]);if(!text(o,node_name,event_name,error))return 0;
 }
 if(!key(o,"favoriteEvent_label","kT_ovrcmnBestCombo",error))return 0;
 int32_t combo=signed_result(o->live,8);char value[32];if(combo<1)strcpy(value,"-");else snprintf(value,sizeof value,"%d",combo);return text(o,"favoriteEvent",value,error);
}
static void groups(struct ssx3_fe_lodge_stats *o)
{
 static const char *const groups[]={"highlights","race_platinum","freestyle_platinum","ridersbest"};
 for(int i=0;i<4;i++)visible(o,groups[i],i==o->values.page);
 visible(o,"horizontal dash",o->values.page==1||o->values.page==2);visible(o,"vertical dash",o->values.page==1||o->values.page==2);
}
static int refresh_page(struct ssx3_fe_lodge_stats *o,int *error)
{switch(o->values.page){case 0:return highlights(o,error);case 1:return target_rows(o,0,error);case 2:return target_rows(o,1,error);case 3:return personal(o,error);default:*error=EINVAL;return 0;}}
static int menus(struct ssx3_fe_lodge_stats *o,int *error)
{
 static const char *const names[]={"highlightsMenu","race_platinumdummyMenu","fs_platinumdummyMenu","ridersbestDummyMenu"};
 for(unsigned i=0;i<4;i++){struct ssx3_ui_object *v=node(o,names[i]);if(v&&!ssx3_ui_node_set_active(v,(int)i==o->values.page,error))return 0;}
 return refresh_page(o,error);
}
static int activate(struct ssx3_ui_context *b,int *error)
{struct ssx3_fe_lodge_stats *o=(void *)b;struct ssx3_native_first_state_process *p=o->frontend->process;if(o->sticky_error){*error=o->sticky_error;return 0;}
 if(!o->phase){enum ssx3_ui_engine_status st=ssx3_ui_engine_open_screen(b->engine,&o->screen,b,ssx3_ui_name_id("35car_stat"),p->ui_object_initial);if(st!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EIO;goto fail;}o->phase=1;}
 if(o->phase==1){if(ssx3_ui_event_enqueue(&o->screen->events,0,0)!=SSX3_UI_ACTION_OK){*error=ENOMEM;goto fail;}o->phase=2;}
 if(o->phase==2){if(!ssx3_game_services_lodge_stats_inputs(p->services,&o->mapped,&o->raw,&o->live,error))goto fail;ssx3_lodge_stats_prepare(&o->values,o->mapped,o->raw);groups(o);o->phase=3;}
 if(o->phase==3){if(!p->audio||!ssx3_native_game_audio_set_mode(p->audio,8,error))goto fail;o->phase=4;}return 1;
fail:o->sticky_error=*error?*error:EIO;return 0;}
static int transition(struct ssx3_ui_context *b,int request,int *complete,int *error)
{if(!complete||!error)return 0;*complete=0;*error=0;return !request||highlights((void *)b,error);}
static int apply(struct ssx3_ui_context *b,int value,int *error)
{(void)value;struct ssx3_fe_lodge_stats *o=(void *)b;struct ssx3_ui_object *menu=node(o,"Menu");if(menu){uint8_t *pref=NULL;
 if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,42,&pref)){*error=EINVAL;return 0;}if(!ssx3_ui_menu_select_index((void *)menu,*pref,error))return 0;}
 if(b->first_screen&&!ssx3_ui_screen_set_active(b->first_screen,1,error))return 0;return menus(o,error);}
static int poll(struct ssx3_ui_context *b,int *complete,int *error){(void)b;if(!complete||!error)return 0;*complete=0;*error=0;return 1;}
static void deactivate(struct ssx3_ui_context *b,int value)
{(void)value;struct ssx3_fe_lodge_stats *o=(void *)b;struct ssx3_ui_object *menu=node(o,"Menu");if(menu){uint8_t *pref=NULL;
 if(!menu->definition||menu->definition->node_kind!=3||!ssx3_ui_preferences_bind(&o->frontend->process->menu_preferences,42,&pref)){if(!b->engine->native_error)b->engine->native_error=EINVAL;return;}*pref=((struct ssx3_ui_menu *)menu)->selected_index;}}
static int close_screens(struct ssx3_ui_context *b,int *error){if(!error)return 0;*error=0;struct ssx3_fe_lodge_stats *o=(void *)b;ssx3_ui_context_close_screens(b);o->screen=NULL;o->phase=0;return 1;}
static int notice(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,int *error)
{if(!error)return 0;*error=0;if(!v||code!=6)return 1;struct ssx3_fe_lodge_stats *o=(void *)b;
 if(!o->transfer){if(!ssx3_fe_delegate_create_back(o->frontend,b,v->command,&o->successor,error))return 0;if(!o->successor)return 1;o->transfer=1;}
 if(o->transfer==1){enum ssx3_ui_engine_status st=ssx3_ui_engine_register_primary(b->engine,o->successor);if(st!=SSX3_UI_ENGINE_OK){*error=b->engine->native_error?b->engine->native_error:EINVAL;return 0;}o->transfer=2;}return 1;}
static int query(struct ssx3_ui_context *b,struct ssx3_ui_object *v,uint32_t code,uint32_t index,uint32_t *answer,int *error)
{(void)b;(void)v;(void)index;if(!answer||!error)return 0;*error=0;*answer=code==6||code==8||code==9?0x100u:0x101u;return 1;}
static int action(struct ssx3_fe_lodge_stats *o,const char *name,int *error)
{const struct ssx3_ui_action *a=ssx3_ui_action_by_id(&o->screen->actions,ssx3_ui_name_id(name));if(a&&a->number!=UINT16_MAX&&ssx3_ui_event_enqueue(&o->screen->events,a->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}return 1;}
int ssx3_fe_lodge_stats_page(struct ssx3_fe_lodge_stats *o,int direction,int *error)
{if(!error)return 0;*error=0;if(!o||!o->screen||(direction!=-1&&direction!=1)){*error=EINVAL;return 0;}
 if(!action(o,direction<0?"hll":"hlr",error))return 0;o->values.page=(o->values.page+(direction<0?3:1))%4;if(!menus(o,error))return 0;groups(o);return 1;}
static int pre_input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *b,int *consumed,int *error)
{if(!consumed||!error)return 0;*consumed=0;*error=0;struct ssx3_fe_lodge_stats *o=(void *)b;int left=0,right=0,up=0,down=0;unsigned sound=0;
 if(!ssx3_native_ui_input_action(input,0x74,&left)||(!left&&!ssx3_native_ui_input_action(input,0x75,&right))){*error=EIO;return 0;}
 if(left||right){if(!ssx3_fe_lodge_stats_page(o,left?-1:1,error))return 0;*consumed=1;sound=1;}
 if(o->values.page!=3&&(!ssx3_native_ui_input_action(input,0x72,&up)||(!up&&!ssx3_native_ui_input_action(input,0x73,&down)))){*error=EIO;return 0;}
 if(up||down){int *offset=NULL,limit=0;const char *up_name=NULL,*down_name=NULL;
  if(o->values.page==0){offset=&o->values.high_offset;limit=21;up_name="high up";down_name="high down";}
  else if(o->values.page==1){offset=&o->values.race_offset;limit=o->values.race_count-5;up_name="race up";down_name="race down";}
  else if(o->values.page==2){offset=&o->values.freestyle_offset;limit=o->values.freestyle_count-5;up_name="free up";down_name="free down";}
  if(offset){if((up&&*offset>0)||(down&&*offset<limit)){*offset+=up?-1:1;if(!refresh_page(o,error)||!action(o,up?up_name:down_name,error))return 0;*consumed=1;sound=2;}else sound=4;}}
 struct ssx3_ui_sound *s=b->engine->sound;if(s&&(!s->play||!s->play(s,sound,error))){if(!*error)*error=ENOTSUP;return 0;}return 1;}
static int input(struct ssx3_native_ui_input *input,struct ssx3_ui_context *b)
{struct ssx3_fe_lodge_stats *o=(void *)b;struct ssx3_native_first_state_process *p=o->frontend->process;int error=0;int32_t controller=-1;*p->selected_cursor=-1;
 if(!ssx3_game_services_active_controller(p->services,0,&controller,&error))goto fail;if(controller!=-1){if(controller<0||controller>=4||!p->actions||!p->actions->controller_slots[controller]||!p->actions->controller_slots[controller]->device){error=ENODEV;goto fail;}
  if(!ssx3_native_controller_has_handle(p->actions->controller_slots[controller]->device))*p->selected_cursor=controller;}
 if(!ssx3_native_ui_input_fe_update(input,b)){error=b->engine->native_error?b->engine->native_error:EIO;goto fail;}return 1;
fail:if(!b->engine->native_error)b->engine->native_error=error?error:EIO;return 0;}
static void draw(struct ssx3_ui_context *b,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{struct ssx3_fe_lodge_stats *o=(void *)b;ssx3_fe_ui_context_draw_screens(b,r,banks);int32_t c=*o->frontend->process->selected_cursor;
 if(c!=-1){int error=0;if(c<0||c>=32||!ssx3_native_ui_controller_overlay_draw(o->frontend,r,banks,1u<<(unsigned)c,&error))if(!r->native_error)r->native_error=error?error:EIO;}}
static int command(struct ssx3_ui_context *b,struct ssx3_ui_screen *s,uint32_t value){(void)b;(void)s;(void)value;return 0;}
static const struct ssx3_ui_context_ops ops={.activate=activate,.transition=transition,.apply_activation=apply,.poll_deactivation=poll,.deactivate=deactivate,.close_screens=close_screens,.update_input=input,.pre_screen_input=pre_input,.draw=draw,.handle_command=command,.menu_query=query,.menu_notify=notice};
