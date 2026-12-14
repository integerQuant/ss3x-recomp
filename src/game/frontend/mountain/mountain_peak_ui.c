#include "frontend/mountain/mountain_peak_ui.h"
#include "frontend/mountain/mountain_data.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/riders/character_rewards.h"
#include "frontend/riders/character_process.h"
#include "frontend/mountain/map.h"
#include "services/game/game_services.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/object.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/text.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

static int label(struct ssx3_ui_object *v,const char *key,int *error)
{
 if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}
 ((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(key);v->flags&=~UINT32_C(4);return 1;
}
int ssx3_mountain_peak_configure(struct ssx3_mountain_peak_ui *o,struct ssx3_ui_engine *engine,
 struct ssx3_ui_object *v,struct ssx3_game_services_owner *services,const struct ssx3_frontend_map_catalog *catalog,
 unsigned player,unsigned peak,int *error)
{
 if(!error)return 0;*error=0;if(!o||!engine||!v||peak>=3){*error=EINVAL;return 0;}
 uint32_t id=v->identifier;
 if(id==ssx3_ui_name_id("screentitle")){
  static const char *const title[]={"kT_Peak1name","kT_Peak2name","kT_Peak3name"};return label(v,title[peak],error);
 }
 if(id==ssx3_ui_name_id("check")||id==ssx3_ui_name_id("nocheck")){
  if(!v->definition||v->definition->node_kind!=1){*error=EINVAL;return 0;}
  struct ssx3_ui_sprite *sprite=(void *)v;const struct ssx3_ui_texture_element *texture=sprite->texture;
  if(id==ssx3_ui_name_id("check"))o->check_texture=texture;else o->unchecked_texture=texture;return 1;
 }
 if(id==ssx3_ui_name_id("helptext")){o->help=v;ssx3_ui_object_set_visible(v,0);return 1;}
 static const char *const trophies[]={"trph_race","trph_freestyle","trph_explore","trph_earn"};
 static const char *const menu[]={"race","freestyle","explore","earnings"};
 for(unsigned i=0;i<4;i++){
  if(id==ssx3_ui_name_id(trophies[i])){
   if(!v->definition||v->definition->node_kind!=1||!engine->textures){*error=EINVAL;return 0;}
   o->trophies[i]=v;const struct ssx3_character_reward *reward=NULL;int complete=0;
   if(!ssx3_mountain_peak_reward(services,catalog,player,peak,i,&reward,&complete,error))return 0;
   if(!complete)ssx3_ui_object_set_visible(v,0);
   else {if(!reward->text[2]){*error=ENODATA;return 0;}ssx3_ui_sprite_set_texture((void *)v,engine->textures,ssx3_ui_name_id(reward->text[2]));}
   return 1;
  }
  if(id==ssx3_ui_name_id(menu[i])){v->command=i;return 1;}
 }
 for(unsigned i=0;i<5;i++){
  char key[24];struct ssx3_ui_object **slot=NULL;
  snprintf(key,sizeof key,"mdl_back%u",i);if(id==ssx3_ui_name_id(key))slot=&o->back[i];
  snprintf(key,sizeof key,"mdl_%u",i);if(id==ssx3_ui_name_id(key))slot=&o->medal[i];
  snprintf(key,sizeof key,"txtmdl_%u",i);if(id==ssx3_ui_name_id(key))slot=&o->labels[i];
  snprintf(key,sizeof key,"%utext blocks",i);if(id==ssx3_ui_name_id(key))slot=&o->blocks[i];
  snprintf(key,sizeof key,"%ucheck",i+1);if(id==ssx3_ui_name_id(key))slot=&o->checks[i];
  snprintf(key,sizeof key,"%unocheck",i+1);if(id==ssx3_ui_name_id(key))slot=&o->unchecked[i];
  if(slot){*slot=v;v->command=i;ssx3_ui_object_set_visible(v,0);return 1;}
 }
 return 1;
}

static int literal(struct ssx3_ui_engine *engine,struct ssx3_ui_object *v,const char *ascii,int *error)
{
 if(!engine||!engine->text_globals||!v||!v->definition||v->definition->node_kind!=7||!ascii){*error=EINVAL;return 0;}
 uint16_t text[128];size_t i=0;while(ascii[i]&&i<127){text[i]=(uint16_t)(int16_t)(int8_t)ascii[i];++i;}
 if(ascii[i]){*error=EOVERFLOW;return 0;}text[i]=0;((struct ssx3_ui_text *)v)->text_key=0;
 return ssx3_ui_text_set_wide((void *)v,text,i,&engine->text_globals->separator,error);
}
int ssx3_mountain_peak_goal_label(struct ssx3_ui_engine *engine,struct ssx3_ui_object *v,
 const struct ssx3_frontend_map_catalog *catalog,unsigned peak,unsigned kind,unsigned row,int *error)
{
 if(kind==3)return label(v,"kT_OVRCMNEarnings",error);
 if(kind==2)return label(v,row==0?"kT_OVRCMNCollectibles":"kT_TITLEBigChallenges",error);
 int type=catalog->score_requirements[peak][kind][row][0],course=catalog->score_requirements[peak][kind][row][1];
 if(type>=6&&type<=11){static const char *const keys[]={"kT_EventPk1Race","kT_EventPk2Race","kT_EventAllPeakRace","kT_EventPk1Jam","kT_EventPk2Jam","kT_EventAllPeakJam"};return label(v,keys[type-6],error);}
 static const char *const prefix[]={"Happiness","Ruthless","Throne"};
 if(type==5){char name[32];snprintf(name,sizeof name,"%s Jam",prefix[peak]);return literal(engine,v,name,error);}
 if(type==4){
  if(!engine->locale||!engine->text_globals){*error=ENODATA;return 0;}const uint16_t *caps=NULL;
  if(!ssx3_ui_locale_lookup(engine->locale,ssx3_ui_name_id("kT_cmnRaceCaps"),&caps,error))return 0;
  if(!caps){*error=ENODATA;return 0;}if(!v||!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}
  uint16_t text[128];size_t n=0;const char *p=prefix[peak];while(*p)text[n++]=(uint8_t)*p++;text[n++]=' ';
  while(*caps&&n<127)text[n++]=*caps++;if(*caps){*error=EOVERFLOW;return 0;}text[n]=0;((struct ssx3_ui_text *)v)->text_key=0;
  return ssx3_ui_text_set_wide((void *)v,text,n,&engine->text_globals->separator,error);
 }
 if(course<0||course>=23){*error=EINVAL;return 0;}return literal(engine,v,catalog->course_name[course],error);
}
int ssx3_mountain_peak_refresh(struct ssx3_mountain_peak_ui *o,struct ssx3_ui_engine *engine,
 struct ssx3_game_services_owner *services,const struct ssx3_frontend_map_catalog *catalog,
 unsigned player,unsigned peak,unsigned kind,int *error)
{
 if(!error)return 0;*error=0;if(!o||!engine||!services||!catalog||player>=2||peak>=3||kind>=4){*error=EINVAL;return 0;}
 for(unsigned i=0;i<5;i++){
  struct ssx3_ui_object *nodes[]={o->medal[i],o->back[i],o->labels[i],o->blocks[i],o->checks[i],o->unchecked[i]};
  for(unsigned j=0;j<6;j++){if(!nodes[j]){*error=EINVAL;return 0;}ssx3_ui_object_set_visible(nodes[j],0);}
 }
 unsigned count=0;while(count<5&&catalog->score_requirements[peak][kind][count][0]>=0)++count;
 struct ssx3_character_process *characters=NULL;if(!ssx3_game_services_characters(services,&characters,error))return 0;
 for(unsigned i=0;i<count;i++){
  unsigned admitted=0;int32_t medal=-1;if(!ssx3_mountain_goal(services,catalog,player,peak,kind,i,&admitted,&medal,error))return 0;
  if(!ssx3_mountain_peak_goal_label(engine,o->labels[i],catalog,peak,kind,i,error))return 0;
  ssx3_ui_object_set_visible(o->labels[i],1);ssx3_ui_object_set_visible(o->blocks[i],1);ssx3_ui_object_set_visible(o->back[i],1);
  if(medal<0)ssx3_ui_object_set_visible(o->unchecked[i],1);
  else {
   size_t index=kind*4u+(unsigned)medal;if(index>=characters->rewards.categories[1].count||!characters->rewards.categories[1].items[index].text[2]||!engine->textures||!o->medal[i]->definition||o->medal[i]->definition->node_kind!=1){*error=EINVAL;return 0;}
   ssx3_ui_sprite_set_texture((void *)o->medal[i],engine->textures,ssx3_ui_name_id(characters->rewards.categories[1].items[index].text[2]));
   ssx3_ui_object_set_visible(o->medal[i],1);ssx3_ui_object_set_visible(o->checks[i],1);
  }
 }
 return 1;
}

int ssx3_mountain_peak_help(struct ssx3_mountain_peak_ui *o,struct ssx3_game_services_owner *services,
 const struct ssx3_frontend_map_catalog *catalog,unsigned player,unsigned peak,unsigned kind,int *error)
{
 if(!error)return 0;*error=0;if(!o){*error=EINVAL;return 0;}if(!o->help)return 1;
 const struct ssx3_character_reward *reward=NULL;int complete=0;
 if(!ssx3_mountain_peak_reward(services,catalog,player,peak,kind,&reward,&complete,error))return 0;
 if(!label(o->help,complete?"kT_HELPSelectGoal":"kT_HELP_LockedGoal",error))return 0;
 ssx3_ui_object_set_visible(o->help,1);return 1;
}
