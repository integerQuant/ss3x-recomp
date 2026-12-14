#ifndef SSX3_NATIVE_GAME_VIEW_SCRIPT_SHAKE_H
#define SSX3_NATIVE_GAME_VIEW_SCRIPT_SHAKE_H

struct ssx3_game_view_algorithm;
struct ssx3_game_random;
struct ssx3_render_world;
struct ssx3_game_view_script_shake {
 float previous[3],current[3],position_strength,rotation_strength,position_elapsed,rotation_elapsed,position_period,rotation_period;
};
struct ssx3_game_view_script_shake *ssx3_game_view_algorithm_script_shake(struct ssx3_game_view_algorithm *);
void ssx3_game_view_script_shake_construct(struct ssx3_game_view_script_shake *);
void ssx3_game_view_script_shake_position(struct ssx3_game_view_script_shake *,struct ssx3_game_random *,float);
void ssx3_game_view_script_shake_rotation(struct ssx3_game_view_script_shake *,struct ssx3_game_random *,float);
void ssx3_game_view_script_shake_translation(const struct ssx3_game_view_script_shake *,const struct ssx3_render_world *,float,float,float[4]);
float ssx3_game_view_script_shake_roll(const struct ssx3_game_view_script_shake *);

#endif
