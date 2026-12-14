#ifndef SSX3_NATIVE_PLAYER_ANIMATION_OPS_H
#define SSX3_NATIVE_PLAYER_ANIMATION_OPS_H
#include <stdint.h>
struct ssx3_menu_animation_owner;struct ssx3_menu_animation_node;struct ssx3_animation_process;
/*20E370/20AC90. Caller resolves the original mutable selector before this
 * real temporary-node sample; no ordinary Rider is advanced or completed. */
int ssx3_player_animation_sample_root(const struct ssx3_menu_animation_owner *,struct ssx3_animation_process *,
 uint32_t kind,uint32_t selector,float time,const float identity[8],const float origin[4],float out[8]);
int ssx3_player_script_animation_transform(struct ssx3_menu_animation_owner *,const float adjustment[8],const float origin[4]);
int ssx3_player_script_animation_turn(struct ssx3_menu_animation_owner *,float angle,const float axis[4],const float origin[4]);
int ssx3_player_script_animation_install(struct ssx3_animation_process *,struct ssx3_menu_animation_owner *,uint32_t selection,uint32_t selector,float fade,const float identity[8]);
int ssx3_player_script_animation_time(struct ssx3_menu_animation_node *,unsigned channel,float time);
/*200D0 writes only the future node transform, including negated zero. */
int ssx3_player_animation_future_turn(struct ssx3_menu_animation_owner *,float angle,const float axis[4],const float origin[4]);
#endif
