#include "frontend/equipment/service.h"
#include "frontend/equipment/profile.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include <errno.h>
#include <string.h>

int ssx3_equipment_service_current(struct ssx3_game_services_owner *owner,unsigned player,
 int32_t *character,struct ssx3_bolt_equipment **equipment,int32_t *credit,int *error)
{
 if(!error)return 0;*error=0;
 if(!owner||!character||!equipment||!credit||player>=2){*error=EINVAL;return 0;}
 if(!ssx3_game_services_current_character(owner,player,character,error))return 0;
 if(*character<0||*character>=10){*error=EINVAL;return 0;}
 struct ssx3_character_process *process=NULL;
 if(!ssx3_game_services_characters(owner,&process,error))return 0;
 struct ssx3_character_settings *profile=&process->profiles[player][*character];
 if(!profile->equipment.admitted){*error=EINVAL;return 0;}
 *equipment=&profile->equipment;memcpy(credit,&profile->progress[0],sizeof *credit);return 1;
}
int ssx3_equipment_service_purchase(struct ssx3_game_services_owner *owner,unsigned player,
 unsigned character,int32_t identifier,int debit,int32_t *remaining,int *error)
{
 if(!error)return 0;*error=0;
 if(!owner||!remaining||player>=2||character>=10){*error=EINVAL;return 0;}
 /* The current-character getter enforces the real Source service admission. */
 int32_t current;
 if(!ssx3_game_services_current_character(owner,player,&current,error))return 0;
 struct ssx3_character_process *process=NULL;
 if(!ssx3_game_services_characters(owner,&process,error))return 0;
 struct ssx3_character_settings *profile=&process->profiles[player][character];
 *error=ssx3_native_equipment_profile_purchase(&profile->equipment,identifier,
  &profile->progress[0],debit,remaining);return *error==0;
}
