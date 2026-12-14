#ifndef SSX3_GAME_SERVICES_INTERNAL_H
#define SSX3_GAME_SERVICES_INTERNAL_H
#include "services/game/game_services.h"
#include "frontend/equipment/bolt_catalog.h"
#include <pthread.h>

/* The original service objects' common mutable member is permission to store
 * their live game values. Their data lives in the actual process owners below,
 * not an address arena or a copied representation of their vtables. */
struct service { unsigned char writable; };
struct award_service {struct service common;struct ssx3_mode_award_words words;};
struct kind10_service {struct service common;int32_t flag8;unsigned flag8_initialized;};
struct provider {
 struct ssx3_game_configuration *configuration;
 struct ssx3_character_process *characters;
};
struct ssx3_game_services_owner {
 pthread_t source_thread;
 struct ssx3_native_execution_manager **execution_slot;
 struct ssx3_native_file_channel *files;
 const int *live_priority;
 struct ssx3_native_game_process_context *process;
 struct ssx3_game_mode_process *mode;
 struct ssx3_game_configuration *configuration;
 struct ssx3_game_services_data *data;
 struct ssx3_bolt_catalog catalog;
 struct ssx3_character_process *characters;
 const struct ssx3_game_score_defaults *score_defaults;
 const struct ssx3_map_texture_catalog *map_catalog;
 struct ssx3_game_score_entry scores[26][5];
 struct service *services[14];
 struct provider *providers[3],*current;
 unsigned constructing,ready,active_calls,closing,state_load_loan;const void *replay_file_borrower;
 struct ssx3_game_save_stream *declined_stream;
 struct ssx3_native_file_result file_failure;
 int error;
};

struct services_call {
 struct ssx3_game_services_owner *owner;
 struct ssx3_game_configuration **configuration;
 struct ssx3_character_process **characters;
 int result,native_error;
 int32_t mode_value;int32_t *flag8_value;int *game_result,*kind0_present;
 uint8_t *playback;
 const char *track_text;
};

int ssx3_game_services_ensure_source(struct ssx3_game_services_owner *owner);
int ssx3_game_services_invoke(struct services_call *call,void (*operation)(void *),int *error);
int ssx3_game_services_kind_existing_source(struct ssx3_game_services_owner *o,unsigned kind,int *present);
void ssx3_game_services_finish_call(struct services_call *call);
#endif
