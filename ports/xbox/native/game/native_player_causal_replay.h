#ifndef SSX3_NATIVE_PLAYER_CAUSAL_REPLAY_H
#define SSX3_NATIVE_PLAYER_CAUSAL_REPLAY_H
#include "native_decoded_input.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_player_manager;struct ssx3_native_input_backlog;struct ssx3_native_ui_controller;
struct ssx3_course_input_controller;struct ssx3_native_gameplay_state;
#define SSX3_REPLAY_LITERAL_GROUP (UINT32_MAX-1u)
struct ssx3_causal_replay_row {
 uint64_t revision,end_ns;
 struct ssx3_native_game_controls controls;
};
struct ssx3_replay_literal_reader;
struct ssx3_causal_replay_readers {
 struct ssx3_native_decoded_input *group[6];
 struct ssx3_replay_literal_reader *literal;
};
struct ssx3_replay_literal_loan {
 uint64_t token,revision;
 struct ssx3_native_game_controls controls;
};
struct ssx3_player_causal_replay_roster {int32_t selection;uint32_t group,port;unsigned char *actions;size_t actions_size;
 struct ssx3_causal_replay_row *rows;size_t count;};
struct ssx3_player_causal_replay_image {
 uint32_t version,roster_count,group_count;
 struct ssx3_player_causal_replay_roster roster[6];
 struct ssx3_native_decoded_replay_image groups[6];
};
struct ssx3_native_action_map;
int ssx3_player_causal_replay_validate(const struct ssx3_player_causal_replay_image *);
int ssx3_player_causal_replay_match(const struct ssx3_native_action_map *,const unsigned char *,size_t);
int ssx3_player_causal_replay_actions(const struct ssx3_native_action_map *,void **,size_t *);
void ssx3_player_causal_replay_image_close(struct ssx3_player_causal_replay_image *);
int ssx3_player_causal_replay_recheck(struct ssx3_player_manager *,const void *,uint64_t,const struct ssx3_player_causal_replay_image *);
int ssx3_player_causal_replay_capture(struct ssx3_player_manager *,const void *,uint64_t,struct ssx3_player_causal_replay_image *);
int ssx3_player_causal_replay_restore(struct ssx3_causal_replay_readers *,const struct ssx3_player_causal_replay_image *,uint64_t);
int ssx3_player_causal_replay_readers_close(struct ssx3_causal_replay_readers *);
int ssx3_native_input_backlog_capture(const struct ssx3_native_input_backlog *,const struct ssx3_native_ui_controller *,struct ssx3_player_causal_replay_roster *);
int ssx3_native_input_backlog_restore(struct ssx3_native_input_backlog *,const struct ssx3_native_ui_controller *,const struct ssx3_player_causal_replay_roster *);
int ssx3_replay_literal_restore(struct ssx3_replay_literal_reader **,const struct ssx3_player_causal_replay_image *,uint64_t);
int ssx3_replay_literal_claim(struct ssx3_replay_literal_reader *,unsigned,unsigned,const struct ssx3_native_action_map *,uint64_t,struct ssx3_replay_literal_loan *);
int ssx3_replay_literal_finish(struct ssx3_replay_literal_reader *,struct ssx3_replay_literal_loan *,int);
int ssx3_replay_literal_close(struct ssx3_replay_literal_reader **);
int ssx3_native_course_literal_capture(struct ssx3_native_gameplay_state *,const struct ssx3_course_input_controller *,const struct ssx3_native_ui_controller *,const void *,uint64_t,struct ssx3_player_causal_replay_roster *);
int ssx3_player_causal_replay_encode(const struct ssx3_player_causal_replay_image *,void **,size_t *);
int ssx3_player_causal_replay_decode(const void *,size_t,struct ssx3_player_causal_replay_image *);
#endif
