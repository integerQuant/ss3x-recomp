#ifndef SSX3_NATIVE_GAME_SERVICES_H
#define SSX3_NATIVE_GAME_SERVICES_H
#include <stddef.h>
#include <stdint.h>
#include "services/game/game_score_defaults.h"
struct ssx3_game_services_owner;
struct ssx3_replay_frame;
struct ssx3_wscript_process;
int ssx3_game_services_wscript_replay_write(struct ssx3_game_services_owner *,struct ssx3_wscript_process *,struct ssx3_replay_frame *);
int ssx3_game_services_wscript_replay_restore(struct ssx3_game_services_owner *,struct ssx3_wscript_process *,struct ssx3_replay_frame *);
int ssx3_game_services_replay_scan(struct ssx3_game_services_owner *,struct ssx3_replay_frame *);
int ssx3_game_services_replay_process_write(struct ssx3_game_services_owner *,struct ssx3_replay_frame *);
int ssx3_game_services_replay_process_restore(struct ssx3_game_services_owner *,struct ssx3_replay_frame *);
int ssx3_game_services_replay_write(struct ssx3_game_services_owner *,struct ssx3_replay_frame *);
int ssx3_game_services_replay_restore(struct ssx3_game_services_owner *,struct ssx3_replay_frame *);
struct ssx3_character_settings;
struct ssx3_native_gameplay_state;
struct ssx3_frontend_rules;
struct ssx3_frontend_map_catalog;
struct ssx3_map_texture_catalog;
struct ssx3_course_descriptor;
struct ssx3_game_mode_process;
struct ssx3_native_game_process_context;
struct ssx3_native_execution_manager;
struct ssx3_native_file_channel;
struct ssx3_native_file_result;
struct ssx3_game_configuration;
struct ssx3_game_services_data;
struct ssx3_character_option;
struct ssx3_character_process;
struct ssx3_game_score_defaults;
struct ssx3_ui_locale;
struct ssx3_native_sound_context;
/*Actual52390 kind13 allocation:52EC0 and54490 produce these words.
 *The constructor does not initialize them. */
struct ssx3_mode_award_words {uint32_t amount;int32_t medal;unsigned initialized;};
/*Synchronous Source borrows after the caller's actual kind access. These
 *perform no additional provider operation; finish using them before owner
 *retirement. They are the live saved table and actualkind13 allocation. */
/* Source-only alias of already acquired kind1/character state. No extra
 * provider/lazy operation or copy is performed. */
/* 55830: actual event high-score table, rank zero. */
int ssx3_game_services_hud_top_score(struct ssx3_game_services_owner *,int32_t *);
int ssx3_game_services_hud_selection_value(struct ssx3_game_services_owner *,unsigned,int32_t *);
int ssx3_game_services_hud_player_name(struct ssx3_game_services_owner *,unsigned,char [4]);
int ssx3_game_services_hud_event_status(struct ssx3_game_services_owner *,int32_t,int32_t *,int *);
int ssx3_game_services_hud_collectible_count(struct ssx3_game_services_owner *,unsigned,unsigned,int32_t *);
int ssx3_game_services_player_state_borrow(struct ssx3_game_services_owner *,struct ssx3_character_process **,struct ssx3_game_services_data **);
int ssx3_game_services_collectible_record(struct ssx3_game_services_owner *,int32_t identifier,unsigned bit);
/* Same already-loaded borrow, synchronously marshaled to Source when needed. */
int ssx3_game_services_player_state_borrow_marshaled(struct ssx3_game_services_owner *,struct ssx3_character_process **,struct ssx3_game_services_data **);
/*51D20/51D80 before the separate kind1 virtual-zero commit. */
int ssx3_game_services_transition_selection(struct ssx3_game_services_owner *,unsigned,int32_t character,int32_t variant);
int ssx3_game_services_scores_borrow(struct ssx3_game_services_owner *,struct ssx3_game_score_entry (**out)[5]);
int ssx3_game_services_scores_borrow_marshaled(struct ssx3_game_services_owner *,struct ssx3_game_score_entry (**out)[5]);
int ssx3_game_services_award_words_borrow(struct ssx3_game_services_owner *,struct ssx3_mode_award_words **out);
int ssx3_game_services_award_words_borrow_marshaled(struct ssx3_game_services_owner *,struct ssx3_mode_award_words **out);
/* 8E210 runs on Source and mutates the real profile, rewards and equipment
 * owners. A recognized code is separate from an actual native failure. */
int ssx3_game_services_apply_cheat(struct ssx3_game_services_owner *,
 const struct ssx3_native_sound_context *,const char *,int *recognized,int *native_error);
/* These are genuine process owners, retained through all service borrowers.
 * The immutable decoded score defaults also outlive this owner.
 * Creation establishes ownership only. The first getter performs the game's
 * shared lazy construction, including the catalog and character files. */
int ssx3_game_services_create(struct ssx3_game_services_owner **,
 struct ssx3_native_file_channel *,const int *live_priority,struct ssx3_native_game_process_context *,
 struct ssx3_game_configuration *,struct ssx3_game_services_data *,
 const struct ssx3_game_score_defaults *,const struct ssx3_map_texture_catalog *,int *native_error);
/* Bind the actual live process manager slot before a worker borrows this
 * owner. Lazy construction and getters run on Source; worker calls transfer
 * actual operations there, so real Source file completion remains runnable.
 * The slot storage survives renderer/services cleanup and is cleared when
 * its joined manager retires. */
/* Returns errno, zero on success. */
int ssx3_game_services_bind_execution(struct ssx3_game_services_owner *,struct ssx3_native_execution_manager **);
/* Nonzero success. A Source getter may publish its real borrowed *out before
 * a later rendezvous failure; retain that actual result and partial owners.
 * native_error reports the actual errno-style failure. Pointer results remain
 * genuine owner borrows; combined reads of mutable configuration run on Source.
 * The process actor serializes
 * construction and provider selection, just as its game callers do. */
int ssx3_game_services_course_count(struct ssx3_game_services_owner *,int32_t,int32_t *);
int ssx3_game_services_course_descriptor(struct ssx3_game_services_owner *,int32_t,struct ssx3_course_descriptor *);
int ssx3_game_services_kind10_set_flag8(struct ssx3_game_services_owner *,int32_t);
int ssx3_game_services_kind10_get_flag8(struct ssx3_game_services_owner *,int32_t *);
/* 4BD20: perform the actual shared lazy construction without selecting or
 * fetching a service kind. Later typed getters still perform their actual
 * provider operation at their original call points. */
int ssx3_game_services_ensure(struct ssx3_game_services_owner *,int *native_error);
/* 4BBD0: switch the live provider and apply its real service write flags. */
int ssx3_game_services_select_provider(struct ssx3_game_services_owner *,unsigned index,int *native_error);
int ssx3_game_services_configuration(struct ssx3_game_services_owner *,
 struct ssx3_game_configuration **out,int *native_error);
int ssx3_game_services_characters(struct ssx3_game_services_owner *,
 struct ssx3_character_process **out,int *native_error);
/* Actual kind-0 service acquisition/presence used by10C950. The shared lazy
 * constructor and current real provider run on Source before this result. */
/* Source-thread kind getter: operation failure is distinct from an absent
 * returned service. Callers that discard4BB70 must not require presence. */
int ssx3_game_services_message_center_set_open(struct ssx3_game_services_owner *,int);
int ssx3_game_services_message_center_constructor(struct ssx3_game_services_owner *,struct ssx3_native_game_process_context *,int32_t *);
int ssx3_game_services_overlay_request(struct ssx3_game_services_owner *,struct ssx3_native_game_process_context *);
int ssx3_game_services_kind_access(struct ssx3_game_services_owner *,unsigned kind,int *present);
/* 4BB70 alone: access the already-constructed current provider, without 4BD20. */
int ssx3_game_services_kind_existing(struct ssx3_game_services_owner *,unsigned kind,int *present);
/* CCD6F..CCD7D: actual kind5 getter followed by the live33937C byte.
 * The byte is save_status, independent of whether54B40 allocated its buffer. */
int ssx3_game_services_gameplay_playback(struct ssx3_game_services_owner *,uint8_t *);
int ssx3_game_services_kind0_present(struct ssx3_game_services_owner *,int *present,int *native_error);
struct ssx3_player;
int ssx3_game_services_finish_result(struct ssx3_game_services_owner *,struct ssx3_player *);
struct ssx3_rider_award_services;
/* Source-only synchronous award operation. These are borrowed real provider,
 * authoritative selection and current snapshot owners; no state is copied. */
int ssx3_game_services_rider_award_profiles(struct ssx3_game_services_owner *,struct ssx3_rider_award_services *);
int ssx3_game_services_rider_award_profiles_marshaled(struct ssx3_game_services_owner *,struct ssx3_rider_award_services *);
int ssx3_game_services_finish_all_perfect(struct ssx3_game_services_owner *,const struct ssx3_frontend_map_catalog *,struct ssx3_character_process *,int32_t,int32_t,int *);
int ssx3_game_services_finish_completion(struct ssx3_game_services_owner *,const struct ssx3_frontend_map_catalog *,struct ssx3_character_process *,int32_t,int32_t,unsigned,unsigned,int *);
int ssx3_game_services_finish_notice_profile(struct ssx3_game_services_owner *,struct ssx3_character_settings **);
int ssx3_game_services_finish_world_notices(struct ssx3_rider_award_services *,int32_t);
/*4BD20(kind)/4BB70 at actual award call sites. Returns errno. */
int ssx3_game_services_rider_award_access(struct ssx3_game_services_owner *,unsigned kind);
int ssx3_game_services_award_initialize(struct ssx3_game_services_owner *,struct ssx3_native_game_process_context *);
int ssx3_game_services_award_equipment(struct ssx3_game_services_owner *,uint16_t,const char **,int *);
/* 4BD20(11)/4BB70 then 4DFE0, using the actual Player selection. */
struct ssx3_player;
int ssx3_game_services_hud_progress(struct ssx3_game_services_owner *,const struct ssx3_player *,int32_t *);
/* 51C20: Source-only borrowed selection snapshot name, with its actual
 * localized fallback mutation when the snapshot name is empty. */
/* Kind0 virtual0/4FBD0: restore the actual 19-word selection snapshot. */
int ssx3_game_services_restore_active_selection_snapshot(struct ssx3_game_services_owner *,int *native_error);
int ssx3_game_services_default_profile_name(struct ssx3_game_services_owner *,struct ssx3_ui_locale *,unsigned,char *,size_t,int *);
int ssx3_game_services_profile_name(struct ssx3_game_services_owner *,struct ssx3_ui_locale *,unsigned,const char **,int *native_error);
int ssx3_game_services_capture_current_selection(struct ssx3_game_services_owner *,int *native_error);
int ssx3_game_services_current_character(struct ssx3_game_services_owner *,unsigned,int32_t *,int *native_error);
/* CCA87 kind-9 / 4CE60; marshals the synchronous operation to Source. */
int ssx3_game_services_prepare_game_equipment(struct ssx3_game_services_owner *,int *native_error);
/* 51040/51020 and the actual kind-1 virtual-zero commit. */
int ssx3_game_services_character_variant(struct ssx3_game_services_owner *,unsigned,int32_t *,int *native_error);
int ssx3_game_services_character_variant_commit(struct ssx3_game_services_owner *,unsigned,int32_t,int *native_error);
/* 51A70 resolves the live active player mapping and its selected profile value. */
/* 4AB70: a real no-match returns slot−1; it is separate from native failure. */
int ssx3_game_services_player_selection_slot(struct ssx3_game_services_owner *,unsigned player,int32_t *slot,int *native_error);
int ssx3_game_services_equipment_filter_value(struct ssx3_game_services_owner *,unsigned player,uint32_t *value,int *native_error);
/* Actual 52A10/30/60 and 52AF0/B20/B50 profile song data. */
struct ssx3_game_song_profile {int32_t mode,credit;uint64_t unlocked,enabled;};
int ssx3_game_services_song_profile(struct ssx3_game_services_owner *,unsigned,unsigned,struct ssx3_game_song_profile *,int *);
int ssx3_game_services_song_profile_mode(struct ssx3_game_services_owner *,unsigned,unsigned,int32_t,int *);
int ssx3_game_services_song_profile_enabled(struct ssx3_game_services_owner *,unsigned,unsigned,uint64_t,int *);
int ssx3_game_services_song_profile_unlocked(struct ssx3_game_services_owner *,unsigned,unsigned,uint64_t,int *);
int ssx3_game_services_song_purchase(struct ssx3_game_services_owner *,unsigned,unsigned,unsigned,int,int32_t *,int *);
int ssx3_game_services_selection_rumble(struct ssx3_game_services_owner *,unsigned selection,int *rumble,int *native_error);
int ssx3_game_services_controller_options_get(struct ssx3_game_services_owner *,unsigned,int *,int32_t *,int *);
int ssx3_game_services_controller_options_set(struct ssx3_game_services_owner *,unsigned,int is_scheme,int32_t,int *);
int ssx3_game_services_controller_options_reset(struct ssx3_game_services_owner *,int *);
int ssx3_game_services_commit_current_selection(struct ssx3_game_services_owner *,int *);
int ssx3_game_services_rider_name(struct ssx3_game_services_owner *,unsigned,const char *,int *native_error);
int ssx3_game_services_current_values(struct ssx3_game_services_owner *,unsigned,unsigned,int32_t out[7],int *native_error);
int ssx3_game_services_character_choice(struct ssx3_game_services_owner *,unsigned,int32_t,int32_t,int32_t,int *native_error);
int ssx3_game_services_character_controller(struct ssx3_game_services_owner *,unsigned,int32_t,int *native_error);
/* 50FC0 reads the direct current-selection cell, independent of active mapping. */
int ssx3_game_services_selection_controller(struct ssx3_game_services_owner *,unsigned,int32_t *,int *native_error);
int ssx3_game_services_active_controller(struct ssx3_game_services_owner *,unsigned,int32_t *,int *native_error);
/* 54C00/54D90 real save-record application on Source. A verified record can
 * be declined by its game CRC without a native error. After an accepted
 * settings record the caller must perform E1E70 then E1F10. */
int ssx3_game_services_restore_settings(struct ssx3_game_services_owner *,
 const void *bytes,size_t length,int *accepted,int *native_error);
int ssx3_game_services_restore_profile(struct ssx3_game_services_owner *,
 unsigned profile,const void *bytes,size_t length,int *accepted,int *native_error);
int ssx3_game_services_restore_state(struct ssx3_game_services_owner *,
 struct ssx3_frontend_rules *,const void *bytes,size_t length,int *accepted,int *native_error);
int ssx3_game_services_state_buffer_open(struct ssx3_game_services_owner *,size_t,uint8_t **,int *native_error);
int ssx3_game_services_state_buffer_decline(struct ssx3_game_services_owner *,int *native_error);
int ssx3_game_services_state_buffer_release(struct ssx3_game_services_owner *,int discard,int *native_error);
/* 76320/54B90 and conditional 54BB0, after the real save loan retires. */
int ssx3_game_services_save_context_close(struct ssx3_game_services_owner *,int discard_replay,int *native_error);
/* The returned serialized bytes belong to the service snapshot and survive
 * until the next actual encode or service cleanup. Admit the device write
 * before replacing that snapshot. */
int ssx3_game_services_encode_settings(struct ssx3_game_services_owner *,const void **,size_t *,int *native_error);
int ssx3_game_services_encode_profile(struct ssx3_game_services_owner *,unsigned profile,const void **,size_t *,int *native_error);
/*80160's 4BBA0→4B170/4C440 operation on an already-created library.
 * Actual localized name, ten settings/equipment owners and snapshots change
 * in original order; the locale borrow survives this synchronous operation. */
int ssx3_game_services_reset_profile(struct ssx3_game_services_owner *,
 struct ssx3_ui_locale *,unsigned profile,int *native_error);
/*90C80 New Game confirmation: authored selection reset, then profile reset. */
int ssx3_game_services_new_profile(struct ssx3_game_services_owner *,struct ssx3_ui_locale *,unsigned,int *);
/* Actual kind-0 mutations, serialized on the same Source service actor.
 * game_result receives the original boolean; native_error is independent. */
int ssx3_game_services_mode_session(struct ssx3_game_services_owner *,int32_t value,int *native_error);
int ssx3_game_services_mode_category(struct ssx3_game_services_owner *,int32_t value,int *game_result,int *native_error);
int ssx3_game_services_mode_variant(struct ssx3_game_services_owner *,int32_t value,int *game_result,int *native_error);
int ssx3_game_services_mode_event(struct ssx3_game_services_owner *,int32_t value,int *game_result,int *native_error);
/* E2521..E253A: perform the real kind-0 lazy provider access, then copy
 * the title-owned track override. Text remains borrowed through the actual
 * Source rendezvous; no state selection is performed. */
int ssx3_game_services_override_track(struct ssx3_game_services_owner *,const char *,int *native_error);
const struct ssx3_native_file_result *ssx3_game_services_file_failure(
 const struct ssx3_game_services_owner *);
/* Close after the actual process actor, callback dispatch and service borrowers
 * have joined. A failed real file close retains the complete owner for retry. */
int ssx3_game_services_close(struct ssx3_game_services_owner **,int *native_error);
/* Native view of the original trick catalog and the live kind-6 snapshot. */
struct ssx3_game_uber_choice { uint16_t animation,alternate,name,cost; };
/* 4C630/4C6F0..4C790 share these authored 15 group rows. */
struct ssx3_game_trick_group {
 uint16_t field[6];uint32_t count;const struct ssx3_game_uber_choice *choices;
};
const struct ssx3_game_trick_group *ssx3_game_services_trick_group(unsigned group);

int ssx3_game_services_uber_options(struct ssx3_game_services_owner *,unsigned player,unsigned group,
 const struct ssx3_game_uber_choice **choices,unsigned *count,struct ssx3_character_option **option,int *native_error);
const char *ssx3_game_services_uber_name(unsigned name);
int ssx3_game_services_uber_commit(struct ssx3_game_services_owner *,int *native_error);
int ssx3_game_services_uber_purchase(struct ssx3_game_services_owner *,unsigned player,unsigned character,
 unsigned group,unsigned choice,uint16_t price,int32_t *remaining,int *native_error);
int ssx3_game_services_peak_available(struct ssx3_game_services_owner *,unsigned profile,unsigned character,int32_t peak,int *available,int *native_error);
int ssx3_game_services_mode_course(struct ssx3_game_services_owner *,int32_t value,int *native_error);
int ssx3_game_services_map_highscore(struct ssx3_game_services_owner *,
 struct ssx3_character_settings *raw,int32_t event,int32_t variant,int32_t *score,int *native_error);
int ssx3_game_services_map_peak_inputs(struct ssx3_game_services_owner *,
 struct ssx3_character_process **characters,unsigned *character,
 struct ssx3_native_gameplay_state **gameplay,int *native_error);
int ssx3_game_services_map_group_inputs(struct ssx3_game_services_owner *,struct ssx3_character_process **,
 unsigned *,struct ssx3_native_gameplay_state **,int *native_error);
int ssx3_game_services_map_group_access(struct ssx3_game_services_owner *,int *native_error);
int ssx3_game_services_map_image_access(struct ssx3_game_services_owner *,int *native_error);
int ssx3_game_services_map_notice_access(struct ssx3_game_services_owner *,int *native_error);
int ssx3_game_services_map_profile(struct ssx3_game_services_owner *,struct ssx3_character_settings **out,struct ssx3_character_settings **scores,int *native_error);
int ssx3_game_services_map_location_inputs(struct ssx3_game_services_owner *,struct ssx3_character_settings **out,struct ssx3_character_settings **scores,int *native_error);
int ssx3_game_services_mode_current_event(struct ssx3_game_services_owner *,int8_t *event,int *native_error);
int ssx3_game_services_player_peak_available(struct ssx3_game_services_owner *,unsigned player,int32_t peak,int *available,int *native_error);
/* Lodge B4FA0/B53B0: raw-player-zero values and the real per-point profile
 * mutation plus kind-3 snapshot refresh. Runs on the existing Source owner. */
struct ssx3_lodge_attributes;
int ssx3_game_services_lodge_attributes_open(struct ssx3_game_services_owner *,struct ssx3_lodge_attributes *,int *);
int ssx3_game_services_lodge_attributes_commit(struct ssx3_game_services_owner *,struct ssx3_lodge_attributes *,int *);
int ssx3_game_services_encode_state(struct ssx3_game_services_owner *,const struct ssx3_frontend_rules *,const void **,size_t *,int *);
/* B4160 borrows distinct mapped-flag and raw-player-zero score profiles. */
int ssx3_game_services_lodge_stats_inputs(struct ssx3_game_services_owner *,struct ssx3_character_settings **,struct ssx3_character_settings **,struct ssx3_character_settings **,int *);
/* Direct 51A70(slot), without the separate 4AB70 player search. */
int ssx3_game_services_selection_filter_value(struct ssx3_game_services_owner *,unsigned,uint32_t *,int *);

/* Peak-room 51000/53620: actual kind owners and the requested raw player. */
int ssx3_game_services_peak_room_inputs(struct ssx3_game_services_owner *,unsigned,
 struct ssx3_character_process **,unsigned *,struct ssx3_native_gameplay_state **,int *);

int ssx3_game_services_mountain_rider_level(struct ssx3_game_services_owner *,unsigned,int32_t *,int *);

/* 70450 actual two-cell selection before its playlist and commit calls. */
int ssx3_game_services_debug_menu_selection(struct ssx3_game_services_owner *,int32_t *,int *native_error);
/* 4BD20 process-owned word: callers establish it before any read. */
int ssx3_game_services_bind_shared_word(struct ssx3_game_services_owner *,uint32_t **,int *native_error);
int ssx3_game_services_profile_enabled(struct ssx3_game_services_owner *,unsigned selection,uint8_t *,int *native_error);
/* 51540 writes only the selected live profile byte; unlike the debug row,
 * this operation does not change bit14 or commit the kind1 snapshot. */
int ssx3_game_services_profile_set_enabled(struct ssx3_game_services_owner *,unsigned selection,uint8_t,int *native_error);
int ssx3_game_services_debug_profile_enabled(struct ssx3_game_services_owner *,int write,int *enabled,int *native_error);
int ssx3_game_services_debug_character(struct ssx3_game_services_owner *,int32_t character,int *native_error);
int ssx3_game_services_debug_control_map(struct ssx3_game_services_owner *,int write,int32_t *value,int *native_error);
int ssx3_game_services_state10_visit(struct ssx3_game_services_owner *,int32_t course_id);
int ssx3_game_services_state_buffer_delivered(struct ssx3_game_services_owner *,size_t);
int ssx3_game_services_state_buffer_view(struct ssx3_game_services_owner *,const void *,const void **,size_t *);
int ssx3_game_services_replay_file_release(struct ssx3_game_services_owner *,const void *);
#endif
