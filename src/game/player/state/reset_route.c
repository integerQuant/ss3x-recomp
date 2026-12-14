#include "player/state/reset_route.h"
#include "player/state/service_scale.h"
#include "services/modes/game_mode_selection.h"
#include "frontend/mountain/map.h"
#include <errno.h>
int ssx3_player_select_reset_route(const struct ssx3_character_process *characters,
 const struct ssx3_game_services_data *data,const struct ssx3_game_mode_selection *mode,
 const struct ssx3_frontend_map_catalog *catalog,unsigned selection,struct ssx3_player_reset_route *out)
{
 if(!mode||!catalog||!out)return EINVAL;
 uint8_t enabled;int error=ssx3_player_profile_enabled(characters,data,selection,&enabled);
 if(error)return error;
 int have_course=0;int32_t course_id=0;
 if(enabled&&mode->session==0){
  if(mode->course<0||mode->course>=23)return EINVAL;
  course_id=catalog->course_id[mode->course];have_course=1;
  if(course_id==14&&mode->category==4){
   out->kind=SSX3_PLAYER_RESET_SPECIAL;return 0;
  }
 }
 if(mode->category!=4&&mode->category!=5&&mode->category!=6){
  out->kind=SSX3_PLAYER_RESET_STANDARD;return 0;
 }
 if(!have_course){if(mode->course<0||mode->course>=23)return EINVAL;course_id=catalog->course_id[mode->course];}
 out->kind=SSX3_PLAYER_RESET_COURSE;
 if(course_id>=14&&course_id<=16){out->spawn_group=1;out->spawn_player=(int32_t)selection;}
 else if(course_id>=17&&course_id<=21){out->spawn_group=2;out->spawn_player=0;}
 else {out->spawn_group=2;out->spawn_player=1;}
 return 0;
}
