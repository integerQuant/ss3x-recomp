#ifndef SSX3_NATIVE_GAME_START_SERVICES_H
#define SSX3_NATIVE_GAME_START_SERVICES_H
#include <stdint.h>
#include "audio/device/sound_device.h"
struct ssx3_native_game_start_services;
struct ssx3_native_execution_task;
struct ssx3_native_file_channel;
struct ssx3_native_game_process_input;
struct ssx3_native_game_process_input_result;
struct ssx3_native_first_state_process;
struct ssx3_animation_runtime;
struct ssx3_native_sound_process;
struct ssx3_world_audio_process;
struct ssx3_process_exit_callbacks;
struct ssx3_game_random;
struct ssx3_native_sound_start_bindings {
 struct ssx3_native_sound_process *process;
 struct ssx3_process_exit_callbacks *exit_callbacks;
 struct ssx3_game_random *random;
 const ssx3_native_output_settings *output;
 struct ssx3_world_audio_process *world_audio;
};
struct ssx3_game_services_owner;
struct ssx3_native_sound_context;
struct ssx3_native_script_runtime;
struct ssx3_native_script_archive_slots;
struct ssx3_animation_assets;
struct ssx3_script_sound_resources;
/* The actual process owns the input, file, animation and sound actors through
 * the worker operation and all script/archive cleanup. */
int ssx3_native_game_start_services_create(struct ssx3_native_game_start_services **,
 struct ssx3_native_game_process_input *,struct ssx3_native_first_state_process *,struct ssx3_native_file_channel *,const int *live_priority,
 struct ssx3_animation_runtime *,const struct ssx3_native_sound_start_bindings *,struct ssx3_game_services_owner *,int *native_error);
/* Actual E1F10 and E1E70 callers share the same process owners. These can
 * execute on Source or on its admitted worker through the real Source join. */
int ssx3_native_process_renderer_settings(struct ssx3_native_first_state_process *,int *native_error);
int ssx3_native_process_locale_settings(struct ssx3_native_first_state_process *,int *native_error);
int ssx3_native_game_start_services_load(struct ssx3_native_game_start_services *,struct ssx3_native_execution_task *,int *native_error);
/* E2170..E22A7 and F75A0: complete owned Script/archive suboperation,
 * shared by GameStart and bounded component callers. */
int ssx3_native_game_start_services_open_script(struct ssx3_native_game_start_services *,int *native_error);
/* E2504: construct the actual shared world-audio definition owner. */
int ssx3_native_game_start_services_open_world_audio(struct ssx3_native_game_start_services *,int *native_error);
/* Actual process-owned actors, available after F87E0/F75A0 construction. */
struct ssx3_native_script_runtime *ssx3_native_game_start_script(struct ssx3_native_game_start_services *);
struct ssx3_native_script_archive_slots *ssx3_native_game_start_script_archives(struct ssx3_native_game_start_services *);
struct ssx3_animation_assets *ssx3_native_game_start_animations(struct ssx3_native_game_start_services *);
struct ssx3_script_sound_resources *ssx3_native_game_start_sounds(struct ssx3_native_game_start_services *);
int32_t *ssx3_native_game_start_source_key(struct ssx3_native_game_start_services *);
struct ssx3_game_services_owner *ssx3_native_game_start_factory(struct ssx3_native_game_start_services *);
const struct ssx3_native_game_process_input_result *ssx3_native_game_start_input_result(const struct ssx3_native_game_start_services *);
/* Source lifetime admission for a GameModule and its exact task. */
int ssx3_native_game_start_module_acquire(struct ssx3_native_game_start_services *,struct ssx3_native_sound_process **,struct ssx3_native_sound_context **);
int ssx3_native_game_start_module_release(struct ssx3_native_game_start_services *);
/* Actual E2018/F7680 and E2027/F8950 script destruction. Source has joined
 * the loading worker and all script/archive consumers. Replay and fonts are
 * retired by the outer process before this call; renderer and mounted data
 * providers remain alive until their original later destruction points. */
struct ssx3_sound_cancel_outcome;
int ssx3_native_game_start_services_close_script_continue(struct ssx3_native_game_start_services *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_game_start_services_close_script(struct ssx3_native_game_start_services *,int *native_error);
/* E2054..E20B9, after renderer destruction. These retain remaining providers
 * on native failure; already-consumed handles are never unmounted twice. */
int ssx3_native_game_start_services_close_data(struct ssx3_native_game_start_services *,int *native_error);
/* E20C6..E2117, after actual process audio shutdown. */
int ssx3_native_game_start_services_close_audio_archives(struct ssx3_native_game_start_services *,int *native_error);
int ssx3_native_game_start_services_retirement_error(const struct ssx3_native_game_start_services *);
/* Retire only this aggregate after all three real phases above completed.
 * No replay, renderer, animation-runtime or audio shutdown is implicit here.
 * Locale remains a separate process owner. */
int ssx3_native_game_start_services_close(struct ssx3_native_game_start_services **,int *native_error);
#endif
