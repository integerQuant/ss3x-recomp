#ifndef SSX3_NATIVE_PLAYER_BOARD_TRAIL_FRAME_H
#define SSX3_NATIVE_PLAYER_BOARD_TRAIL_FRAME_H
#include <stdint.h>
struct ssx3_player;
/* One actual 13B970 call for the backed mode3 no-emission domain.
 * Representation copies propagate publication; later consumers must guard it. */
int ssx3_player_board_trail_frame_mode3(struct ssx3_player *);
struct ssx3_player_board_trail_tuning;
int ssx3_player_board_trail_frame_mode3_with_tuning(struct ssx3_player *,
 const struct ssx3_player_board_trail_tuning *);
struct ssx3_render_world;struct ssx3_player_process;
int ssx3_player_board_trail_update_mode3(struct ssx3_player *,
 const struct ssx3_player_board_trail_tuning *,struct ssx3_render_world *,const struct ssx3_player_process *);
int ssx3_player_board_trail_update(struct ssx3_player *,
 const struct ssx3_player_board_trail_tuning *,struct ssx3_render_world *,const struct ssx3_player_process *);
#endif
