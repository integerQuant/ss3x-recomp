#include "gameplay/awards/notices.h"
#include "services/modes/mode_notice.h"
#include "services/numeric/game_random.h"
#include "frontend/ui/context_lookup.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/riders/character_settings.h"
#include <errno.h>
#include <string.h>
/* IDs F7..FF: ctor payload mode1 and group category8 => one RNG draw. */
int ssx3_rider_award_notice_enqueue(struct ssx3_character_settings *o,struct ssx3_game_random *rng,struct ssx3_ui_engine *ui,uint32_t id)
{
 if(id<0xf7||id>0xff)return EINVAL;
 return ssx3_mode_notice_enqueue(o,rng,ui,id,0);
}
