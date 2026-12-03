#ifndef SSX3_NATIVE_PLAYER_COLOR_PULSE_H
#define SSX3_NATIVE_PLAYER_COLOR_PULSE_H
struct ssx3_player;
struct ssx3_native_gameplay_state;
struct ssx3_game_services_owner;
struct ssx3_renderer;
struct ssx3_command_banks;
/* Mutable process input at 301CC8. */
struct ssx3_player_color_pulse_tuning {float angular_rate;};
/* Real 147380 Player child. 147230 initializes and 1472A0 updates these
 * three vectors and the phase; the enclosing Player owns the lifetime. */
struct ssx3_player_color_pulse {
 float phase, first[4],second[4],current[4];
};
void ssx3_player_color_pulse_tuning_initialize(struct ssx3_player_color_pulse_tuning *);
void ssx3_player_color_pulse_reset(struct ssx3_player_color_pulse *);
void ssx3_player_color_pulse_update(struct ssx3_player_color_pulse *,const struct ssx3_player *,const struct ssx3_player_color_pulse_tuning *);
int ssx3_player_color_pulse_draw(const struct ssx3_player_color_pulse *,const struct ssx3_player *,const struct ssx3_native_gameplay_state *,struct ssx3_game_services_owner *,struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
