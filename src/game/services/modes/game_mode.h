#ifndef SSX3_NATIVE_GAME_MODE_H
#define SSX3_NATIVE_GAME_MODE_H
#include <stdint.h>
#include "services/game/game_score_defaults.h"
#include "services/modes/game_mode_selection.h"
#include "frontend/mountain/map.h"
#include "services/numeric/game_random.h"
#include "audio/process/sound_cancel_outcome.h"
/* Construction, common reset, singleton publication and destruction are represented.
 * Handler methods and their data must be added from their real consumers
 * before this owner can be used for game-mode selection. */
struct ssx3_game_mode_manager;
struct ssx3_game_mode_handler_0;
struct ssx3_game_mode_handler_1;
struct ssx3_game_mode_handler_2;
struct ssx3_game_mode_handler_4;
struct ssx3_game_mode_handler_5;
struct ssx3_game_mode_handler_6;
struct ssx3_game_mode_handler_7;
struct ssx3_game_mode_handler_8;
struct ssx3_game_mode_handler_9;
struct ssx3_game_mode_process {
 struct ssx3_game_random mode_random; /* Source 33A608: distinct mode stream. */
 struct ssx3_game_mode_manager *manager;
 struct ssx3_game_mode_manager *published;
 struct ssx3_game_mode_handler_0 *h0;
 struct ssx3_game_mode_handler_1 *h1;
 struct ssx3_game_mode_handler_2 *h2;
 struct ssx3_game_mode_handler_4 *h4;
 struct ssx3_game_mode_handler_5 *h5;
 struct ssx3_game_mode_handler_6 *h6;
 struct ssx3_game_mode_handler_7 *h7;
 struct ssx3_game_mode_handler_8 *h8;
 struct ssx3_game_mode_handler_9 *h9;
 /* Shared process arrays touched by the actual common handler. */
 int32_t slots[10], ranks[10], results[10];
 uint32_t counter_a;
 uint16_t small_a;
 uint8_t player_status[10]; /* Actual33A5A8..33A5B1, including the wide reset stores. */
 struct ssx3_game_mode_title_data title;
 struct ssx3_game_mode_selection selection;
 char map_time_text[64]; /* C48F0 persistent title-owned output. */
 /* Map globals survive individual EventSelect owners. */
 struct ssx3_frontend_map_catalog map_catalog;
 int32_t map_context_kind,map_retained,map_stage,map_group,map_peak;
 /* Actual title globals 2F46D0 / 2F46D4, retained across menu owners. */
 uint8_t event_selected;int32_t selected_event;
 /* 338D38: process-lifetime BSS, independent of the lazy manager. */
 uint8_t replay_active;
 /* 33A638: Source-owned, process-lifetime loading-hint cursor. */
 uint8_t loading_hint_cursor;
 /* Actual title-owned track string, initialized empty by 21D420. It
  * survives lazy manager/service recreation and retires at title disposal. */
 char *track_override;
 size_t track_capacity;
 unsigned prepared,service_borrowers,partial;
 struct {const void *caller;int error;unsigned executing,touched;int32_t selected;} selected_start;
 /* Native admission for CEEE0/CF080-produced handler0 rows. */
 uint8_t handler0_scores_ready;
};
/* Source actor owns this process. Failed manager allocation retains actual
 * handler allocations for close; this native failure does not claim the
 * original null dereference was successful. */
int ssx3_game_mode_prepare(struct ssx3_game_mode_process *,const void *executable,size_t bytes);
int ssx3_game_mode_open(struct ssx3_game_mode_process *,struct ssx3_game_mode_manager **);
int ssx3_game_mode_reset_selected(struct ssx3_game_mode_process *);
int ssx3_game_mode_close(struct ssx3_game_mode_process *);
/* E1AE0/E253A -> 2031A0: copy the supplied native text, preserving capacity
 * reuse. NULL denotes empty text. This does not select or launch a track. */
int ssx3_game_mode_set_track(struct ssx3_game_mode_process *,const char *);
/* 225090 title-lifetime destruction, after real manager/service users and
 * native process/base owners have retired; not CE190 manager destruction. */
void ssx3_game_mode_dispose_title(struct ssx3_game_mode_process *);
struct ssx3_player_manager;struct ssx3_game_services_owner;struct ssx3_game_services_data;
int ssx3_game_mode_update_total_ranking(struct ssx3_game_mode_process *,struct ssx3_player_manager *,struct ssx3_game_services_owner *,const struct ssx3_game_services_data *,unsigned player_index);
/* A71BD/A71E2 read the actual published manager, not selection data. */
/* CD340 selects CEEA0/CD720/CF280. Timer arithmetic wraps at 32 bits;
 * CF280 also wraps and compares its original signed 16-bit counters. */
int ssx3_game_mode_multiplayer_threshold_counts(const struct ssx3_game_mode_process *,uint16_t out[2]);
int ssx3_game_mode_threshold_award(struct ssx3_game_mode_process *,const struct ssx3_player_manager *,int32_t,int32_t,int *accepted);
int ssx3_game_mode_script_gates(const struct ssx3_game_mode_process *,uint8_t *,uint8_t *);
int ssx3_game_mode_result_first_phase(const struct ssx3_game_mode_process *,int32_t *);
int ssx3_game_mode_results10_state(const struct ssx3_game_mode_process *,int32_t *,int32_t *);
int ssx3_game_mode_hud_state(const struct ssx3_game_mode_process *,int32_t *current,int32_t *round_value,uint8_t *flag_b,int32_t *elapsed,uint8_t *flag_a);
void ssx3_game_mode_random_construct(struct ssx3_game_mode_process *);
void ssx3_game_mode_random_seed(struct ssx3_game_mode_process *,uint32_t);
int ssx3_game_mode_round_score(const struct ssx3_game_mode_process *,int32_t player,int32_t round,uint32_t *score);
struct ssx3_character_process;
/* Race session0/1 and session2 event0, using the selected native owner. */
int ssx3_game_mode_select_race(struct ssx3_game_mode_process *,int32_t,struct ssx3_player_manager *,struct ssx3_game_services_owner *,const struct ssx3_character_process *,const struct ssx3_game_services_data *);
int ssx3_game_mode_multiplayer_competition_result(struct ssx3_game_mode_process *,struct ssx3_player_manager *,unsigned);
int ssx3_game_mode_multiplayer_race_result(struct ssx3_game_mode_process *,struct ssx3_player_manager *,unsigned);
int ssx3_game_mode_select_handler1(struct ssx3_game_mode_process *,int32_t,struct ssx3_player_manager *,struct ssx3_game_services_owner *,const struct ssx3_character_process *,const struct ssx3_game_services_data *);
int ssx3_game_mode_handler1_start(struct ssx3_game_mode_process *,struct ssx3_player_manager *,struct ssx3_game_services_owner *,const struct ssx3_character_process *,const struct ssx3_game_services_data *);
int ssx3_game_mode_handler1_result(struct ssx3_game_mode_process *,struct ssx3_player_manager *,struct ssx3_game_services_owner *,struct ssx3_character_process *,const struct ssx3_game_services_data *,unsigned);
int ssx3_game_mode_select_handler0(struct ssx3_game_mode_process *,int32_t,struct ssx3_player_manager *,struct ssx3_game_services_owner *,const struct ssx3_character_process *,const struct ssx3_game_services_data *);
int ssx3_game_mode_handler0_start(struct ssx3_game_mode_process *,struct ssx3_player_manager *,struct ssx3_game_services_owner *,const struct ssx3_character_process *,const struct ssx3_game_services_data *);
int ssx3_game_mode_handler0_result(struct ssx3_game_mode_process *,struct ssx3_player_manager *,struct ssx3_game_services_owner *,struct ssx3_character_process *,const struct ssx3_game_services_data *,unsigned);
struct ssx3_rider_award_services;struct ssx3_game_score_entry;struct ssx3_frontend_rules;struct ssx3_ui_locale;struct ssx3_native_replay;struct ssx3_mode_award_words;struct ssx3_game_result;
int ssx3_game_mode_start_selected(struct ssx3_game_mode_process *,struct ssx3_player_manager *,struct ssx3_game_services_owner *,const struct ssx3_character_process *,const struct ssx3_game_services_data *);
int ssx3_game_mode_start_selected_owned_continue(struct ssx3_game_mode_process *,struct ssx3_player_manager *,struct ssx3_game_services_owner *,const struct ssx3_character_process *,const struct ssx3_game_services_data *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_game_mode_start_selected_owned_abort_continue(struct ssx3_game_mode_process *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_game_mode_select_event(struct ssx3_game_mode_process *,int32_t,struct ssx3_player_manager *,struct ssx3_game_services_owner *,const struct ssx3_character_process *,const struct ssx3_game_services_data *);
int ssx3_game_mode_select_event_owned_continue(struct ssx3_game_mode_process *,int32_t,struct ssx3_player_manager *,struct ssx3_game_services_owner *,const struct ssx3_character_process *,const struct ssx3_game_services_data *,const void *,int *,struct ssx3_sound_cancel_outcome *);
int ssx3_game_mode_selected_handler(const struct ssx3_game_mode_process *,int32_t *);
int ssx3_game_mode_handler0_submit_result(struct ssx3_game_mode_process *,struct ssx3_player_manager *,struct ssx3_rider_award_services *,struct ssx3_game_services_data *,const struct ssx3_frontend_rules *,struct ssx3_ui_locale *,const struct ssx3_native_replay *,unsigned,const struct ssx3_game_result *);
/* D4E10 borrows existing participant state from the actual process+C0 owner. */
int ssx3_game_mode_restore_round(struct ssx3_game_mode_process *);
int ssx3_game_mode_round_phases(const struct ssx3_game_mode_process *,int32_t *next,int32_t *previous);
int ssx3_game_mode_transition_delta(const struct ssx3_game_mode_process *,int32_t *);
int ssx3_game_mode_transition_assignment(const struct ssx3_game_mode_process *,unsigned,int32_t *,int32_t *);
int ssx3_game_mode_select_challenge(struct ssx3_game_mode_process *,struct ssx3_game_services_owner *,const struct ssx3_character_process *,const struct ssx3_game_services_data *);
int ssx3_game_mode_challenge_count(const struct ssx3_game_mode_process *,uint16_t *);
int ssx3_game_mode_challenge_result(struct ssx3_game_mode_process *,struct ssx3_player_manager *,struct ssx3_game_services_owner *,struct ssx3_character_process *,const struct ssx3_game_services_data *,unsigned);
int ssx3_game_mode_select_event12(struct ssx3_game_mode_process *,struct ssx3_game_services_owner *,
 const struct ssx3_character_process *,const struct ssx3_game_services_data *);
int ssx3_game_mode_select_handler2(struct ssx3_game_mode_process *,struct ssx3_game_services_owner *,const struct ssx3_character_process *,const struct ssx3_game_services_data *);
#endif
