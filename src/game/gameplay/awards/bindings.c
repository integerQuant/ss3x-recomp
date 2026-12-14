#include "gameplay/awards/special.h"
#include "gameplay/awards/apply.h"
#include "player/state/owner.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services.h"
#include <errno.h>
int ssx3_rider_award_player_identity(struct ssx3_player *p,int32_t *identity)
{
 if(!p||!identity)return EINVAL;
 /*Concrete Human11890 reads this selection value, distinct from840. */
 *identity=p->selection_index;return 0;
}
int ssx3_rider_award_acquire_kind13(struct ssx3_rider_award_services *s)
{
 if(!s||!s->services)return EINVAL;
 int e=ssx3_game_services_rider_award_access(s->services,13);if(e)return e;
 return ssx3_game_services_rider_award_profiles_marshaled(s->services,s);
}
int ssx3_rider_award_resolve_profile(struct ssx3_rider_award_services *s,int32_t identity,int32_t *profile,int32_t *character)
{
 if(!s||!s->characters||!profile||!character||identity<0||identity>=6)return EINVAL;
 struct ssx3_character_process *c=s->characters;
 if(!ssx3_character_selected_category(c,(unsigned)identity,profile))return ERANGE;
 uint32_t index=c->active_selections[identity];if(index>=6)return ERANGE;
 *character=c->selections[index].character;
 return *profile>=0&&*profile<3&&*character>=0&&*character<10?0:ERANGE;
}
