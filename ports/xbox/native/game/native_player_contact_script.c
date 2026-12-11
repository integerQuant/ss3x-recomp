#include "native_player_contact_script.h"
#include "native_player_owner.h"
#include "native_player_reset.h"
#include "native_player_impact.h"
#include "native_grid_object.h"
#include "native_grid_actor_binding.h"
#include "native_wscript_process.h"
#include "native_gameplay_owner.h"
#include <errno.h>
int ssx3_player_contact_script(struct ssx3_player *p,const struct ssx3_player_reset_services *s)
{
 if(!p||!s||!s->module||!s->scripts)return EINVAL;
 return ssx3_player_impact_dispatch(p,s);
}
