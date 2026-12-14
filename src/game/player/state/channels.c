#include "player/state/channels.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
void ssx3_player_channels_construct(struct ssx3_player_channel c[SSX3_PLAYER_CHANNEL_COUNT])
{memset(c,0,7*sizeof *c);}
void ssx3_player_channels_reset(struct ssx3_player_channel c[SSX3_PLAYER_CHANNEL_COUNT])
{
 memset(c,0,SSX3_PLAYER_CHANNEL_COUNT*sizeof *c);
 c[SSX3_PLAYER_CHANNEL_9].current=c[SSX3_PLAYER_CHANNEL_9].target=1.0f;
}
float ssx3_player_channel_approach(float current,float target,float step)
{
 /* 1E900 compares retained PC24 sums before any single-width store. The
  * first unordered comparison continues; the second selects target. */
 double upper=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(target),
                                          ssx3_native_pc24_load_extended(step));
 if(ssx3_native_pc24_compare_registers(upper,ssx3_native_pc24_load_extended(current))==SSX3_NUM_LESS)
  return ssx3_native_original_sub_f32(current,step);
 double lower=ssx3_native_pc24_sub_extended(target,step);
 if(ssx3_native_pc24_compare_registers(lower,ssx3_native_pc24_load_extended(current))==SSX3_NUM_GREATER)
  return ssx3_native_original_add_f32(current,step);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_load_extended(target));
}
void ssx3_player_channels_update(struct ssx3_player_channel c[SSX3_PLAYER_CHANNEL_COUNT])
{for(unsigned i=0;i<SSX3_PLAYER_CHANNEL_COUNT;i++)c[i].current=ssx3_player_channel_approach(c[i].current,c[i].target,c[i].step);}
void ssx3_player_channels_toggle_stance(struct ssx3_player_channel c[SSX3_PLAYER_CHANNEL_COUNT])
{
 static const unsigned selected[]={SSX3_PLAYER_BEND_260,SSX3_PLAYER_BEND_284,
  SSX3_PLAYER_BEND_278,SSX3_PLAYER_CHANNEL_1,SSX3_PLAYER_CHANNEL_12};
 for(unsigned i=0;i<sizeof selected/sizeof selected[0];i++){
  struct ssx3_player_channel *v=&c[selected[i]];
  v->current=ssx3_native_original_negate_f32(v->current);
  v->target=ssx3_native_original_negate_f32(v->target);
 }
}
