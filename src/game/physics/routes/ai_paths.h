#ifndef SSX3_NATIVE_AI_PATHS_H
#define SSX3_NATIVE_AI_PATHS_H
#include "physics/routes/track_data.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_player_manager;struct ssx3_player_process;struct ssx3_game_services_owner;
struct ssx3_game_mode_selection;struct ssx3_grid_descriptor;
/* DF9C0's independently owned 50-entry section-to-category mapping. */
struct ssx3_player_track_identifiers {int32_t identifier[50];};
int ssx3_player_track_identifiers_construct(struct ssx3_player_track_identifiers *,
 struct ssx3_game_services_owner *,const struct ssx3_grid_descriptor *,const char *const [50]);
/* Process singleton 342DA8; its data address stays stable across EC370.
 * Previous native backing remains live until every actual Player rebinds. */
struct ssx3_ai_paths {
 struct ssx3_player_track_data data,previous;
 unsigned char *backing,*previous_backing;
 size_t backing_size;int initialized,replacing,retiring;int32_t next_player;
 unsigned world_borrowers;
 struct ssx3_player_manager *manager;
 const struct ssx3_player_process *process;
};
int ssx3_ai_paths_select(const struct ssx3_player_track_identifiers *,
 struct ssx3_game_services_owner *,const struct ssx3_game_mode_selection *,uint32_t,int *);
int ssx3_ai_paths_replace(struct ssx3_ai_paths *,struct ssx3_player_manager *,
 const struct ssx3_player_process *,unsigned char **,size_t);
int ssx3_ai_paths_continue(struct ssx3_ai_paths *);
int ssx3_ai_paths_detach_manager(struct ssx3_ai_paths *,struct ssx3_player_manager *);
/* CC705: stop new use; retain native data until actual borrowers detach. */
int ssx3_ai_paths_begin_retire(struct ssx3_ai_paths *);
int ssx3_ai_paths_close(struct ssx3_ai_paths *);
#endif
