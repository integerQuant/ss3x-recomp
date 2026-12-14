#include "frontend/mountain/mountain_room_ui.h"
#include "frontend/mountain/mountain_data.h"
#include "frontend/mountain/map.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/object.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/sprite.h"
#include "frontend/ui/text.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
static int label(struct ssx3_ui_object *v,const char *key,int *error)
{if(!v->definition||v->definition->node_kind!=7){*error=EINVAL;return 0;}((struct ssx3_ui_text *)v)->text_key=ssx3_ui_name_id(key);v->flags&=~UINT32_C(4);return 1;}
static int sprite(struct ssx3_ui_engine *engine,struct ssx3_ui_object *v,const char *name,int *error)
{if(!engine->textures||!v->definition||v->definition->node_kind!=1){*error=EINVAL;return 0;}ssx3_ui_sprite_set_texture((void *)v,engine->textures,ssx3_ui_name_id(name));return 1;}
int ssx3_mountain_room_configure(struct ssx3_mountain_room_ui *o,struct ssx3_ui_engine *engine,struct ssx3_ui_object *v,int32_t rider_level,int *error)
{
 if(!error)return 0;*error=0;if(!o||!engine||!v){*error=EINVAL;return 0;}uint32_t id=v->identifier;
 if(id==ssx3_ui_name_id("screentitle"))return label(v,"kT_TITLETrophyRoom",error);
 if(id==ssx3_ui_name_id("Group peak pass")){o->pass_group=v;ssx3_ui_object_set_visible(v,0);return 1;}
 if(id==ssx3_ui_name_id("Front")){o->pass_front=v;ssx3_ui_object_set_visible(v,0);return 1;}
 if(id==ssx3_ui_name_id("peak pass")){o->pass_image=v;return 1;}
 if(id==ssx3_ui_name_id("helptext")){o->help=v;ssx3_ui_object_set_visible(v,0);return 1;}
 if(id==ssx3_ui_name_id("level numb back")||id==ssx3_ui_name_id("level numb front")){
  char name[16];/* Source stores one byte '0'+level rather than formatting an integer. */
  name[0]='n';name[1]='m';name[2]=(char)('0'+(uint8_t)rider_level);name[3]='w';name[4]=0;return sprite(engine,v,name,error);
 }
 if(id==ssx3_ui_name_id("Peak pass text")){v->command=0;return 1;}
 for(unsigned i=0;i<3;i++){char name[12];snprintf(name,sizeof name,"peak%u",i+1);if(id==ssx3_ui_name_id(name)){v->command=i+1;return 1;}}
 static const char *const families[]={"mrk_race_","mrk_slopestyle_","mrk_racebackcountry_","mrk_freestylebackcountry_","mrk_superpipe_","mrk_bigair_"};
 static const unsigned limits[]={5,3,3,3,3,3};
 for(unsigned family=0;family<6;family++)for(unsigned i=0;i<limits[family];i++){
  char name[40];snprintf(name,sizeof name,"%s%u",families[family],i);
  if(id==ssx3_ui_name_id(name)){o->markers[family][i]=v;ssx3_ui_object_set_visible(v,0);return 1;}
 }
 return 1;
}
int ssx3_mountain_room_refresh(struct ssx3_mountain_room_ui *o,struct ssx3_ui_engine *engine,
 struct ssx3_game_services_owner *services,const struct ssx3_frontend_map_catalog *catalog,unsigned player,int *error)
{
 if(!error)return 0;*error=0;if(!o||!engine||!services||!catalog||player>=2){*error=EINVAL;return 0;}
 unsigned used[6]={0};static const unsigned limits[]={5,3,3,3,3,3};
 for(unsigned peak=0;peak<3;peak++)for(unsigned kind=0;kind<2;kind++)for(unsigned row=0;row<5;row++){
  int type=catalog->score_requirements[peak][kind][row][0];if(type<0)break;if(type>5)continue;
  /* 97010 routes event kinds2/3 to pipe/big-air and4/5 to the two
   * backcountry arrays; node-family order differs from event-kind order. */
  static const unsigned marker_family[]={0,1,4,5,2,3};unsigned family=marker_family[type];
  if(used[family]>=limits[family]||!o->markers[family][used[family]]){*error=EINVAL;return 0;}
  unsigned count=0;int32_t medal=-1;if(!ssx3_mountain_goal(services,catalog,player,peak,kind,row,&count,&medal,error))return 0;
  struct ssx3_ui_object *v=o->markers[family][used[family]++];
  if(!sprite(engine,v,medal>=0&&medal<=3?"dot_visit arrow":"dot_loc arrow",error))return 0;
  ((struct ssx3_ui_sprite *)v)->fallback_texture_selector=-1;
  ssx3_ui_object_set_visible(v,1);
 }
 return 1;
}
