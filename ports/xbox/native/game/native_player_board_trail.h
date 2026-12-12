#ifndef SSX3_NATIVE_PLAYER_BOARD_TRAIL_H
#define SSX3_NATIVE_PLAYER_BOARD_TRAIL_H
#include <stdint.h>
/* 13DBD0: Player-owned six-lane BoardTrail backing. Construction, reset
 * and retirement are native; update/draw callers remain separate conversions. */
struct ssx3_player_board_trail_storage;
struct ssx3_player_board_trail {
 struct ssx3_player_board_trail_storage *storage;
 float (*positions)[64][3];
 uint32_t (*colors)[64];
 uint16_t (*coordinates)[64][2];
 uint16_t *strip_indices[2],*triangle_indices[4];
 uint8_t position_written[6][64],color_bytes_written[6][64];
 int16_t seam_slots[48];
 int32_t seam_cursor,draw_bank,used,cursor,mode,distance_cooldown;
 uint32_t state_ec,state_f8;
 float last_point[4],previous[4],direction[4],gain[2];
 float surface_factor,scaled_factor;
};
struct ssx3_player_board_trail_uv {float left,middle,right;};
struct ssx3_menu_animation_owner;
struct ssx3_player_board_trail_gate {
 const int32_t *physics_state_e60,*physics_flag_40,*surface_index;
 const uint8_t *state_a84,*state_a87,*state_aac,*state_aad;
 const struct ssx3_menu_animation_owner *animation;
 const float *surface_factor_default,*surface_factor_1,*surface_factor_2,*surface_factor_3;
};
int ssx3_player_board_trail_open(struct ssx3_player_board_trail *,const struct ssx3_player_board_trail_uv *,const float rotation[4],const float zero[4]);
int ssx3_player_board_trail_reset(struct ssx3_player_board_trail *,const struct ssx3_player_board_trail_uv *,const float rotation[4],const float zero[4]);
/* 13CB05 updates the previous ring column from the live UV tuning. */
int ssx3_player_board_trail_store_uv(struct ssx3_player_board_trail *,uint32_t,const struct ssx3_player_board_trail_uv *);
/* 13B720 takes the live Player +4C0 vector and its three state bytes. */
int ssx3_player_board_trail_advance_needed(struct ssx3_player_board_trail *,const float position[4],uint8_t,uint8_t,uint8_t,float);
/* 13B820 returns a real emission decision and stores the selected live
 * surface factor only on its accepted branch. */
int ssx3_player_board_trail_should_emit(struct ssx3_player_board_trail *,const struct ssx3_player_board_trail_gate *,int *);
/* 13D74E fades the live packed colors using the process-owned count. */
void ssx3_player_board_trail_fade(struct ssx3_player_board_trail *,int32_t count);
struct ssx3_player_board_trail_indices {
 const uint16_t *strip,*wide,*seams;
 uint32_t strip_count,wide_count,seam_count;
};
int ssx3_player_board_trail_indices(struct ssx3_player_board_trail *,int32_t,
 struct ssx3_player_board_trail_indices *);
struct ssx3_renderer;struct ssx3_command_banks;
struct ssx3_player_board_trail_draw_inputs {
 uint32_t disabled;int32_t fade_count,history_limit;float pass_parameter;int16_t texture_selector;
};
int ssx3_player_board_trail_advance(struct ssx3_player_board_trail *,struct ssx3_renderer *,
 const struct ssx3_player_board_trail_draw_inputs *,struct ssx3_player_board_trail_indices *);
int ssx3_player_board_trail_draw(struct ssx3_player_board_trail *,struct ssx3_renderer *,
 struct ssx3_command_banks *,const struct ssx3_player_board_trail_draw_inputs *);
int ssx3_player_board_trail_storage_matches(const struct ssx3_player_board_trail *);
int ssx3_player_board_trail_storage_retain(struct ssx3_player_board_trail_storage *);
void ssx3_player_board_trail_storage_release(struct ssx3_player_board_trail_storage *);
void ssx3_player_board_trail_close(struct ssx3_player_board_trail *);
#endif
