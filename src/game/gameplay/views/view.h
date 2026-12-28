#ifndef SSX3_NATIVE_GAME_VIEW_H
#define SSX3_NATIVE_GAME_VIEW_H
#include "gameplay/views/controller.h"
#include "scripts/runtime/script_observer.h"
#include "physics/world/world_patch_contact.h"

/* 5F210 owns both algorithms; its list holds borrowed nodes (5EA10).
 * No per-word guest image or configurable virtual-method substitutes. */
struct ssx3_game_view_manual_controller {
 struct ssx3_game_view_algorithm_list *algorithms;
 struct ssx3_game_view_algorithm *manual,*editor;
 struct ssx3_game_view *view;
 struct ssx3_native_ui_controller *input;
 struct ssx3_native_game_action_owner *actions;
};
/* F49F0's actual kind1 module has zero handlers (F4A60/F4A70). It is
 * nevertheless registered twice by68C10, including when no scope is active.
 * Classes 0, 1 and 2 have bounded native entry/frame/leave; class 3 remains guarded. */
struct ssx3_game_view_script_object {
 struct ssx3_native_script_observer_module module;
 struct ssx3_native_script_composite *composite; /* F49A0 non-owning parent. */
 struct ssx3_native_script_handler *handler;
 struct ssx3_game_view_algorithm *algorithm;
 struct ssx3_game_view *view;
 float weight;
 unsigned algorithm_linked,leave_phase;
 int native_error;
 float relative_matrix[16],rotation[3];
 int32_t view_index,selection;
 uint32_t mode;
};
struct ssx3_game_view_script_controller {
 struct ssx3_game_view_algorithm_list *algorithms;
 struct ssx3_game_view_script_object **objects;
 struct ssx3_game_view *view;
 struct ssx3_native_script_observer_registry *registry;
 struct ssx3_native_ui_controller *input;
 struct ssx3_native_game_action_owner *actions;
 uint8_t active;
};
/* Native GameCamera (5AED0), including its embedded60A90 algorithm and all
 * three real controllers. This is the outer identity used by14E6D0, not the
 * embedded Chase camera's address. Unnamed source cells retain source labels. */
struct ssx3_game_view {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_native_game_camera camera;
 struct ssx3_game_view_chase chase;
 struct ssx3_game_view_manual_controller *manual;
 struct ssx3_game_view_chase_controller *controller;
 struct ssx3_game_view_script_controller *script;
 int32_t selected_controller,view_index,field_440;
 float field_444,field_44c;
 struct ssx3_world_placement_hint placement_hint;
 float vector_450[4],vector_470[4];
 uint8_t flag_b4,flag_448,flag_449,flag_480,flag_481;
 unsigned constructed,frame_ready,avoidance_changed;
};
struct ssx3_native_gameplay_state;
/* Complete constructor/reset/destructor ownership, bounded to the default
 * 60A90 factory. Other selected algorithms fail explicitly, not as defaults.
 * Frame production is admitted separately; construction does not imply
 * active Script-camera or all Chase-class readiness. */
int ssx3_game_view_construct(struct ssx3_game_view *,struct ssx3_native_gameplay_state *,
 struct ssx3_native_script_observer_registry *,struct ssx3_native_game_action_owner *,unsigned view_index,float far_depth);
int ssx3_game_view_close(struct ssx3_game_view *);
int ssx3_game_view_script_bind(struct ssx3_game_view_script_object *,struct ssx3_native_script_handler *);
int ssx3_game_view_manual_select(struct ssx3_game_view *,int32_t selection,uint32_t tick);
int ssx3_game_view_reset_active(struct ssx3_game_view *,uint32_t,unsigned *);
/*5E8F0 on the actual selected controller: preserve its algorithm nodes,
 * invoke each Player reset, then the outer embedded camera and Splash. */
int ssx3_game_view_retarget(struct ssx3_game_view *,struct ssx3_player *,int reset,unsigned *);
int ssx3_game_view_chases_rider(const struct ssx3_game_view *,const struct ssx3_player *);
int ssx3_game_view_follows_other_rider(const struct ssx3_game_view *,const struct ssx3_player *);
int ssx3_game_view_reset_player(struct ssx3_game_view *,const struct ssx3_player *,uint32_t tick);
/*5B080's controller selection is distinct from Manual's algorithm selection. */
int ssx3_game_view_select_controller(struct ssx3_game_view *,int32_t selection);
int ssx3_game_view_update(struct ssx3_game_view *);
int ssx3_game_view_stream_update(struct ssx3_game_view *);
int ssx3_game_view_script_commit(struct ssx3_game_view *);
struct ssx3_native_view_matrix_stack;
/* Use the successful outer-camera frame with the actual native renderer. */
int ssx3_game_view_apply(struct ssx3_game_view *,struct ssx3_native_view_matrix_stack *);
/*5B7B0: modifies the embedded algorithm's actual target/eye state. */
int ssx3_game_view_avoid_collision(struct ssx3_game_view *);
/*5B3C0 requests actual camera shake; Replay modes1..9 preserve its suppression. */
int ssx3_game_view_request_shake(struct ssx3_game_view *,unsigned kind,float strength,float distance);
int ssx3_game_view_update_shake(struct ssx3_game_view *);
#endif
