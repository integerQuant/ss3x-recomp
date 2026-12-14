#include "frontend/mountain/mountain_trophy_ui.h"
#include "frontend/mountain/mountain_trophy_images.h"
#include "frontend/mountain/mountain_data.h"
#include "frontend/ui/object.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/sprite.h"
#include <errno.h>
int ssx3_mountain_trophy_image(struct ssx3_ui_object *object,struct ssx3_mountain_trophy_images *images,
 struct ssx3_game_services_owner *services,const struct ssx3_frontend_map_catalog *catalog,
 unsigned player,unsigned peak,unsigned kind,int selected,int *error)
{
 if(!error)return 0;*error=0;
 if(!object||!object->definition||object->definition->node_kind!=1||!images||!services||!catalog){*error=EINVAL;return 0;}
 int32_t selector=-1;
 if(selected==0){const struct ssx3_character_reward *reward=NULL;int complete=0;
  if(!ssx3_mountain_peak_reward(services,catalog,player,peak,kind,&reward,&complete,error))return 0;
  if(complete)selector=images->slot[0].selector;
 }else if(selected>0){unsigned count=0;int32_t medal=-1;
  if(!ssx3_mountain_goal(services,catalog,player,peak,kind,(unsigned)selected-1,&count,&medal,error))return 0;
  if(medal>=0){if(medal>=4){*error=EINVAL;return 0;}selector=images->slot[1+(unsigned)medal].selector;}
 }
 ssx3_ui_object_set_visible(object,selector>=0);
 if(selector>=0){struct ssx3_ui_sprite *sprite=(void *)object;sprite->texture=NULL;sprite->fallback_texture_selector=selector;}
 return 1;
}

#include "frontend/ui/first_state_context.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/text.h"
#include "services/numeric/renderer_numeric.h"
#include <stdio.h>
#include <string.h>
static int format(struct ssx3_ui_object *object,struct ssx3_ui_engine *engine,struct ssx3_ui_text_globals *globals,
 const char *key,const char *first,const char *second,int *error)
{
 if(!engine->locale||!globals||!object->definition||object->definition->node_kind!=7){*error=EINVAL;return 0;}
 const uint16_t *source=NULL;if(!ssx3_ui_locale_lookup(engine->locale,ssx3_ui_name_id(key),&source,error))return 0;
 /* The original leaves the preceding text unchanged on a NULL lookup. */
 if(!source)return 1;
 uint16_t out[512];size_t used=0;unsigned arg=0;
 for(size_t i=0;source[i];i++){
  if(source[i]!='%'){if(used==511){*error=EOVERFLOW;return 0;}out[used++]=source[i];continue;}
  uint16_t code=source[++i];if(code=='%'){if(used==511){*error=EOVERFLOW;return 0;}out[used++]='%';continue;}
  if(code!='d'&&code!='i'&&code!='u'&&code!='s'&&code!='S'){*error=ENOTSUP;return 0;}
  const char *part=arg++==0?first:second;if(!part){*error=EINVAL;return 0;}
  while(*part){if(used==511){*error=EOVERFLOW;return 0;}out[used++]=(uint8_t)*part++;}
 }
 out[used]=0;((struct ssx3_ui_text *)object)->text_key=0;
 return ssx3_ui_text_set_wide((void *)object,out,used,&globals->separator,error);
}
int ssx3_mountain_trophy_stats(struct ssx3_ui_object *object,struct ssx3_ui_engine *engine,struct ssx3_ui_text_globals *globals,
 struct ssx3_game_services_owner *services,const struct ssx3_frontend_map_catalog *catalog,
 unsigned player,unsigned peak,unsigned kind,int selected,int *error)
{
 if(!error)return 0;*error=0;if(!object||!engine||!services||!catalog||selected<0){*error=EINVAL;return 0;}
 ssx3_ui_object_set_visible(object,selected!=0);if(!selected)return 1;
 uint32_t value=0,total=0;if(!ssx3_mountain_goal_value(services,catalog,player,peak,kind,(unsigned)selected-1,&value,&total,error))return 0;
 char first[64],second[32];const char *key=NULL;second[0]=0;
 if(kind==0){float minutes=ssx3_native_original_u32_f32(value/60u),seconds=ssx3_native_original_u32_f32(value%60u);
  snprintf(first,sizeof first,"%02.0f:%02.0f",(double)minutes,(double)seconds);key="kT_OVRCMNYourBestTime";
 }else if(kind==1){int32_t signed_value;memcpy(&signed_value,&value,4);snprintf(first,sizeof first,"%d",signed_value);key="kT_OVRCMNYourBestScore";
 }else if(kind==2){int32_t a,b;memcpy(&a,&value,4);memcpy(&b,&total,4);snprintf(first,sizeof first,"%d",a);snprintf(second,sizeof second,"%d",b);
  key=selected==1?"kT_CMNColllectNum":"kT_CMNChalCompNum";
 }else if(kind==3){struct ssx3_game_configuration *config=NULL;if(!ssx3_game_services_configuration(services,&config,error))return 0;
  unsigned language=(config->current.flags>>22)&7u;char separator=language==0?',':language==2?'.':' ';int prefix=language!=1&&language!=3;
  int32_t amount;memcpy(&amount,&value,4);uint32_t magnitude=amount<0?0u-value:value;int32_t signed_magnitude;memcpy(&signed_magnitude,&magnitude,4);
  char raw[24];snprintf(raw,sizeof raw,"%d",signed_magnitude);size_t n=0,len=strlen(raw);if(prefix){first[n++]='$';first[n++]=' ';}if(amount<0)first[n++]='-';
  for(size_t i=0;i<len;i++){if(i&&(len-i)%3==0)first[n++]=separator;first[n++]=raw[i];}if(!prefix){first[n++]=' ';first[n++]='$';}first[n]=0;key="kT_CMNYouEarnedNum";
 }else {*error=EINVAL;return 0;}
 return format(object,engine,globals,key,first,kind==2?second:NULL,error);
}
