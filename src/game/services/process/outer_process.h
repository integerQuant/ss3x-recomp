#ifndef SSX3_NATIVE_OUTER_PROCESS_H
#define SSX3_NATIVE_OUTER_PROCESS_H
#include "platform/common/directory.h"
#include "services/startup/startup_states.h"
#include "rendering/textures/map_textures.h"
#include "player/animation/runtime.h"
#include "audio/process/sound_process.h"
#include "services/game/game_start_services.h"
#include "audio/world/triggers.h"
#include "scene/lighting/palette_file.h"
#include "media/save_signing.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_game_process_context;
struct ssx3_native_game_process_input;
struct ssx3_native_process_startup;
struct ssx3_native_first_state_process;
struct ssx3_renderer_process;
struct ssx3_native_system_preferences_owner;
struct ssx3_game_services_owner;
struct ssx3_game_configuration;
struct ssx3_game_services_data;
struct ssx3_game_score_defaults;
struct ssx3_native_file_channel;
struct ssx3_render_world;
struct ssx3_graphics;
struct ssx3_animation_runtime;
struct ssx3_script_sound_effects;
struct ssx3_native_game_start_services;
struct ssx3_native_game_state;
typedef struct ssx3_startup_native_graphics_producer ssx3_startup_native_graphics_producer;
/* Borrowed real process resources; all retain their actual owners until
 * startup states, rendering, callbacks, and shutdown have joined. */
struct ssx3_native_outer_inputs {
 struct ssx3_native_game_process_context *process;
 struct ssx3_native_first_state_process *frontend;
 struct ssx3_native_game_process_input *engine;
 struct ssx3_native_process_startup *startup;
 struct ssx3_renderer_process *renderer;
 struct ssx3_native_system_preferences_owner *preferences;
 struct ssx3_native_file_channel *files;
 ssx3_host_directory save_dir_fd;
 /* NULL/0 is an unavailable signing capability, not a zero key. */
 const uint8_t *save_signature_key;size_t save_signature_key_bytes;
 const uint8_t *save_platform_key;size_t save_platform_key_bytes;
 const int32_t *priority;
 struct ssx3_game_configuration *configuration;
 struct ssx3_game_services_data *services_data;
 const struct ssx3_game_score_defaults *score_defaults;
 struct ssx3_render_world *world;
 struct ssx3_graphics *graphics;
 ssx3_startup_native_graphics_producer *graphics_producer;
 struct ssx3_process_exit_callbacks *sound_exit_callbacks;
 struct ssx3_game_random *sound_random;
 const ssx3_native_output_settings *sound_output;
 const void *executable;size_t executable_bytes;
 float (*view_backing)[16];size_t view_capacity;
 const uint8_t *gamma;size_t geometry_slots;
 uint32_t focus,refresh,duration;
 int32_t argc;const char *const *argv;
};
struct ssx3_native_outer_process {
 struct ssx3_native_outer_inputs in;
 struct ssx3_native_save_signing_key signing;
 const uint8_t *previous_save_key;size_t previous_save_key_bytes;
 unsigned signing_published;
 struct ssx3_animation_runtime animation;
 struct ssx3_native_sound_process sound;
 struct ssx3_world_audio_process world_audio;
 /* Process-global irradiance palette; FE/gameplay load and unload its backing. */
 struct ssx3_scene_light_palette_file light_palette;
 struct ssx3_process_callbacks *callbacks;
 struct ssx3_native_game_loop *frontend_loop_before_bind;
 struct ssx3_native_sound_start_bindings sound_binding;
 struct ssx3_game_services_owner *services;
 struct ssx3_native_game_start_services *start_services;
 struct ssx3_native_startup_state_context state_context;
 struct ssx3_native_game_state *prestart;
 struct ssx3_map_texture_catalog map_catalog;
 int system_allocation_error;
 unsigned attempted,complete,context_bound,context_published,renderer_retirement_step,close_step,closed,music_retired;
 int retirement_error,retirement_operation_error;
};
/* Fresh zero-initialized storage, once per actual outer-process lifetime.
 * Reuse requires final base/native-owner disposal before reinitialization;
 * close below completes E1FB0, not that later storage disposal.
 * Actual E1BA0 constructor path, on Source. Error retains all real partial
 * owners for their actual teardown; this function does not run the game loop.
 * Animation and sound use passive process-owned native storage; their actual
 * game publications occur at the worker source callpoints. */
int ssx3_native_outer_process_construct(struct ssx3_native_outer_process *,const struct ssx3_native_outer_inputs *);
/* E1FB0..E20B9, on Source after real states, actions, script/archive readers
 * and loading tasks have joined. Retire bindings/fonts/replay/script, then
 * renderer, then the mounted script/character providers in original order.
 * Native failures retain the actual next operation and surviving owners.
 * Audio, game services, modes, map, system and process publication remain
 * live for the rest of E1FB0; this is not full process destruction. */
int ssx3_native_outer_renderer_close(struct ssx3_native_first_state_process *,struct ssx3_renderer_process *);
int ssx3_native_outer_process_retire_renderer(struct ssx3_native_outer_process *);
/* Actual E1FB0 body through E215D process unpublication. Real states and
 * workers must be joined; native failures retain the remaining owner/step.
 * Engine/base destruction and final native storage disposal are separate
 * later process operations. This does not admit an unfinished sound owner. */
int ssx3_native_outer_process_close(struct ssx3_native_outer_process *);
#endif
