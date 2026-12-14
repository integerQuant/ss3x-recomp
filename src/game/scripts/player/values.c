#include "scripts/player/player_script.h"
#include "player/state/owner.h"
#include "scripts/runtime/script_scope.h"
#include "scripts/runtime/script_program_asset.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>

/* 22FC0..230D0, after the actual transform and RiderAnim operations. The
 * parent Player owns this embedded module through all later script calls. */
int ssx3_player_script_enter_values(struct ssx3_player_script *o,struct ssx3_native_script_scope *scope)
{
 if(!o||!o->player||!scope||!scope->command)return EINVAL;
 const struct ssx3_script_rider_metadata *r=&scope->command->rider;
 o->player->effect_owner_active=1;o->sound_pending=0;o->saved_stance=o->player->current_stance;
 for(unsigned i=0;i<4;i++)o->sound_handles[i]=-1;
 o->player->effect_flag_aac=r->flags[3]!=0;o->player->effect_flag_aad=1;
 o->player->effect_flag_a87=r->flags[0]!=0;
 struct ssx3_native_script_value_view v[9];int error=ssx3_native_script_scope_read_values(scope,v,9);
 if(error)return error;
 for(unsigned i=3;i<9;i++)if(v[i].kind!=0)return EINVAL;
 float first=ssx3_native_original_mul_f32(v[6].current.scalar,0x1.1df46ap-6f);
 float second=ssx3_native_original_mul_f32(v[7].current.scalar,0x1.1df46ap-6f);
 for(unsigned i=0;i<3;i++)o->event_position[i]=v[i+3].current.scalar;
 o->event_position[3]=1.0f;
 o->event_rotation[0]=first;o->event_rotation[1]=second;
 o->event_rotation[2]=ssx3_native_original_mul_f32(v[8].current.scalar,0x1.1df46ap-6f);
 return 0;
}

/* 2674F..26778, after F6800, 264E0 and the actual conditional FD390 call. */
int ssx3_player_script_leave_flags(struct ssx3_player_script *o)
{
 if(!o||!o->player)return EINVAL;
 o->player->effect_flag_aac=0;
 o->player->effect_flag_aad=1;
 o->event_state_ab0=0;
 o->player->effect_owner_active=0;
 o->player->effect_flag_a87=0;
 return 0;
}

/* 231AC..23302 occurs only after the complete real 309E0 reset. */
int ssx3_player_script_enter_channels(struct ssx3_player_script *o)
{
 if(!o||!o->player)return EINVAL;
 ssx3_player_channels_reset(o->player->channels);
 return 0;
}
