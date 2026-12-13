#ifndef SSX3_NATIVE_PLAYER_BOARD_FRAME_H
#define SSX3_NATIVE_PLAYER_BOARD_FRAME_H
struct ssx3_player;struct ssx3_player_reset_services;struct ssx3_render_world;
int ssx3_player_board_override_advance(struct ssx3_player *,const struct ssx3_render_world *,float,float);
/* Complete mode-2 operations targeted by 2FE50 and 2FEC0 respectively.
 * They borrow the actual Player, World, Rider, Sound and process owners;
 * enclosing Player frame and Replay scheduling remain separately guarded. */
int ssx3_player_board_first_phase(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_board_second_phase(struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
