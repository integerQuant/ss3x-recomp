#ifndef SSX3_NATIVE_PLAYER_ATTACHED_EFFECTS_H
#define SSX3_NATIVE_PLAYER_ATTACHED_EFFECTS_H
#include <stdint.h>
struct ssx3_player;
struct ssx3_menu_particle_collection;
struct ssx3_menu_particle_shared;
struct ssx3_render_state;
struct ssx3_game_random;
/* 134AC0: the Player and the actual shared preset service stay borrowed. */
struct ssx3_player_attached_effects {
 struct ssx3_player *player;
 struct ssx3_menu_particle_collection *collection;
};
struct ssx3_player_bolt_on_entry { int32_t slot,attachment,preset; };
struct ssx3_player_bolt_on {
 struct ssx3_player *player;
 struct ssx3_player_attached_effects *attached;
 struct ssx3_player_bolt_on_entry entries[15];
 uint8_t enabled;
};
int ssx3_player_attached_construct(struct ssx3_player_attached_effects *,struct ssx3_player *,struct ssx3_menu_particle_shared *);
int ssx3_player_attached_close(struct ssx3_player_attached_effects *);
void ssx3_player_bolt_on_construct(struct ssx3_player_bolt_on *,struct ssx3_player *,struct ssx3_player_attached_effects *);
void ssx3_player_bolt_on_reset(struct ssx3_player_bolt_on *);
int ssx3_player_bolt_on_close(struct ssx3_player_bolt_on *);
int ssx3_player_bolt_on_add(struct ssx3_player_bolt_on *,int32_t preset,int32_t attachment,const float matrix[16],const float zero[4],const struct ssx3_render_state *,struct ssx3_game_random *,int32_t *index);
#endif
