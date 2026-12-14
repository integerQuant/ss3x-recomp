#ifndef SSX3_NATIVE_TRANSITION_MANAGER_H
#define SSX3_NATIVE_TRANSITION_MANAGER_H
#include "rendering/effects/game_effect_buckets.h"
#include "scripts/runtime/script_observer.h"
#include <stdint.h>
struct ssx3_renderer;struct ssx3_game_random;
struct ssx3_native_game_process_context;
enum ssx3_transition_shape_kind {SSX3_TRANSITION_BASE,SSX3_TRANSITION_SOLID,SSX3_TRANSITION_LINEAR,SSX3_TRANSITION_RADIAL};
struct ssx3_transition_shape {enum ssx3_transition_shape_kind kind;float color[4];union {struct {int32_t x,y;} linear;struct {float x,y;} radial;} position;};
struct ssx3_transition_shape_pool {
 struct ssx3_transition_shape shapes[4];uint8_t occupied[4];
 struct ssx3_transition_shape *exhausted_fallback; /*36ABC0 initially NULL. */
};
struct ssx3_transition_manager {
 struct ssx3_game_effect_node node;
 struct ssx3_native_script_observer_module script;
 struct ssx3_native_script_observer_registry *registry;
 struct ssx3_transition_shape_pool *pool;struct ssx3_renderer *renderer;
 struct ssx3_transition_manager **owner_slot;
 struct ssx3_transition_shape *first,*second;const float *progress_source;
 int32_t capture_selector,view_index,mode,capture_failure;uint32_t paused,release_frame;
 float elapsed,fade_in,hold,fade_out;
 /* F68D0/F6940 embedded transition observer state, not a borrowed scalar. */
 int32_t script_id,script_type,script_color,script_error;unsigned script_stop_pending;
 float script_fade_in,script_hold,script_fade_out,script_elapsed;
 uint8_t active,show_capture,capture_pending_draw,release_pending;
 uint8_t reset_phase,script_registered,script_bound,closing;
};
void ssx3_transition_shape_pool_initialize(struct ssx3_transition_shape_pool *);
/*14F540: failure after insertion retains the partial allocation in the stable
 * GameModule slot. No capture/update/draw readiness is implied. */
int ssx3_transition_manager_create(struct ssx3_transition_manager **,
 struct ssx3_game_effect_buckets *,struct ssx3_native_script_observer_registry *,
 struct ssx3_transition_shape_pool *,struct ssx3_renderer *,int32_t);
struct ssx3_transition_shape *ssx3_transition_shape_solid(struct ssx3_transition_shape_pool *,const float[4]);
struct ssx3_transition_shape *ssx3_transition_shape_linear(struct ssx3_transition_shape_pool *,const float[4],int32_t,int32_t);
struct ssx3_transition_shape *ssx3_transition_shape_radial(struct ssx3_transition_shape_pool *,const float[4],struct ssx3_game_random *);
int ssx3_transition_shape_release(struct ssx3_transition_shape_pool *,struct ssx3_transition_shape **);
int ssx3_transition_manager_start_plain(struct ssx3_transition_manager *,int32_t,
 struct ssx3_transition_shape *,struct ssx3_transition_shape *,float,float,float,const float *);
/* 14F9A0 with capture flag set; the manager owns the real image and backing. */
int ssx3_transition_manager_start_capture(struct ssx3_transition_manager *,int32_t,
 struct ssx3_transition_shape *,struct ssx3_transition_shape *,float,float,float,const float *);
int32_t ssx3_transition_manager_mode(const struct ssx3_transition_manager *);
int ssx3_transition_manager_reset(struct ssx3_transition_manager *);
/*14F630 deferred release only, not the complete update. */
int ssx3_transition_manager_retire_capture(struct ssx3_transition_manager *);
/* 14F630 consumes the persistent F6940/F6A70 observer elapsed for active
 * Script groups; its independent progress-pointer branch remains separate. */
int ssx3_transition_manager_update_plain(struct ssx3_transition_manager *,const struct ssx3_native_game_process_context *);
struct ssx3_native_gameplay_state;struct ssx3_command_banks;struct ssx3_native_view_matrix_stack;
/* 14F6E0 component draw: caller provides the live view and render owners. */
int ssx3_transition_manager_draw(struct ssx3_transition_manager *,const struct ssx3_native_gameplay_state *,
 struct ssx3_command_banks *,struct ssx3_native_view_matrix_stack *);
/* F6940/F6A70 component operations. Arguments are Source frame-domain
 * values; the real script caller owns/decodes them before this synchronous call. */
struct ssx3_transition_script_command {
 int32_t script_id,type,color;float current_frames,total_frames,fade_in_frames,fade_out_frames;
};
int ssx3_transition_script_select(struct ssx3_transition_manager *,const struct ssx3_transition_script_command *);
int ssx3_transition_script_advance(struct ssx3_transition_manager *,float elapsed_frames);
int ssx3_transition_script_stop(struct ssx3_transition_manager *);
int ssx3_transition_manager_close(struct ssx3_transition_manager **);
struct ssx3_native_script_scope;
struct ssx3_native_script_event_item;
/* F5480 after the real composite has admitted its quiet channel domain. */
int ssx3_transition_script_event(struct ssx3_transition_manager *,const struct ssx3_native_script_scope *,const struct ssx3_native_script_event_item *,float);
#endif
