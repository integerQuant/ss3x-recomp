#include "frontend/mountain/map_ui.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/context.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/text.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/sprite.h"
#include "services/numeric/renderer_numeric.h"
#include "frontend/mountain/map.h"
#include "services/game/game_services.h"
#include "services/modes/game_mode.h"
#include "services/game/game_configuration.h"
#include "frontend/riders/character_process.h"
#include <string.h>
#include <errno.h>
#include <stdio.h>
static struct ssx3_ui_object *node(struct ssx3_ui_screen *s,const char *name)
{return ssx3_ui_graph_find(&s->graph,ssx3_ui_name_id(name));}
static struct ssx3_ui_object *context_node(struct ssx3_ui_screen *s,const char *name)
{return s?ssx3_ui_context_find(s->context,ssx3_ui_name_id(name)):NULL;}
static int active(struct ssx3_ui_object *o,int yes,int *error)
{return !o||ssx3_ui_node_set_active(o,yes,error);}
static void visible(struct ssx3_ui_object *o,int yes)
{if(o)ssx3_ui_object_set_visible(o,yes);}
static int text(struct ssx3_ui_object *o,const char *key,int *error)
{if(!o)return 1;if(!o->definition||o->definition->node_kind!=7){*error=EINVAL;return 0;}
 ((struct ssx3_ui_text *)o)->text_key=ssx3_ui_name_id(key);o->flags&=~UINT32_C(4);return 1;}
/* B6310 dispatches the common UI +28 four-float setter. The two original
 * title vectors at 2FBCF8 and 2FBD08 both have these authored cells in the
 * USA image; the boolean still chooses the source vector in the original. */
void ssx3_frontend_map_goal_style(struct ssx3_ui_object *o,int disabled)
{
 static const float normal[4]={1.0f,0.0f,0.0f,0.0f};
 static const float unavailable[4]={1.0f,0.0f,0.0f,0.0f};
 if(!o)return;
 const float *v=disabled?unavailable:normal;
 ssx3_ui_node_set_color(o,v);
}
/* B7D90 sets the actual path-node colors. Catalog paths are decoded at the
 * XBE boundary; node lookups and color writes preserve source order. */
int ssx3_frontend_map_paths(struct ssx3_ui_screen *screen,
 const struct ssx3_frontend_map_catalog *catalog,int32_t peak,const char *path,int *error)
{
 if(!error)return 0;*error=0;if(!screen||!catalog||!path){*error=EINVAL;return 0;}
 static const char *const paths[3][6]={
  {"abc1path","ass1path","ara1path","aba1path","bra0path","bhp1path"},
  {"cra3path","cba2path","chp2path","dbc2path","dss2path","dra4path"},
  {"ebc3path","eba3path","ehp3path","era5path","ess3path",NULL}};
 static const uint32_t selected_bits[4]={0x3f800000u,0x3f63e3e4u,0x3e28a8a9u,0x3d109091u};
 static const uint32_t other_bits[4]={0x3f800000u,0x3f5ededfu,0x3f048485u,0x3e088889u};
 float selected[4],other[4];memcpy(selected,selected_bits,sizeof selected);memcpy(other,other_bits,sizeof other);
 int selected_node=node(screen,path)!=NULL;int special_peak=-1,special_group=-1,is_path=0;
 if(!selected_node&&*path){
  for(int p=0;p<3;p++)for(int group=0;group<3;group++){
   char name[32];snprintf(name,sizeof name,"peak%d%s",p+1,group==0?"racegroup":group==1?"fsgroup":"freeridegroup");
   if(!strcmp(path,name)){special_peak=p;special_group=group;}
   if(group<2){snprintf(name,sizeof name,"peak%d%spath",p+1,group==0?"race":"fs");
    if(!strcmp(path,name)){special_peak=p;special_group=group;is_path=1;}}
  }
 }
 if(special_peak>=0){
  unsigned p=(unsigned)special_peak,count=p==2?5u:6u;
  for(unsigned i=0;i<count;i++){struct ssx3_ui_object *o=node(screen,paths[p][i]);if(o)ssx3_ui_node_set_color(o,special_group==2?selected:other);}
  if(special_group<2&&is_path){
   static const char *const selected_paths[3][2][3]={
    {{"abc1path","ara1path","bra0path"},{"abc1path","ass1path",NULL}},
    {{"dbc2path","dra4path",NULL},{"dbc2path","dss2path",NULL}},
    {{"ebc3path","era5path",NULL},{"ebc3path","ess3path",NULL}}};
   for(unsigned i=0;i<3;i++){const char *n=selected_paths[p][special_group][i];if(n){struct ssx3_ui_object *o=node(screen,n);if(o)ssx3_ui_node_set_color(o,selected);}}
  }else if(special_group<2){const struct ssx3_frontend_map_event *events=special_group==0?catalog->first:catalog->second;
   unsigned per=special_group==0?4u:5u;unsigned selected_count=special_group==0?(p==2?2u:3u):4u;
   for(unsigned i=0;i<selected_count;i++){struct ssx3_ui_object *o=node(screen,events[p*per+i].path);if(o)ssx3_ui_node_set_color(o,selected);}}
  return 1;
 }
 if(peak>=0&&peak<3){unsigned p=(unsigned)peak,count=p==2?5u:6u;
  for(unsigned i=0;i<count;i++){struct ssx3_ui_object *o=node(screen,paths[p][i]);
   if(o)ssx3_ui_node_set_color(o,!strcmp(path,paths[p][i])?selected:other);}}
 return 1;
}
/* Initial goal publications in B6620. These nodes are the actual live LUI
 * objects; failures retain all earlier writes so the owner can retire them. */
int ssx3_frontend_map_update_goal_nodes(struct ssx3_ui_screen *screen,
 const uint8_t unavailable_peaks[3],const uint8_t unavailable_goals[4],
 int32_t context_kind,int *error)
{
 if(!error)return 0;*error=0;
 if(!screen||!unavailable_peaks||!unavailable_goals){*error=EINVAL;return 0;}
 for(int peak=2;peak>=0;--peak){char name[8];snprintf(name,sizeof name,"Peak%d",peak+1);
  struct ssx3_ui_object *o=node(screen,name);if(o){o->command=(uint32_t)peak;
   ssx3_frontend_map_goal_style(o,unavailable_peaks[peak]);}}
 struct ssx3_ui_object *mountain=node(screen,"Mountain");
 if(mountain){mountain->command=3;ssx3_frontend_map_goal_style(mountain,0);}
 static const char *const suffix[]={"RaceGoal","FreestyleGoal","FreerideGoal","EarningsGoal"};
 for(unsigned peak=0;peak<3;peak++)for(unsigned kind=0;kind<4;kind++){
  char name[32];snprintf(name,sizeof name,"Peak%u%s",peak+1,suffix[kind]);
  struct ssx3_ui_object *o=node(screen,name);if(!o){*error=EINVAL;return 0;}
  o->command=kind;ssx3_frontend_map_goal_style(o,unavailable_goals[kind]);
  if(kind>=2&&(context_kind==0||context_kind==1)){
   o->flags|=UINT32_C(0x20);ssx3_ui_object_set_visible(o,0);
  }
 }
 return 1;
}
int ssx3_frontend_map_set_tab(struct ssx3_ui_screen *screen,int *map_tab,
 int value,int *error)
{
 if(!error)return 0;*error=0;if(!screen||!map_tab){*error=EINVAL;return 0;}
 /* B6290 stores the source byte first, then publishes its label. */
 *map_tab=(uint8_t)value;
 return text(node(screen,"maptab text"),*map_tab?"kT_BTNShowMap":"kT_BTNShowInfo",error);
}
static const char *const goal_menus[3]={"SPG_Peak1Goals","SPG_Peak2Goals","SPG_Peak3Goals"};
static const char *const event_menus[3][3]={
 {"Peak1RaceLocations","Peak1FreestyleLocations","Peak1FreerideLocations"},
 {"Peak2RaceLocations","Peak2FreestyleLocations","Peak2FreerideLocations"},
 {"Peak3RaceLocations","Peak3FreestyleLocations","Peak3FreerideLocations"}
};

static int hide_menu(struct ssx3_ui_screen *screen,const char *name,int *error)
{
 struct ssx3_ui_object *menu=node(screen,name);
 if(!active(menu,0,error))return 0;
 visible(menu,0);return 1;
}

int ssx3_frontend_map_stage_begin(struct ssx3_ui_screen *screen,int32_t *stage,int *map_tab,
 int32_t requested,int *error)
{
 if(!error)return 0;*error=0;if(!screen||!stage||!map_tab||requested<0||requested>2){*error=EINVAL;return 0;}
 if(!ssx3_frontend_map_set_tab(screen,map_tab,0,error))return 0;
 if(!hide_menu(screen,"SP_PeakList",error))return 0;
 for(unsigned p=0;p<3;p++)if(!hide_menu(screen,goal_menus[p],error))return 0;
 for(unsigned p=0;p<3;p++)for(unsigned g=0;g<3;g++)
  if(!hide_menu(screen,event_menus[p][g],error))return 0;
 if(!hide_menu(screen,"ConfirmMenu",error))return 0;
 *stage=requested;
 return 1;
}
int ssx3_frontend_map_stage_finish(struct ssx3_ui_screen *screen,int32_t stage,
 int32_t peak,int32_t group,int32_t context_kind,int confirming,int confirmation_kind,int *error)
{
 if(!error)return 0;*error=0;if(!screen||stage<0||stage>2){*error=EINVAL;return 0;}
 if(confirming){visible(node(screen,"Locks"),0);struct ssx3_ui_object *confirm=node(screen,"ConfirmMenu");
  if(!confirm){*error=EINVAL;return 0;}if(!active(confirm,1,error))return 0;visible(confirm,1);
  struct ssx3_ui_object *no=node(screen,"ConfirmMenu_No");if(!no){*error=EINVAL;return 0;}
  visible(no,confirmation_kind==0);no->flags=(no->flags&~UINT32_C(0x20))|(confirmation_kind?UINT32_C(0x20):0);return 1;}
 const char *selected=NULL;
 if(stage==0)selected="SP_PeakList";
 else if(stage==1){
  selected=goal_menus[peak==0?0:peak==1?1:2];
  if(!node(screen,selected))selected=goal_menus[2];
 }else if(peak>=0&&peak<3&&group>=0&&group<3)selected=event_menus[peak][group];
 if(selected){struct ssx3_ui_object *o=node(screen,selected);if(o){o->flags|=1u;
  if(stage==0){if(!active(o,1,error))return 0;visible(o,1);}
  else {visible(o,1);if(!active(o,1,error))return 0;}}}
 if(context_kind==0||context_kind==1)return text(node(screen,"title_title"),
  stage==0?"kT_240SelectPeak":stage==1?"kT_FEHelpSelectMode":"kT_240SelectEvent",error);
 return 1;
}

int ssx3_frontend_map_stage_event(struct ssx3_ui_screen *screen,int32_t *stage,int *map_tab,
 int32_t peak,int32_t group,int32_t context_kind,int confirming,int confirmation_kind,int *error)
{
 if(!ssx3_frontend_map_stage_begin(screen,stage,map_tab,2,error))return 0;
 return ssx3_frontend_map_stage_finish(screen,2,peak,group,context_kind,confirming,confirmation_kind,error);
}

/* B6620 continues from the goal nodes into every authored location. All
 * settings and locale pointers are borrows from the live Source owners. */
int ssx3_frontend_map_update_locations(struct ssx3_ui_screen *screen,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_character_settings *settings,
 struct ssx3_character_settings *scores,struct ssx3_ui_locale *locale,int32_t context_kind,
 uint8_t unavailable[3][3][8],uint8_t completed[3][3][8],int *error)
{
 if(!error)return 0;*error=0;
 if(!screen||!catalog||!settings||!scores||!locale||!unavailable||!completed){*error=EINVAL;return 0;}
 static const char *const patterns[]={"Peak%uRaceLoc%u","Peak%uFreestyleLoc%u","Peak%uFreerideLoc%u"};
 static const char *const keys[]={"kT_EventPk1Race","kT_EventPk2Race","kT_EventAllPeakRace",
  "kT_EventPk1Jam","kT_EventPk2Jam","kT_EventAllPeakJam"};
 for(unsigned peak=0;peak<3;peak++)for(unsigned group=0;group<3;group++){
  unsigned count=group==0?4:group==1?5:8;
  for(unsigned index=0;index<count;index++){
   const struct ssx3_frontend_map_event *e=group==0?&catalog->first[peak*4+index]:
    group==1?&catalog->second[peak*5+index]:&catalog->third[peak*8+index];
   if(group!=2){int value=0;int failure=ssx3_frontend_map_event_completed(settings,scores,e,(int32_t)peak,&value);
    if(failure){*error=failure;return 0;}completed[peak][group][index]=(uint8_t)value;}
   char name[32];snprintf(name,sizeof name,patterns[group],peak+1,index);
   struct ssx3_ui_object *o=node(screen,name);
   if((context_kind==0||context_kind==1)&&e->flag[0]){
    unavailable[peak][group][index]=0;
    if(o){ssx3_ui_object_set_visible(o,0);o->flags|=UINT32_C(0x20);}
   }else{int unlocked=0;int failure=ssx3_frontend_map_event_unlocked(settings,context_kind,e->argument,(int32_t)peak,&unlocked);
    if(failure){*error=failure;return 0;}unavailable[peak][group][index]=(uint8_t)!unlocked;}
   if(e->id==23){if(o)o->flags|=UINT32_C(0x20);continue;}
   ssx3_frontend_map_goal_style(o,unavailable[peak][group][index]);
   if(!o||!o->definition||o->definition->node_kind!=7){*error=EINVAL;return 0;}
   const uint16_t *wide=NULL;uint16_t converted[33];
   const char *ascii=NULL;
   if(e->flag[1]==1){if(e->id<0||e->id>=23){*error=EINVAL;return 0;}ascii=catalog->course_name[e->id];}
   else if(e->title[0])ascii=e->title;
   else if(e->argument==4){if(e->id<0||e->id>=23){*error=EINVAL;return 0;}ascii=catalog->course_name[e->id];}
   else if(e->argument>=6&&e->argument<=11){
    if(!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id(keys[e->argument-6]),&wide,error))return 0;
   }else{*error=ENODATA;return 0;}
   size_t length=0;if(ascii){while(ascii[length]&&length<32){converted[length]=(uint16_t)(int16_t)(int8_t)ascii[length];length++;}
    converted[length]=0;wide=converted;}
   else if(wide){while(wide[length])length++;}else{*error=ENODATA;return 0;}
   ((struct ssx3_ui_text *)o)->text_key=0;
   if(!ssx3_ui_text_set_wide((struct ssx3_ui_text *)o,wide,length,&ssx3_native_process_ui_text.separator,error))return 0;
   o->command=index;
  }
 }
 struct ssx3_ui_object *yes=node(screen,"ConfirmMenu_Yes"),*no=node(screen,"ConfirmMenu_No");
 if(yes){yes->command=0;ssx3_frontend_map_goal_style(yes,1);}
 if(no){no->command=1;ssx3_frontend_map_goal_style(no,1);}
 return 1;
}

int ssx3_frontend_map_update(struct ssx3_ui_screen *screen,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_game_services_owner *services,
 struct ssx3_ui_locale *locale,int32_t context_kind,const uint8_t unavailable_peaks[3],
 const uint8_t unavailable_goals[4],uint8_t unavailable[3][3][8],
 uint8_t completed[3][3][8],int *error)
{
 if(!error)return 0;*error=0;struct ssx3_character_settings *settings=NULL,*scores=NULL;
 if(!ssx3_game_services_map_profile(services,&settings,&scores,error))return 0;
 if(!ssx3_frontend_map_update_goal_nodes(screen,unavailable_peaks,unavailable_goals,context_kind,error))return 0;
 return ssx3_frontend_map_update_locations(screen,catalog,settings,scores,locale,context_kind,unavailable,completed,error);
}

/* BA300's real Event/FE context (kind 0/1) branch. Other map owners
 * require the separate career/world consumers and are not admitted here. */
int ssx3_frontend_map_refresh_group(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_game_services_owner *services,
 int32_t peak,int32_t stage,int32_t context_kind,int *error)
{
 if(!error)return 0;*error=0;
 if(!screen||!background||!catalog||!services){*error=EINVAL;return 0;}
 if(context_kind!=0&&context_kind!=1){*error=ENOTSUP;return 0;}
 struct ssx3_ui_object *help=node(screen,"HelpText");
 for(int i=3;i>=0;i--){char name[32];snprintf(name,sizeof name,"peakgoal emptybox%d",i);visible(context_node(background,name),0);}
 visible(context_node(background,"PEAKno"),1);visible(context_node(background,context_kind==0?"fePEAKno back":"pdaPEAKno back"),1);
 const char *key=peak==0?"kT_Peak1name":peak==1?"kT_Peak2name":"kT_Peak3name";
 if(!text(node(screen,"PEAKno"),key,error))return 0;
 if(!ssx3_game_services_map_group_access(services,error))return 0;
 char name[32];snprintf(name,sizeof name,"SPG_Peak%dGoals",peak+1);
 struct ssx3_ui_object *o=node(screen,name);unsigned selection=0;
 if(o){if(!o->definition||o->definition->node_kind!=3){*error=EINVAL;return 0;}selection=((struct ssx3_ui_menu *)o)->selected_index;}
 if(stage==1){char path[32];snprintf(path,sizeof path,"peak%d%s",peak+1,selection==0?"racegroup":selection==1?"fsgroup":"freeridegroup");
  if(!ssx3_frontend_map_paths(screen,catalog,peak,path,error))return 0;}
 for(int i=3;i>=0;i--){snprintf(name,sizeof name,"peakgoal check%d",i);visible(context_node(background,name),0);}
 return text(help,"kT_FEChooseModeSelEvent",error);
}

static int map_literal(struct ssx3_ui_screen *screen,const char *name,const char *value,int *error)
{
 struct ssx3_ui_object *o=node(screen,name);
 if(!o||!o->definition||o->definition->node_kind!=7){*error=EINVAL;return 0;}
 uint16_t wide[128];size_t i=0;
 while(value[i]&&i<127){wide[i]=(uint16_t)(int16_t)(int8_t)value[i];i++;}
 if(value[i]){*error=EOVERFLOW;return 0;}wide[i]=0;
 struct ssx3_ui_text *t=(struct ssx3_ui_text *)o;t->text_key=0;
 return ssx3_ui_text_set_wide(t,wide,i,&ssx3_native_process_ui_text.separator,error);
}
/* B76CE..B7D1D's fourth peak. Values come from the actual selected profile,
 * decoded course metadata and raw-player score owner, with no synthetic rows. */
int ssx3_frontend_map_refresh_career(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_character_settings *mapped,
 struct ssx3_character_settings *raw,int *error)
{
 if(!error)return 0;*error=0;if(!screen||!background||!catalog||!mapped||!raw){*error=EINVAL;return 0;}
 struct ssx3_frontend_map_career_stats stats;int failure=ssx3_frontend_map_career_stats(catalog,mapped,raw,&stats);
 if(failure){*error=failure;return 0;}
 visible(context_node(background,"SP_GameInfo"),1);visible(context_node(background,"SP_Info"),0);
 if(!text(node(screen,"SP_GameStat1Label"),"kT_MAPGoldColon",error))return 0;
 static const char *const values[]={"SP_GameStat1","SP_GameStat2","SP_GameStat3","SP_GameStat4","SP_GameStat5"};
 static const char *const checks[]={"SP_GameStat1check","SP_GameStat2check","SP_GameStat3check","SP_GameStat4check","SP_GameStat5check"};
 int32_t actual[]={stats.gold,stats.rival,stats.challenges,stats.items,stats.high};
 int32_t total[]={14,12,stats.challenge_total,stats.item_total,24};
 for(unsigned i=0;i<5;i++){
  if(i==2&&!text(node(screen,"SP_GameStat2Label"),"kT_MAPRivalChalColon",error))return 0;
  if(i==4&&!text(node(screen,"SP_GameStat5Label"),"kT_MAPCareerHighColon",error))return 0;
  char message[64];snprintf(message,sizeof message,"%d / %d",actual[i],total[i]);
  if(!map_literal(screen,values[i],message,error))return 0;
  visible(context_node(background,checks[i]),actual[i]>=total[i]);
 }
 int32_t percent=ssx3_frontend_map_career_percent(&stats);char message[32];
 snprintf(message,sizeof message,"%d%%",percent);return map_literal(screen,"SP_GameComplete",message,error);
}

static int map_format_locale(struct ssx3_ui_screen *screen,struct ssx3_ui_locale *locale,
 const char *name,const char *key,const char *first,const char *second,int *error)
{
 struct ssx3_ui_object *object=node(screen,name);if(!object||!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
 const uint16_t *source=NULL;if(!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id(key),&source,error))return 0;
 if(!source)return 1;uint16_t out[512];size_t used=0;unsigned argument=0;
 for(size_t i=0;source[i];i++){
  if(source[i]!='%'){if(used==511){*error=EOVERFLOW;return 0;}out[used++]=source[i];continue;}
  uint16_t code=source[++i];if(code=='%'){if(used==511){*error=EOVERFLOW;return 0;}out[used++]='%';continue;}
  if(code!='d'&&code!='i'&&code!='u'&&code!='s'&&code!='S'){*error=ENOTSUP;return 0;}
  const char *part=argument++==0?first:second;if(!part){*error=EINVAL;return 0;}
  while(*part){if(used==511){*error=EOVERFLOW;return 0;}out[used++]=(uint8_t)*part++;}
 }
 out[used]=0;((struct ssx3_ui_text *)object)->text_key=0;return ssx3_ui_text_set_wide((struct ssx3_ui_text *)object,out,used,&ssx3_native_process_ui_text.separator,error);
}
static int map_currency(struct ssx3_game_services_owner *services,uint32_t value,char out[64],int *error)
{
 struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(services,&config,error))return 0;
 unsigned language=(config->current.flags>>22)&7u;char separator=language==0?',':language==2?'.':' ';int prefix=language!=1&&language!=3;
 char raw[24];snprintf(raw,sizeof raw,"%u",value);size_t n=0,len=strlen(raw);if(prefix){out[n++]='$';out[n++]=' ';}
 for(size_t i=0;i<len;i++){if(i&&(len-i)%3==0)out[n++]=separator;out[n++]=raw[i];}if(!prefix){out[n++]=' ';out[n++]='$';}out[n]=0;return 1;
}
static int map_wide_ascii(uint16_t *out,size_t capacity,size_t *used,const char *source)
{
 while(*source){if(*used>=capacity)return EOVERFLOW;out[(*used)++]=(uint16_t)(int16_t)(int8_t)*source++;}return 0;
}
static int map_wide_locale(uint16_t *out,size_t capacity,size_t *used,struct ssx3_ui_locale *locale,const char *key,int *error)
{
 const uint16_t *source=NULL;if(!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id(key),&source,error))return 0;
 if(!source){*error=ENODATA;return 0;}while(*source){if(*used>=capacity){*error=EOVERFLOW;return 0;}out[(*used)++]=*source++;}return 1;
}
static int ssx3_frontend_map_world_events(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_character_settings *raw,
 struct ssx3_ui_locale *locale,unsigned peak,unsigned group,int *error)
{
 if(!error)return 0;*error=0;if(!screen||!background||!catalog||!raw||!locale||peak>=3||group>=2){*error=EINVAL;return 0;}
 if(!text(node(screen,"HelpText"),group?"kT_CMNHELPGetMdlFSRival":"kT_CMNHELPGetMdlRaceRival",error))return 0;
 char number[32];snprintf(number,sizeof number,"%u",peak+1);
 if(!map_format_locale(screen,locale,"SPG_EventGoalTitle",group?"kT_CMNPeakNumFreestyleGoal":"kT_CMNPeakNumRaceGoal",number,NULL,error))return 0;
 unsigned count=group?5:peak==2?3:4;
 for(unsigned i=count;i<5;i++){
  static const char *const suffix[]={"check","box","","back"};char name[32];
  for(unsigned j=0;j<4;j++){snprintf(name,sizeof name,"SPG_Event%u%s",i,suffix[j]);visible(context_node(background,name),0);}
 }
 unsigned completed=0;
 for(unsigned i=0;i<count;i++){
  const struct ssx3_frontend_map_event *event=group?&catalog->second[peak*5+i]:&catalog->first[peak*4+i];
  uint16_t value[512];size_t n=0;int e=0;
  if(event->flag[1]){if(event->id<0||event->id>=23){*error=ERANGE;return 0;}e=map_wide_ascii(value,511,&n,catalog->course_name[event->id]);}
  else if(event->title[0])e=map_wide_ascii(value,511,&n,event->title);
  else if(event->argument==(group?5:4)){
   int32_t course=group?event->argument:event->id;if(course<0||course>=23){*error=ERANGE;return 0;}
   e=map_wide_ascii(value,511,&n,catalog->course_name[course]);if(!e)e=map_wide_ascii(value,511,&n," ");
   if(!e){if(group)e=map_wide_ascii(value,511,&n,"Jam");else if(!map_wide_locale(value,511,&n,locale,"kT_cmnRaceCaps",error))return 0;}
  }else {static const char *const keys[]={"kT_EventPk1Race","kT_EventPk2Race","kT_EventAllPeakRace","kT_EventPk1Jam","kT_EventPk2Jam","kT_EventAllPeakJam"};
   if(event->argument<6||event->argument>11){*error=ENODATA;return 0;}
   if(!map_wide_locale(value,511,&n,locale,keys[event->argument-6],error))return 0;
  }
  if(e){*error=e;return 0;}char name[32];snprintf(name,sizeof name,"SPG_Event%ubox",i);visible(context_node(background,name),1);
  snprintf(name,sizeof name,"SPG_Event%uback",i);visible(context_node(background,name),1);
  struct ssx3_character_score *score=ssx3_character_score_for_event(raw,event->id,event->argument);
  snprintf(name,sizeof name,"SPG_Event%ucheck",i);visible(context_node(background,name),score&&score->selection!=-1);
  if(score&&score->selection!=-1){++completed;if(n>509){*error=EOVERFLOW;return 0;}value[n++]=' ';value[n++]='[';
   const char *key=score->selection==1?"kT_CMNGold":score->selection==2?"kT_CMNSilver":score->selection==3?"kT_CMNBronze":"kT_CMNPlatinum";
   if(!map_wide_locale(value,511,&n,locale,key,error))return 0;if(n>=511){*error=EOVERFLOW;return 0;}value[n++]=']';}
  snprintf(name,sizeof name,"SPG_Event%u",i);struct ssx3_ui_object *object=node(screen,name);
  if(!object||!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
  value[n]=0;((struct ssx3_ui_text *)object)->text_key=0;if(!ssx3_ui_text_set_wide((struct ssx3_ui_text *)object,value,n,&ssx3_native_process_ui_text.separator,error))return 0;
  visible(object,1);
 }
 snprintf(number,sizeof number,"%u",completed);char total[16];snprintf(total,sizeof total,"%u",count);
 return map_format_locale(screen,locale,"SPG_EventGoalComp","kT_CMNNumComplete",number,total,error);
}

static int map_world_threshold(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 struct ssx3_ui_locale *locale,const char *current,const char *check,int32_t value,const int32_t thresholds[4],int *done,int *error)
{
 struct ssx3_ui_object *object=node(screen,current);if(!object){*error=EINVAL;return 0;}
 visible(object,value<thresholds[0]);
 if(value<thresholds[0]){unsigned index=value>=thresholds[1]?0:value>=thresholds[2]?1:value>=thresholds[3]?2:3;
  static const char *const keys[]={"kT_CMNPlatinumAt","kT_CMNGoldAt","kT_CMNSilverAt","kT_CMNBronzeAt"};
  char number[32];snprintf(number,sizeof number,"%d",thresholds[index]);
  if(!map_format_locale(screen,locale,current,keys[index],number,NULL,error))return 0;}
 *done=value>=thresholds[3];visible(context_node(background,check),*done);return 1;
}
static int ssx3_frontend_map_world_freeride(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_character_settings *mapped,struct ssx3_character_settings *raw,
 struct ssx3_ui_locale *locale,unsigned peak,int *error)
{
 if(!error)return 0;*error=0;if(!screen||!background||!catalog||!mapped||!raw||!locale||peak>=3){*error=EINVAL;return 0;}
 if(!text(node(screen,"HelpText"),"kT_CMNHELPGetMdlChallColl",error))return 0;
 char a[32],b[32];snprintf(a,sizeof a,"%u",peak+1);
 if(!map_format_locale(screen,locale,"SPG_FreerideTitle","kT_CMNPeakFRGoals",a,NULL,error))return 0;
 int32_t items,item_total,marked,marked_total;int e=ssx3_frontend_map_career_group(catalog,mapped,raw,(int32_t)peak,&items,&item_total,&marked,&marked_total);
 if(e){*error=e;return 0;}
 snprintf(a,sizeof a,"%d",marked);snprintf(b,sizeof b,"%d",marked_total);
 if(!map_format_locale(screen,locale,"SPG_ChallengesLabel","kT_CMNChalCompNum",a,b,error))return 0;
 int done1=0,done2=0;if(!map_world_threshold(screen,background,locale,"SPG_ChallengesCurrent","SPG_Challengescheck",marked,catalog->marked_thresholds[peak],&done1,error))return 0;
 snprintf(a,sizeof a,"%d",items);snprintf(b,sizeof b,"%d",item_total);
 if(!map_format_locale(screen,locale,"SPG_CollectablesLabel","kT_CMNColllectNum",a,b,error))return 0;
 if(!map_world_threshold(screen,background,locale,"SPG_CollectablesCurrent","SPG_Collectablescheck",items,catalog->group_thresholds[peak],&done2,error))return 0;
 snprintf(a,sizeof a,"%d",done1+done2);return map_format_locale(screen,locale,"SPG_FreerideComp","kT_CMNNumComplete",a,"2",error);
}

static int ssx3_frontend_map_world_earnings(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_game_services_owner *services,struct ssx3_character_settings *raw,
 struct ssx3_ui_locale *locale,unsigned peak,int complete,int *error)
{
 if(!error)return 0;*error=0;if(!screen||!background||!catalog||!services||!raw||!locale||peak>=3){*error=EINVAL;return 0;}
 if(!text(node(screen,"HelpText"),"kT_CMNHELPEarnCashEvChalColl",error))return 0;
 char number[16];snprintf(number,sizeof number,"%u",peak+1);
 if(!map_format_locale(screen,locale,"SPG_EarningsTitle","kT_CMNPeakEarnGoal",number,NULL,error))return 0;
 char money[64];if(!map_currency(services,(uint32_t)catalog->progress_thresholds[peak],money,error))return 0;
 if(!map_format_locale(screen,locale,"SPG_EarningsGoal","kT_CMNEarnNum",money,NULL,error))return 0;
 if(!map_currency(services,raw->progress[1],money,error))return 0;
 if(!map_format_locale(screen,locale,"SPG_Earnings","kT_CMNYouEarnedNum",money,NULL,error))return 0;
 snprintf(number,sizeof number,"%d",complete);
 if(!map_format_locale(screen,locale,"SPG_EarningsComp","kT_CMNNumComplete",number,"1",error))return 0;
 visible(context_node(background,"SPG_Earningscheck"),complete);return 1;
}

int ssx3_frontend_map_refresh_world_group(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_game_services_owner *services,
 struct ssx3_ui_locale *locale,int32_t peak,int32_t stage,int *error)
{
 if(!error)return 0;*error=0;if(!screen||!background||!catalog||!services||!locale||peak<0||peak>=3){*error=EINVAL;return 0;}
 visible(context_node(background,"PEAKno"),1);visible(context_node(background,"pdaPEAKno back"),1);
 if(!text(node(screen,"PEAKno"),peak==0?"kT_Peak1name":peak==1?"kT_Peak2name":"kT_Peak3name",error))return 0;
 struct ssx3_character_process *characters=NULL;struct ssx3_native_gameplay_state *gameplay=NULL;unsigned character=0;
 if(!ssx3_game_services_map_group_inputs(services,&characters,&character,&gameplay,error))return 0;
 if(!gameplay){*error=ENODEV;return 0;}char name[32];snprintf(name,sizeof name,"SPG_Peak%dGoals",peak+1);
 struct ssx3_ui_object *menu=node(screen,name);unsigned selection=0;
 if(menu){if(!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}selection=((struct ssx3_ui_menu *)menu)->selected_index;}
 if(stage==1){char path[32];snprintf(path,sizeof path,"peak%d%s",peak+1,selection==0?"racegroup":selection==1?"fsgroup":"freeridegroup");
  if(!ssx3_frontend_map_paths(screen,catalog,peak,path,error))return 0;}
 for(int i=3;i>=0;i--){snprintf(name,sizeof name,"peakgoal check%d",i);visible(context_node(background,name),0);}
 int complete[4];
 for(unsigned kind=0;kind<4;kind++){
  if(!ssx3_frontend_map_score_complete(catalog,characters,gameplay,0,character,(unsigned)peak,kind,&complete[kind],error))return 0;
  if(complete[kind]){snprintf(name,sizeof name,"peakgoal check%u",3-kind);visible(context_node(background,name),1);}}
 struct ssx3_character_settings *raw=&characters->profiles[0][character];
 if(selection<2)return ssx3_frontend_map_world_events(screen,background,catalog,raw,locale,(unsigned)peak,selection,error);
 if(selection==2){int32_t profile;if(!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>=3){*error=EINVAL;return 0;}
  return ssx3_frontend_map_world_freeride(screen,background,catalog,&characters->profiles[profile][character],raw,locale,(unsigned)peak,error);}
 if(selection==3)return ssx3_frontend_map_world_earnings(screen,background,catalog,services,raw,locale,(unsigned)peak,complete[3],error);
 return 1;
}

int ssx3_frontend_map_refresh_world_peak(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_game_services_owner *services,
 struct ssx3_ui_locale *locale,const uint8_t unavailable_peaks[3],int32_t stage,int hidden,int *error)
{
 if(!error)return 0;*error=0;
 if(!screen||!background||!catalog||!services||!locale||!unavailable_peaks){*error=EINVAL;return 0;}
 struct ssx3_character_process *characters=NULL;struct ssx3_native_gameplay_state *gameplay=NULL;
 unsigned character=0;if(!ssx3_game_services_map_peak_inputs(services,&characters,&character,&gameplay,error))return 0;
 if(!gameplay){*error=ENODEV;return 0;}
 visible(context_node(background,"SP_PeakList Art"),!hidden);visible(context_node(background,"phl"),!hidden);visible(context_node(background,"Locks"),!hidden);
 visible(context_node(background,"peaklistcheck0"),0);visible(context_node(background,"peaklist emptybox0"),0);visible(context_node(background,"lock0"),0);
 for(unsigned peak=0;peak<3;peak++){
  int complete=1;for(unsigned kind=0;kind<4&&complete;kind++)
   if(!ssx3_frontend_map_score_complete(catalog,characters,gameplay,0,character,peak,kind,&complete,error))return 0;
  char name[32];snprintf(name,sizeof name,"peaklist check%u",peak+1);visible(context_node(background,name),complete);
 }
 visible(context_node(background,"PEAKno"),0);visible(context_node(background,"pdaPEAKno back"),0);visible(context_node(background,"fePEAKno back"),0);
 for(unsigned peak=0;peak<3;peak++){
  char lock[16],empty[32];snprintf(lock,sizeof lock,"lock%u",peak+1);snprintf(empty,sizeof empty,"peaklist emptybox%u",peak+1);
  if(stage==0&&!unavailable_peaks[peak])visible(context_node(background,empty),0);else visible(context_node(background,lock),0);
 }
 struct ssx3_ui_object *help=node(screen,"HelpText");if(!help){*error=EINVAL;return 0;}visible(help,0);
 struct ssx3_ui_object *object=node(screen,"SP_PeakList");
 if(!object)return 1;if(!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}
 struct ssx3_ui_object *selected=((struct ssx3_ui_menu *)object)->selected;if(!selected)return 1;
 unsigned peak=selected->command;
 int32_t mapped_profile;if(!ssx3_character_selected_category(characters,0,&mapped_profile)||mapped_profile<0||mapped_profile>=3){*error=EINVAL;return 0;}
 struct ssx3_character_settings *mapped=&characters->profiles[mapped_profile][character],*raw=&characters->profiles[0][character];
 if(peak>=3)return ssx3_frontend_map_refresh_career(screen,background,catalog,mapped,raw,error);
 visible(context_node(background,"SP_GameInfo"),0);visible(help,1);
 if(!text(help,unavailable_peaks[peak]?"kT_MAPHELPOnPeak":peak==1?"kT_MAPHELPLockedPeak2":"kT_MAPHELPLockedPeak3",error))return 0;
 const uint16_t *format=NULL;if(!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id("kT_CMNPeakNumGoals"),&format,error)||!format){if(!*error)*error=ENODATA;return 0;}
 struct ssx3_ui_object *title=node(screen,"SP_InfoLabelTitle");if(!title||!title->definition||title->definition->node_kind!=7){*error=EINVAL;return 0;}
 uint16_t wide[256];size_t n=0;for(size_t i=0;format[i];i++){
  if(n>=255){*error=EOVERFLOW;return 0;}if(format[i]=='%'){
   uint16_t c=format[++i];if(c=='d'||c=='u'){wide[n++]=(uint16_t)('1'+peak);continue;}
   if(c!='%'){*error=ENOTSUP;return 0;}wide[n++]='%';
  }else wide[n++]=format[i];
 }
 wide[n]=0;((struct ssx3_ui_text *)title)->text_key=0;if(!ssx3_ui_text_set_wide((struct ssx3_ui_text *)title,wide,n,&ssx3_native_process_ui_text.separator,error))return 0;
 int32_t values[4]={0,0,0,0},totals[4]={peak==2?3:4,5,2,1};
 for(unsigned group=0;group<2;group++)for(int i=0;i<totals[group];i++){
  const struct ssx3_frontend_map_event *e=group?&catalog->second[peak*5+(unsigned)i]:&catalog->first[peak*4+(unsigned)i];
  struct ssx3_character_score *score=ssx3_character_score_for_event(raw,e->id,e->argument);if(score&&score->selection!=-1)values[group]++;
 }
 int32_t items,item_total,marked,marked_total;int e=ssx3_frontend_map_career_group(catalog,mapped,raw,(int32_t)peak,&items,&item_total,&marked,&marked_total);
 if(e){*error=e;return 0;}values[2]=(items>=catalog->group_thresholds[peak][3])+(marked>=catalog->marked_thresholds[peak][3]);
 if(!ssx3_frontend_map_score_complete(catalog,characters,gameplay,0,character,peak,3,&values[3],error))return 0;
 static const char *const names[]={"SP_RaceGoal","SP_FreestyleGoal","SP_FreerideGoal","SP_EarningsGoal"};
 static const char *const checks[]={"SP_Racecheck","SP_Freestylecheck","SP_Freeridecheck","SP_Earningscheck"};
 for(unsigned i=0;i<4;i++){char value[32];snprintf(value,sizeof value,"%d / %d",values[i],totals[i]);
  if(!map_literal(screen,names[i],value,error))return 0;visible(context_node(background,checks[i]),values[i]>=totals[i]);}
 return 1;
}

/* Reachable FE branch of B6FF0. The non-FE world branch has distinct live
 * gameplay owners and remains unadmitted. */
int ssx3_frontend_map_refresh_peak(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_game_services_owner *services,
 const uint8_t unavailable_peaks[3],int32_t stage,int32_t context_kind,int hidden,int *error)
{
 if(!error)return 0;*error=0;
 if(!screen||!background||!catalog||!services||!unavailable_peaks){*error=EINVAL;return 0;}
 if(context_kind!=0&&context_kind!=1){*error=ENOTSUP;return 0;}
 struct ssx3_character_process *characters=NULL;struct ssx3_native_gameplay_state *gameplay=NULL;
 unsigned character=0;if(!ssx3_game_services_map_peak_inputs(services,&characters,&character,&gameplay,error))return 0;
 visible(context_node(background,"SP_PeakList Art"),!hidden);visible(context_node(background,"phl"),!hidden);visible(context_node(background,"Locks"),!hidden);
 visible(context_node(background,"peaklistcheck0"),0);visible(context_node(background,"peaklist emptybox0"),0);visible(context_node(background,"lock0"),0);
 for(unsigned peak=0;peak<3;peak++){
  int complete=1;
  for(unsigned kind=0;kind<4&&complete;kind++){
   if(!ssx3_frontend_map_score_complete(catalog,characters,gameplay,0,character,peak,kind,&complete,error))return 0;
  }
  char name[32];snprintf(name,sizeof name,"peaklist check%u",peak+1);visible(context_node(background,name),complete);
 }
 struct ssx3_ui_object *mountain=node(screen,"Mountain");
 if(!mountain){*error=EINVAL;return 0;}mountain->flags|=UINT32_C(0x20);visible(mountain,0);
 visible(context_node(background,"PEAKno"),0);visible(context_node(background,"pdaPEAKno back"),0);visible(context_node(background,"fePEAKno back"),0);
 for(unsigned peak=0;peak<3;peak++){
  char lock[16],empty[32];snprintf(lock,sizeof lock,"lock%u",peak+1);snprintf(empty,sizeof empty,"peaklist emptybox%u",peak+1);
  if(stage==0&&!unavailable_peaks[peak])visible(context_node(background,empty),0);
  else{visible(context_node(background,lock),0);visible(context_node(background,empty),0);}
 }
 struct ssx3_ui_object *help=node(screen,"HelpText");if(!help){*error=EINVAL;return 0;}visible(help,0);
 struct ssx3_ui_object *object=node(screen,"SP_PeakList");
 if(!object)return 1;if(!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}
 struct ssx3_ui_object *selected=((struct ssx3_ui_menu *)object)->selected;if(!selected)return 1;
 if(selected->command<3){
  visible(context_node(background,"SP_GameInfo"),0);visible(help,1);
  const char *key=unavailable_peaks[selected->command]?"kT_FEChoosePeakSelMode":
   selected->command==1?"kT_10HELPUnlockPeak2":"kT_10HELPUnlockPeak3";
  return text(help,key,error);
 }
 struct ssx3_character_settings *mapped=NULL,*raw=NULL;
 if(!ssx3_game_services_map_profile(services,&mapped,&raw,error))return 0;
 return ssx3_frontend_map_refresh_career(screen,background,catalog,mapped,raw,error);
}

static int map_locale_copy(struct ssx3_ui_screen *screen,struct ssx3_ui_locale *locale,
 const char *name,const char *key,int *error)
{
 struct ssx3_ui_object *o=node(screen,name);const uint16_t *wide=NULL;
 if(!o||!o->definition||o->definition->node_kind!=7){*error=EINVAL;return 0;}
 if(!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id(key),&wide,error)||!wide){if(!*error)*error=ENODATA;return 0;}
 size_t length=0;while(wide[length])length++;
 struct ssx3_ui_text *t=(struct ssx3_ui_text *)o;t->text_key=0;
 return ssx3_ui_text_set_wide(t,wide,length,&ssx3_native_process_ui_text.separator,error);
}
/* B92E9..B95C0: actual selected location score and collectible detail. */
int ssx3_frontend_map_refresh_location_detail(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 struct ssx3_ui_locale *locale,unsigned group,const struct ssx3_frontend_map_location_stats *s,int *error)
{
 if(!error)return 0;*error=0;if(!screen||!background||!locale||!s||group>=3){*error=EINVAL;return 0;}
 char value[64];
 if(group==2){
  if(!text(node(screen,"SE_Data1Label"),"kT_MAPCollectibles",error))return 0;
  snprintf(value,sizeof value,"%d / %d",s->items,s->item_total);if(!map_literal(screen,"SE_Data1",value,error))return 0;
  if(!text(node(screen,"SE_Data2Label"),"kT_MAPBigChallenges",error))return 0;
  snprintf(value,sizeof value,"%d / %d",s->challenges,s->challenge_total);if(!map_literal(screen,"SE_Data2",value,error))return 0;
  return s->challenge_total!=0||map_literal(screen,"SE_Data2","N/A",error);
 }
 visible(context_node(background,"SE_Data1Label"),1);visible(context_node(background,"SE_Data1"),1);
 if(!text(node(screen,"SE_Data1Label"),"kT_MAPMedal",error))return 0;
 if(s->rank==-1){if(!text(node(screen,"SE_Data1"),"kT_CMNNoMedal",error))return 0;}
 else {const char *key=s->rank==1?"kT_CMNGold":s->rank==2?"kT_CMNSilver":s->rank==3?"kT_CMNBronze":"kT_CMNPlatinum";
  if(!map_locale_copy(screen,locale,"SE_Data1",key,error))return 0;}
 if(!text(node(screen,"SE_Data2Label"),group==0?"kT_CMNTopTime":"kT_CMNTopScore",error))return 0;
 if(group==0){if(!s->time_text){*error=EINVAL;return 0;}if(!map_literal(screen,"SE_Data2",s->time_text,error))return 0;}
 else{snprintf(value,sizeof value,"%d",s->high_score);if(!map_literal(screen,"SE_Data2",value,error))return 0;}
 return s->high_score!=0||map_literal(screen,"SE_Data2","-",error);
}

static int map_wrapped_help(struct ssx3_ui_screen *screen,struct ssx3_ui_locale *locale,
 const char *course,int jam,int *error)
{
 struct ssx3_ui_object *o=node(screen,"HelpText");const uint16_t *format=NULL;
 if(!o||!o->definition||o->definition->node_kind!=7){*error=EINVAL;return 0;}
 if(!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id("kT_HELPLockCompEvent"),&format,error)||!format){if(!*error)*error=ENODATA;return 0;}
 uint16_t argument[64],out[1024];size_t a=0,n=0;
 while(course[a]&&a<58){argument[a]=(uint16_t)(int16_t)(int8_t)course[a];a++;}
 if(course[a]){*error=EOVERFLOW;return 0;}
 if(jam){argument[a++]=' ';argument[a++]='J';argument[a++]='a';argument[a++]='m';}argument[a]=0;
 for(size_t i=0;format[i];i++){
  if(n>=1023){*error=EOVERFLOW;return 0;}
  if(format[i]!='%'){out[n++]=format[i];continue;}
  uint16_t c=format[++i];if(c=='%'){out[n++]='%';continue;}
  if(c!='s'&&c!='S'){*error=ENOTSUP;return 0;}
  for(size_t j=0;j<a;j++){if(n>=1023){*error=EOVERFLOW;return 0;}out[n++]=argument[j];}
 }
 out[n]=0;return ssx3_ui_text_set_wrapped((struct ssx3_ui_text *)o,out,n,&ssx3_native_process_ui_text.separator,error);
}
/* B8A20's FE location update. The caller keeps the actual map owner alive
 * through this synchronous operation and retires it on any partial failure. */
static void map_select_prompt(struct ssx3_ui_screen *screen,int show)
{
 static const char *const names[]={"pdabtext1","pdaps2x","pdaxba","pdangca"};
 for(unsigned i=0;i<sizeof names/sizeof *names;i++)visible(context_node(screen,names[i]),show);
}

static int map_refresh_location(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_game_services_owner *services,
 struct ssx3_game_mode_process *mode,struct ssx3_ui_locale *locale,
 int32_t peak,int32_t group,int32_t stage,int32_t context_kind,int hidden,
 const uint8_t unavailable[3][3][8],const uint8_t completed[3][3][8],int *error)
{
 if(!error)return 0;*error=0;
 if(!screen||!background||!catalog||!services||!mode||!locale||!unavailable||peak<0||peak>=3||group<0||group>=3){*error=EINVAL;return 0;}
 if(context_kind!=0&&context_kind!=1&&((context_kind!=2&&context_kind!=3&&context_kind!=4)||!completed)){*error=ENOTSUP;return 0;}
 struct ssx3_ui_object *help=node(screen,"HelpText");if(!help){*error=EINVAL;return 0;}
 if(stage==2)visible(help,1);
 struct ssx3_character_settings *mapped=NULL,*raw=NULL;
 if(!ssx3_game_services_map_location_inputs(services,&mapped,&raw,error))return 0;
 visible(context_node(background,"Peak Locations Art"),!hidden);visible(context_node(background,"ehl"),!hidden);
 if(stage==2){visible(context_node(background,"PEAKno"),1);visible(context_node(background,context_kind==0?"fePEAKno back":"pdaPEAKno back"),1);}
 struct ssx3_ui_object *menu=node(screen,event_menus[peak][group]);
 if(!menu||!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}
 unsigned index=((struct ssx3_ui_menu *)menu)->selected_index,count=group==0?4u:group==1?5u:8u;
 if(index>=count){*error=EINVAL;return 0;}
 if(stage==2&&context_kind>=2)map_select_prompt(background,hidden||unavailable[peak][group][index]);
 const struct ssx3_frontend_map_event *event=group==0?&catalog->first[peak*4+(int)index]:
  group==1?&catalog->second[peak*5+(int)index]:&catalog->third[peak*8+(int)index];
 for(unsigned i=0;i<8;i++){char name[24];unsigned rows=group==0?(peak==2?3u:4u):group==1?5u:0u;
  if(group==2){snprintf(name,sizeof name,"SE_check%u",i);visible(context_node(background,name),0);
   snprintf(name,sizeof name,"SE_box%u",i);visible(context_node(background,name),0);}
  else {snprintf(name,sizeof name,"SE_box%u",i);visible(context_node(background,name),context_kind==2&&i<rows);
   snprintf(name,sizeof name,"SE_check%u",i);visible(context_node(background,name),context_kind==2&&i<rows&&completed[peak][group][i]);}}
 if(event->id<0||event->id>=22){*error=EINVAL;return 0;}
 if(!map_literal(screen,"SE_Run",catalog->course_name[event->id],error))return 0;
 if(event->id>=17&&event->id<=21){if(stage==2&&!text(help,"kT_CMNHELPStations",error))return 0;}
 else if(!event->help[0]){
  if(!unavailable[peak][group][index]&&event->argument==4){if(!text(help,"kT_HELPLockCompRace",error))return 0;}
  else if(!unavailable[peak][group][index]&&event->argument==5){if(!text(help,"kT_HELPLockCompFree",error))return 0;}
  else if(!unavailable[peak][group][index]&&event->argument>=6&&event->argument<=11){
   if(!map_wrapped_help(screen,locale,catalog->course_name[event->id],event->argument>=9,error))return 0;
  }else if(!text(help,"kT_HELPChalAvail",error))return 0;
 }else if(stage==2&&!text(help,event->help,error))return 0;
 int32_t type=(event->id>=17&&event->id<=21)?12:
  event->argument==12?ssx3_frontend_map_event_type(event->id):event->argument;
 static const char *const kind_keys[]={"kT_cmnRaceCaps","kT_cmnSlopeCaps","kT_CMNSuperpipe","kT_cmnBigAirCaps"};
 if(type>=0&&type<=3){if(!text(node(screen,"SE_Event"),kind_keys[type],error)||!text(node(screen,"PEAKno"),kind_keys[type],error))return 0;}
 else if(type>=4&&type<=11){const char *key=type<=5?"kT_TITLERivalChallenge":type<=8?"kT_MAPChal10":"kT_MAPChal9";
  if(!text(node(screen,"SE_Event"),key,error)||!map_literal(screen,"PEAKno","Rival",error))return 0;}
 else if(type==12){if(!text(node(screen,"SE_Event"),"kT_CMNStateFreeRide",error)||!text(node(screen,"PEAKno"),"kT_CMNStateFreeRide",error))return 0;}
 if(stage==2&&!ssx3_frontend_map_paths(screen,catalog,peak,event->path,error))return 0;
 struct ssx3_frontend_map_location_stats stats;
 if(!ssx3_frontend_map_location_stats(services,mode,catalog,mapped,raw,event,(unsigned)group,&stats,error))return 0;
 return ssx3_frontend_map_refresh_location_detail(screen,background,locale,(unsigned)group,&stats,error);
}

int ssx3_frontend_map_refresh_location(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_game_services_owner *services,
 struct ssx3_game_mode_process *mode,struct ssx3_ui_locale *locale,int32_t peak,int32_t group,
 int32_t stage,int32_t context_kind,int hidden,const uint8_t unavailable[3][3][8],int *error)
{return map_refresh_location(screen,background,catalog,services,mode,locale,peak,group,stage,context_kind,hidden,unavailable,NULL,error);}
int ssx3_frontend_map_refresh_world_location(struct ssx3_ui_screen *screen,struct ssx3_ui_screen *background,
 const struct ssx3_frontend_map_catalog *catalog,struct ssx3_game_services_owner *services,
 struct ssx3_game_mode_process *mode,struct ssx3_ui_locale *locale,int32_t peak,int32_t group,
 int32_t stage,int hidden,const uint8_t unavailable[3][3][8],const uint8_t completed[3][3][8],int *error)
{return map_refresh_location(screen,background,catalog,services,mode,locale,peak,group,stage,mode->map_context_kind,hidden,unavailable,completed,error);}

/* B9DF0 updates the template artwork and the map's subtitle. */
static int map_refresh_stage(struct ssx3_frontend_map_ui_state *s,int world,int *error)
{
 if(!error)return 0;*error=0;
 if(!s||!s->map||!s->background||!s->mode){*error=EINVAL;return 0;}
 struct ssx3_game_mode_process *m=s->mode;
 if(m->map_context_kind!=0&&m->map_context_kind!=1&&(!world||(m->map_context_kind!=2&&m->map_context_kind!=3&&m->map_context_kind!=4))){*error=ENOTSUP;return 0;}
 int stage=m->map_stage,peak=m->map_peak,group=m->map_group;
 if(stage<0||stage>2||(stage!=0&&(peak<0||peak>2))){*error=EINVAL;return 0;}
 const char *subtitle=stage==0?"kT_240SelectPeak":stage==1?"kT_FESelPeakGoal":
  group==0?"kT_FESelRaceEvent":group==1?"kT_FESelFSEvent":"kT_FESelFREvent";
 if(stage==2)visible(context_node(s->background,"Locks"),0);
 if(!text(node(s->map,"SubTitle"),subtitle,error))return 0;
 visible(context_node(s->background,"SelectPeak"),stage==0);
 visible(context_node(s->background,"SelectPeakGoal"),stage==1);
 visible(context_node(s->background,"SelectEvent"),stage==2);
 unsigned index=0;int selectable=1;
 if(stage==0){
  if(!(world?s->confirming:s->hidden))visible(context_node(s->background,"Locks"),1);
  visible(context_node(s->background,"Indicators"),0);visible(context_node(s->background,"SP_Info"),0);
  struct ssx3_ui_object *o=node(s->map,"SP_PeakList");
  if(o){if(!o->definition||o->definition->node_kind!=3){*error=EINVAL;return 0;}index=((struct ssx3_ui_menu *)o)->selected_index;}
  if(o&&((struct ssx3_ui_menu *)o)->selected){
   uint32_t choice=((struct ssx3_ui_menu *)o)->selected->command;
   selectable=choice<3&&s->unavailable_peaks[choice];
  }
  if(!world&&m->map_context_kind==0){
   visible(node(s->map,"btext1"),selectable);
   visible(node(s->map,"xba"),selectable);
  }
  if(s->tab&&index!=3)visible(context_node(s->background,"SP_Info"),1);
  if(index==3)goto hide_tab;
  if(world)goto show_tabs;return 1;
 }
 if(!world&&m->map_context_kind==0){
  visible(node(s->map,"btext1"),1);
  visible(node(s->map,"xba"),1);
 }
 if(stage==1)visible(context_node(s->background,"Locks"),0);
 visible(context_node(s->background,"Indicators"),1);
 for(unsigned i=0;i<3;i++){char n[32];snprintf(n,sizeof n,"peak%uindicators",i);visible(context_node(s->background,n),0);}
 char name[32];snprintf(name,sizeof name,"peak%dindicators",peak);visible(context_node(s->background,name),1);
 if(stage==2){
  visible(context_node(s->background,"SE_Info"),0);if(s->tab)visible(context_node(s->background,"SE_Info"),1);
  if(world){if(!ssx3_frontend_map_refresh_world_location(s->map,s->background,s->catalog,s->services,m,s->locale,
      peak,group,stage,s->confirming,s->unavailable,s->completed,error))return 0;}
  else if(!ssx3_frontend_map_refresh_location(s->map,s->background,s->catalog,s->services,m,s->locale,
      peak,group,stage,m->map_context_kind,s->hidden,s->unavailable,error))return 0;
  for(unsigned i=0;i<3;i++){char n[32];snprintf(n,sizeof n,"peak%uindicators",i);visible(context_node(s->background,n),0);}
  visible(context_node(s->background,name),1);if(world)visible(context_node(s->background,"maptab"),1);return 1;
 }
 visible(context_node(s->background,"SE_Info"),0);
 visible(context_node(s->background,"SPG_RaceFSEvents"),0);visible(context_node(s->background,"SPG_FreerideGoals"),0);
 visible(context_node(s->background,"SPG_EarningsGoals"),0);visible(context_node(s->background,"SPG_InfoBack"),0);
 snprintf(name,sizeof name,"SPG_Peak%dGoals",peak+1);struct ssx3_ui_object *o=node(s->map,name);
 if(o){if(!o->definition||o->definition->node_kind!=3){*error=EINVAL;return 0;}index=((struct ssx3_ui_menu *)o)->selected_index;}
 if(s->tab||index==3){visible(context_node(s->background,"SPG_InfoBack"),1);
  if(index<2)visible(context_node(s->background,"SPG_RaceFSEvents"),1);
  else if(index==2)visible(context_node(s->background,"SPG_FreerideGoals"),1);
  else if(index==3){visible(context_node(s->background,"SPG_EarningsGoals"),1);goto hide_tab;}}
 if(world)goto show_tabs;return 1;
show_tabs:
 visible(context_node(s->background,"maptab"),1);
 visible(context_node(s->background,"pdamaptab back"),1);
 map_select_prompt(s->background,s->confirming||selectable);
 return 1;
hide_tab:
 visible(context_node(s->background,"maptab"),0);
 visible(context_node(s->background,"pdamaptab back"),0);
 map_select_prompt(s->background,0);
 return 1;
}

int ssx3_frontend_map_refresh_stage(struct ssx3_frontend_map_ui_state *s,int *error)
{return map_refresh_stage(s,0,error);}
int ssx3_frontend_map_refresh_world_stage(struct ssx3_frontend_map_ui_state *s,int *error)
{return map_refresh_stage(s,1,error);}

/* B60D0: the FE Event owner never opens the gameplay transport confirmation. */
int ssx3_frontend_map_refresh_confirmation(struct ssx3_frontend_map_ui_state *s,int *error)
{
 if(!error)return 0;*error=0;
 if(!s||!s->background||!s->mode){*error=EINVAL;return 0;}
 if(s->confirming){*error=ENOTSUP;return 0;}
 visible(context_node(s->background,"ConfirmPopup"),0);
 visible(context_node(s->background,"maptab"),1);
 return 1;
}

int ssx3_frontend_map_refresh_world_confirmation(struct ssx3_frontend_map_ui_state *s,int *error)
{
 if(!error)return 0;*error=0;if(!s||!s->map||!s->background||!s->mode||(s->mode->map_context_kind!=2&&s->mode->map_context_kind!=3&&s->mode->map_context_kind!=4)){*error=EINVAL;return 0;}
 if(!s->confirming){visible(context_node(s->background,"ConfirmPopup"),0);visible(context_node(s->background,"maptab"),1);return 1;}
 visible(context_node(s->background,"ConfirmPopup"),1);struct ssx3_ui_object *menu=node(s->map,"ConfirmMenu");
 if(menu){if(!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}if(!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)menu,0,error))return 0;}
 visible(context_node(s->background,"Popup1"),0);visible(context_node(s->background,"Popup2"),1);visible(context_node(s->background,"maptab"),0);
 if(!text(node(s->map,"P2_TransportNow"),s->mode->map_stage==0?"kT_OVRCMNGoPeakNow":"kT_MAPTransArea",error))return 0;
 visible(context_node(s->background,"ConfirmMenu_No_x"),0);
 if(!text(node(s->map,"ConfirmMenu_Yes"),s->confirmation_kind==1?"kT_BTNOK":"kT_CMNYes",error))return 0;
 struct ssx3_ui_object *no=node(s->map,"ConfirmMenu_No");
 if(no){visible(no,s->confirmation_kind!=1);no->flags=(no->flags&~UINT32_C(0x20))|(s->confirmation_kind==1?UINT32_C(0x20):0);}
 visible(context_node(s->background,"ConfirmMenu_No"),s->confirmation_kind!=1);return 1;
}

int ssx3_frontend_map_set_stage(struct ssx3_frontend_map_ui_state *state,
 int32_t requested,int *error)
{
 if(!error)return 0;*error=0;
 if(!state||!state->mode||!state->map||!state->background||!state->catalog||!state->services||!state->locale){*error=EINVAL;return 0;}
 struct ssx3_game_mode_process *mode=state->mode;
 if(!ssx3_frontend_map_stage_begin(state->map,&mode->map_stage,&state->tab,requested,error))return 0;
 if(requested==0&&!ssx3_frontend_map_refresh_peak(state->map,state->background,state->catalog,
   state->services,state->unavailable_peaks,mode->map_stage,mode->map_context_kind,state->hidden,error))return 0;
 if(requested==1&&!ssx3_frontend_map_refresh_group(state->map,state->background,state->catalog,
   state->services,mode->map_peak,mode->map_stage,mode->map_context_kind,error))return 0;
 if(!ssx3_frontend_map_stage_finish(state->map,mode->map_stage,mode->map_peak,mode->map_group,
   mode->map_context_kind,state->confirming,state->confirmation_kind,error))return 0;
 return 1;
}
static int restore_event_selection(struct ssx3_frontend_map_ui_state *s,int *error)
{
 struct ssx3_game_mode_process *m=s->mode;
 if(m->map_context_kind!=0||!m->map_retained||m->map_stage!=2||!m->event_selected)return 1;
 int peak=m->map_peak,group=m->map_group;
 if(peak<0||peak>=3||group<0||group>=2){*error=EINVAL;return 0;}
 if(!s->unavailable_peaks[peak]||!s->unavailable_goals[group])return 1;
 unsigned count=group?5:4;
 for(unsigned i=0;i<count;i++){
  const struct ssx3_frontend_map_event *event=ssx3_frontend_map_catalog_event(s->catalog,group,peak*count+i);
  if(!event||event->id!=m->selection.course||event->argument!=m->selection.event||!s->unavailable[peak][group][i])continue;
  const char *names[]={"SP_PeakList",goal_menus[peak],event_menus[peak][group]};
  unsigned rows[]={(unsigned)(2-peak),(unsigned)group,i};
  for(unsigned j=0;j<3;j++){
   struct ssx3_ui_object *menu=node(s->map,names[j]);
   if(!menu||!menu->definition||menu->definition->node_kind!=3){*error=EINVAL;return 0;}
   if(!ssx3_ui_menu_select_index((struct ssx3_ui_menu *)menu,(unsigned char)rows[j],error))return 0;
  }
  break;
 }
 return 1;
}

int ssx3_frontend_map_change_stage(struct ssx3_frontend_map_ui_state *state,
 int32_t requested,int *error)
{
 if(!ssx3_frontend_map_set_stage(state,requested,error))return 0;
 struct ssx3_game_mode_process *mode=state->mode;
 if(!ssx3_frontend_map_update(state->map,state->catalog,state->services,state->locale,
   mode->map_context_kind,state->unavailable_peaks,state->unavailable_goals,state->unavailable,state->completed,error))return 0;
 if(!restore_event_selection(state,error))return 0;
 if(!ssx3_frontend_map_refresh_location(state->map,state->background,state->catalog,state->services,mode,
   state->locale,mode->map_peak,mode->map_group,mode->map_stage,mode->map_context_kind,state->hidden,state->unavailable,error))return 0;
 return ssx3_frontend_map_set_tab(state->map,&state->tab,state->tab,error);
}

int ssx3_frontend_map_set_world_stage(struct ssx3_frontend_map_ui_state *s,int32_t requested,int *error)
{
 if(!error)return 0;*error=0;if(!s||!s->mode||!s->map||!s->background||!s->catalog||!s->services||!s->locale||(s->mode->map_context_kind!=2&&s->mode->map_context_kind!=3&&s->mode->map_context_kind!=4)){*error=EINVAL;return 0;}
 struct ssx3_game_mode_process *m=s->mode;
 if(!ssx3_frontend_map_stage_begin(s->map,&m->map_stage,&s->tab,requested,error))return 0;
 if(requested==0&&!ssx3_frontend_map_refresh_world_peak(s->map,s->background,s->catalog,s->services,s->locale,s->unavailable_peaks,m->map_stage,s->confirming,error))return 0;
 if(requested==1&&!ssx3_frontend_map_refresh_world_group(s->map,s->background,s->catalog,s->services,s->locale,m->map_peak,m->map_stage,error))return 0;
 return ssx3_frontend_map_stage_finish(s->map,m->map_stage,m->map_peak,m->map_group,m->map_context_kind,s->confirming,s->confirmation_kind,error);
}
int ssx3_frontend_map_change_world_stage(struct ssx3_frontend_map_ui_state *s,int32_t requested,int *error)
{
 if(!ssx3_frontend_map_set_world_stage(s,requested,error))return 0;struct ssx3_game_mode_process *m=s->mode;
 if(!ssx3_frontend_map_update(s->map,s->catalog,s->services,s->locale,m->map_context_kind,s->unavailable_peaks,s->unavailable_goals,s->unavailable,s->completed,error))return 0;
 if(!ssx3_frontend_map_refresh_world_location(s->map,s->background,s->catalog,s->services,m,s->locale,m->map_peak,m->map_group,m->map_stage,s->confirming,s->unavailable,s->completed,error))return 0;
 return ssx3_frontend_map_set_tab(s->map,&s->tab,s->tab,error);
}

static int map_play(struct ssx3_frontend_map_ui_state *s,uint32_t sound,int *error)
{
 if(!s->map->context||!s->map->context->engine){*error=EINVAL;return 0;}
 struct ssx3_ui_sound *owner=s->map->context->engine->sound;
 if(!owner)return 1;
 if(!owner->play){*error=ENOTSUP;return 0;}
 return owner->play(owner,sound,error);
}
static void map_begin_close(struct ssx3_frontend_map_ui_state *s)
{
 if(s->image)s->image->ready=0;s->closing=1;
 if(s->sprite)ssx3_ui_object_set_visible(&s->sprite->object,0);
}
static int map_choose_stage(struct ssx3_frontend_map_ui_state *s,int stage,int image,int *error)
{
 if(!ssx3_frontend_map_set_stage(s,stage,error)||!ssx3_frontend_map_refresh_stage(s,error))return 0;
 if(image){if(!s->image||!s->textures){*error=ENODEV;return 0;}
  int e=ssx3_frontend_map_image_select(s->image,s->textures,stage,s->mode->map_peak);
  if(e){*error=e;return 0;}}
 return 1;
}
int ssx3_frontend_map_focus(struct ssx3_frontend_map_ui_state *s,struct ssx3_ui_object *item,int selected,int *error)
{
 if(!error)return 0;*error=0;
 if(!s||!s->map||!item||!item->list_group){*error=EINVAL;return 0;}
 uint32_t menu=item->list_group->object.identifier,choice=item->command;
 const char *highlight=NULL;int available=0;
 if(menu==ssx3_ui_name_id("ConfirmMenu")){
  if(choice>=2){*error=ERANGE;return 0;}
  available=1;
  if(selected&&s->confirming){
   static const char *const icons[][2]={{"ConfirmMenu_Yes_x","ConfirmMenu_No_x"},
    {"ConfirmMenu_Yes_a","ConfirmMenu_No_a"},{"ConfirmMenu_Yes_na","ConfirmMenu_No_na"}};
   for(unsigned i=0;i<3;i++)for(unsigned j=0;j<2;j++)visible(node(s->map,icons[i][j]),choice==j);
  }
 }else if(menu==ssx3_ui_name_id("SP_PeakList")){
  if(choice>=4){*error=ERANGE;return 0;}
  available=choice<3?s->unavailable_peaks[choice]:0;
 }else{
  for(unsigned p=0;p<3&&!highlight;p++){
   if(menu==ssx3_ui_name_id(goal_menus[p])){
    if(choice>=4){*error=ERANGE;return 0;}
    available=s->unavailable_goals[choice];highlight="pghl";break;
   }
   for(unsigned g=0;g<3;g++)if(menu==ssx3_ui_name_id(event_menus[p][g])){
    if(choice>=8){*error=ERANGE;return 0;}
    available=s->unavailable[p][g][choice];highlight="ehl";break;
   }
  }
  if(!highlight){*error=EINVAL;return 0;}
 }
 if(!selected){ssx3_frontend_map_goal_style(item,available);return 1;}
 static const float white[4]={1,1,1,1};
 ssx3_ui_node_set_color(item,white);
 struct ssx3_ui_object *indicator=highlight?node(s->map,highlight):NULL;
 if(indicator)indicator->position[1]=ssx3_native_original_add_f32(item->position[1],100.0f);
 return 1;
}

/* The confirmed frontend branch of BCB80. Gameplay transport confirmation is
 * a different owner and remains unadmitted here. */
int ssx3_frontend_map_notice(struct ssx3_frontend_map_ui_state *s,struct ssx3_ui_object *object,
 uint32_t code,int *transition,int *error)
{
 if(!error||!transition)return 0;*error=0;*transition=0;
 if(!s||!s->mode||!s->map||!s->services||!s->catalog){*error=EINVAL;return 0;}
 if(s->mode->map_context_kind!=0&&s->mode->map_context_kind!=1){*error=ENOTSUP;return 0;}
 if(!ssx3_game_services_map_notice_access(s->services,error))return 0;
 if(!object)return 1;
 if(s->confirming){*error=ENOTSUP;return 0;}
 int stage=s->mode->map_stage;uint32_t choice=object->command;
 if(code==1||code==2)return ssx3_frontend_map_focus(s,object,code==1,error);
 if(code==5){
  if(stage==0){if(choice>=3||!s->unavailable_peaks[choice])return map_play(s,4,error);
   if(!map_play(s,6,error))return 0;s->mode->map_peak=(int32_t)choice;return map_choose_stage(s,1,1,error);}
  if(stage==1){if(choice>=4){*error=EINVAL;return 0;}
   if(!s->unavailable_goals[choice])return map_play(s,4,error);
   if(!map_play(s,6,error))return 0;s->mode->map_group=(int32_t)choice;return map_choose_stage(s,2,1,error);}
  if(stage==2){int peak=s->mode->map_peak,group=s->mode->map_group;
   if(peak<0||peak>=3||group<0||group>=3||choice>=8){*error=EINVAL;return 0;}
   if(!s->unavailable[peak][group][choice])return map_play(s,4,error);
   const struct ssx3_frontend_map_event *e=group==0?(choice<4?&s->catalog->first[peak*4+choice]:NULL):
    group==1?(choice<5?&s->catalog->second[peak*5+choice]:NULL):&s->catalog->third[peak*8+choice];
   if(!e){*error=EINVAL;return 0;}if(!map_play(s,s->mode->map_context_kind==1?6:0,error))return 0;
   if(s->mode->map_context_kind==1&&!ssx3_game_services_select_provider(s->services,0,error))return 0;
   if(!ssx3_game_services_mode_course(s->services,e->id,error))return 0;
   s->mode->event_selected=1;int accepted=0;
   if(!ssx3_game_services_mode_category(s->services,e->mode,&accepted,error)||
      !ssx3_game_services_mode_event(s->services,e->argument,&accepted,error)||
      !ssx3_game_services_restore_active_selection_snapshot(s->services,error))return 0;
   map_begin_close(s);*transition=1;return 1;}
  *error=EINVAL;return 0;
 }
 if(code==6){if(stage==2)return map_choose_stage(s,1,0,error);
  if(stage==1)return map_choose_stage(s,0,1,error);
  if(stage==0){map_begin_close(s);*transition=1;return 1;}
  *error=EINVAL;return 0;}
 /* B5DC0 declines the tab branch for the frontend contexts. */
 if(code==7)return 1;
 return 1;
}
