#include "gameplay/awards/career.h"
#include "gameplay/awards/results.h"
#include "gameplay/awards/progress.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "frontend/mountain/map.h"
#include <errno.h>

/*52C80/52CD0 then52E00/52E60: the source selects the smallest
 * still-unreached threshold by its original signed index comparisons. */
static int32_t next_value(const int32_t values[4],int32_t current)
{
 int index=-1;for(int i=0;i<4;i++)if(current>=values[i]){index=i;break;}
 int32_t result=0;
 for(int i=0;i<4;i++)if(index==-1||i<index)if(!result||result>values[i])result=values[i];
 return result;
}
/*52EC0, synchronous on the real kind-13 service actor. Its two actual
 * enclosing state callers remain responsible for when this is executed. */
int ssx3_rider_award_career_initialize(struct ssx3_native_game_process_context *p,
 struct ssx3_game_services_owner *services)
{
 if(!p||!services)return EINVAL;
 int e;
 ssx3_rider_award_results_reset(&p->rider_awards);
 struct ssx3_character_process *c=NULL;int error=0;
 if(!ssx3_game_services_characters(services,&c,&error))return error?error:EIO;
 if(!c)return ENODATA;
 int32_t slot;if(!ssx3_character_find_selection(c,0,&slot)||slot<0||slot>=6)return ENODATA;
 uint32_t mapped=c->active_selections[slot];if(mapped>=6)return ERANGE;
 int32_t character=c->selections[mapped].character,profile;
 if(character<0||character>=10||!ssx3_character_selected_category(c,(unsigned)slot,&profile)||profile<0||profile>=3)return ERANGE;
 const struct ssx3_frontend_map_catalog *catalog=&p->game_mode.map_catalog;
 int present=0;e=ssx3_game_services_kind_access(services,11,&present);if(e)return e;if(!present)return ENODATA;
 e=ssx3_rider_award_next_threshold(c,catalog,0,character,&p->rider_award_next_threshold);if(e)return e;
 for(unsigned kind=0;kind<2;kind++)for(unsigned peak=0;peak<3;peak++){
  e=ssx3_game_services_kind_access(services,10,&present);if(e)return e;if(!present)return ENODATA;
  int32_t items,total,marked,all;
  e=ssx3_frontend_map_career_group(catalog,&c->profiles[profile][character],&c->profiles[0][character],(int32_t)peak,&items,&total,&marked,&all);if(e)return e;
  if(!p->gameplay){uint32_t local;if(!ssx3_character_local_group_count(c,0,(unsigned)character,(int32_t)peak,&local))return ENODATA;items=(int32_t)local;}
  if(!kind)p->rider_award_collectible_next[peak]=next_value(catalog->group_thresholds[peak],items);
  else p->rider_award_challenge_next[peak]=next_value(catalog->marked_thresholds[peak],marked);
 }
 /* 52F28 first touches the kind-13 words after all threshold stores. */
 struct ssx3_mode_award_words *words=NULL;
 e=ssx3_game_services_award_words_borrow_marshaled(services,&words);if(e)return e;
 if(!words)return ENODATA;
 words->amount=0;words->medal=-1;words->initialized=1;return 0;
}
