#ifndef SSX3_NATIVE_PLAYER_MANAGER_FRAME_H
#define SSX3_NATIVE_PLAYER_MANAGER_FRAME_H
struct ssx3_player_manager;struct ssx3_player;struct ssx3_sound_cancel_outcome;
#include <stdint.h>
int ssx3_player_manager_domain_start90(struct ssx3_player_manager *,const void *,int *ready);
int ssx3_player_manager_domain_prepare90(struct ssx3_player_manager *,const void *,uint64_t *,int *ready);
int ssx3_player_manager_physics_begin(struct ssx3_player_manager *,const void *,int *ready);
int ssx3_player_manager_physics_step(struct ssx3_player_manager *,const void *,int *completed);
int ssx3_player_manager_physics_end(struct ssx3_player_manager *,const void *,int *completed);
int ssx3_player_manager_domain_end90(struct ssx3_player_manager *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_manager_domain_end_admit(struct ssx3_player_manager *,const void *);
int ssx3_player_manager_domain_begin(struct ssx3_player_manager *,const void *,int *ready);
int ssx3_player_manager_domain_step(struct ssx3_player_manager *,const void *,unsigned rate,int *completed);
int ssx3_player_manager_domain_finish(struct ssx3_player_manager *,const void *,int *completed);
int ssx3_player_manager_frame(struct ssx3_player_manager *,int *completed);
int ssx3_player_manager_frame_abort(struct ssx3_player_manager *);
/* The enclosing frame snapshots Source's actual roster once. Standalone
 * precursor checks retain their admitted two-Human roster. */
int ssx3_player_manager_select_update_roster(const struct ssx3_player_manager *,struct ssx3_player *[6],unsigned *);
unsigned ssx3_player_manager_frame_count(const struct ssx3_player_manager *);
struct ssx3_player *ssx3_player_manager_frame_player(const struct ssx3_player_manager *,unsigned);
int ssx3_player_manager_frame_owns(const struct ssx3_player_manager *,unsigned,const struct ssx3_player *);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_frame_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
