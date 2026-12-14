#include "component_checks.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "services/game/game_configuration.h"
#include "services/saves/game_save_encode.h"
#include "frontend/riders/character_process.h"
#include <errno.h>
#include <string.h>

/* Exercise real source-owned record producers/consumers. The serialized
 * pointer cell never replaces any existing native equipment allocation. */
int ssx3_test_save_records(struct ssx3_game_services_owner *services,
 struct ssx3_game_services_data *data,struct ssx3_game_configuration *configuration)
{
 struct ssx3_character_process *characters=NULL;const void *wire=NULL;
 size_t bytes=0;int error=0,accepted=0;
 if(!ssx3_game_services_characters(services,&characters,&error))return error?error:EIO;
 struct ssx3_game_configuration_values saved=configuration->current;
 if(!ssx3_game_services_encode_settings(services,&wire,&bytes,&error))return error?error:EIO;
 if(bytes!=SSX3_GAME_SAVE_SETTINGS_BYTES)return EINVAL;
 configuration->current.flags^=UINT32_C(0x00300000);configuration->current.values^=UINT32_C(0x12345678);
 uint32_t viewport=configuration->current.flags&UINT32_C(0x00300000);
 if(!ssx3_game_services_restore_settings(services,wire,bytes,&accepted,&error))return error?error:EIO;
 if(!accepted||configuration->current.flags!=((saved.flags&~UINT32_C(0x00300000))|viewport)||
    configuration->current.values!=saved.values)return EINVAL;
 configuration->current=saved;ssx3_game_configuration_store(configuration);
 struct ssx3_character_selection before[6];memcpy(before,characters->selections,sizeof before);
 int16_t *reverse[10];for(unsigned i=0;i<10;i++)reverse[i]=characters->profiles[0][i].equipment.reverse;
 if(!ssx3_game_services_encode_profile(services,0,&wire,&bytes,&error))return error?error:EIO;
 if(bytes!=SSX3_GAME_SAVE_PROFILE_BYTES||memcmp(before,characters->selections,sizeof before)||
    memcmp(data->current_selections,characters->selections,sizeof before))return EINVAL;
 const unsigned char *p=wire;
 if(p[12+0x288]||p[12+0x289]||p[12+0x28a]||p[12+0x28b])return EINVAL;
 if(!ssx3_game_services_restore_profile(services,0,wire,bytes,&accepted,&error))return error?error:EIO;
 if(!accepted)return EINVAL;
 for(unsigned i=0;i<10;i++)if(reverse[i]!=characters->profiles[0][i].equipment.reverse)return EINVAL;
 /* Original CRC comparison includes the entire serialized DWORD. */
 ((unsigned char *)wire)[bytes-1]^=0x80;
 if(!ssx3_game_services_restore_profile(services,0,wire,bytes,&accepted,&error))return error?error:EIO;
 if(accepted)return EINVAL;
 /* Cross the actual service -> mode -> character snapshot join. The menu
  * must publish the session it just selected, rather than a stale copy. */
 if(!ssx3_game_services_mode_session(services,2,&error)||
    !ssx3_game_services_restore_active_selection_snapshot(services,&error))return error?error:EIO;
 if(characters->active_selections[12]!=2||characters->active_selections[13]!=2||
    characters->active_selections[15]!=0||((characters->active_selections[18]>>8)&255u)!=2)return EINVAL;
 for(unsigned i=0;i<6;i++)if(characters->active_selections[i]!=i||characters->active_selections[6+i]!=i)return EINVAL;
 /* Real keyboard text crosses the Source service boundary into all ten
  * existing profile owners. BRONCO hashes to the authenticated unlock13 case. */
 const uint32_t unlock=UINT32_C(1)<<27;
 for(unsigned i=0;i<10;i++)characters->profiles[0][i].detail[9]&=~unlock;
 int recognized=0;
 if(!ssx3_game_services_apply_cheat(services,NULL,"BRONCO",&recognized,&error))return error?error:EIO;
 if(!recognized)return EINVAL;
 for(unsigned i=0;i<10;i++)if(!(characters->profiles[0][i].detail[9]&unlock))return EINVAL;
 if(!ssx3_game_services_apply_cheat(services,NULL,"native-fixture-unknown",&recognized,&error))return error?error:EIO;
 if(recognized)return EINVAL;
 return 0;
}
