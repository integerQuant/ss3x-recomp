#include "player/effects/color_pulse.h"
#include "player/state/owner.h"
#include "services/numeric/renderer_numeric.h"

/* 1472A0: virtual +1c is Player+844 (118C0). x87 stores are kept
 * at the original local boundaries; PC24 intermediates remain extended. */
void ssx3_player_color_pulse_update(struct ssx3_player_color_pulse *pulse,
 const struct ssx3_player *player,const struct ssx3_player_color_pulse_tuning *t)
{
 if(!player->view_icon_class)return;
 double v=ssx3_native_pc24_mul_pair_extended(t->angular_rate,0x1.111112p-6f);
 float phase=ssx3_native_pc24_add_store(v,pulse->phase);
 v=ssx3_native_pc24_mul_pair_extended(phase,0x1.45f306p-3f);
 float quotient=ssx3_native_pc24_add_store(v,0.5f);
 float cycles=ssx3_native_original_floor_f32(quotient);
 v=ssx3_native_pc24_mul_pair_extended(cycles,0x1.921fb6p+2f);
 pulse->phase=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,phase));
 float cosine=ssx3_native_original_cos_f32(pulse->phase);
 v=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(cosine),1.0f);
 float mix=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(v,0.5f));
 float inverse=ssx3_native_original_sub_f32(1.0f,mix);
 for(unsigned i=0;i<4;i++){
  double a=ssx3_native_pc24_mul_pair_extended(inverse,pulse->second[i]);
  double b=ssx3_native_pc24_mul_pair_extended(mix,pulse->first[i]);
  pulse->current[i]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(a,b));
 }
}
