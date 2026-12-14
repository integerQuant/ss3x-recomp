#ifndef SSX3_NATIVE_PLAYER_OWNER_H
#define SSX3_NATIVE_PLAYER_OWNER_H
#include "scene/mesh/owner.h"
#include "services/process/runtime_cancel.h"
#include "physics/contacts/collision.h"
#include "physics/contacts/impact.h"
#include "player/state/channels.h"
#include "player/effects/attached_effects.h"
#include "physics/routes/track_data.h"
#include "player/loading/scene_load.h"
#include "physics/control/load_prefix.h"
#include "physics/contacts/nearby_query.h"
#include "player/physics/physics.h"
#include "player/state/intersect_hint.h"
#include "player/state/reset.h"
#include <stdint.h>
/* Player-owned native fields used by the reconstructed track and collision
 * methods. Construction/load/publication remain unadmitted until the actual
 * Physics and effect subowners have been connected. */
struct ssx3_native_ui_controller;
struct ssx3_player_contact_physics;
struct ssx3_player_focus_box;
struct ssx3_player_focus_list;
struct ssx3_player_reset_route;
struct ssx3_rider_metrics;
struct ssx3_player;
struct ssx3_replay_input_record;
struct ssx3_player_lifetime;
struct ssx3_player_reset_services;
struct ssx3_player_manager;
struct ssx3_native_speech_entity;
struct ssx3_player_track_path;
struct ssx3_player_animation_sound_operation;
struct ssx3_native_gameplay_state;
/* Concrete Human/AI owners install their real typed operations at their
 * original constructor point; absent classes cannot admit Player reset. */
struct ssx3_player_class {
 int (*apply_impulse)(struct ssx3_player *,const struct ssx3_player_reset_services *,const float [4]); /* virtual +0C, Human 23DA0. */
 uint8_t (*track_class)(const struct ssx3_player *); /* +20, Human 118D0. */
 int (*track_cost)(const struct ssx3_player *,const struct ssx3_player_track_path *,const struct ssx3_player_reset_services *,float *); /* +4C, Human 11750. */
 void (*reset_after_placement)(struct ssx3_player *);
 int (*read_input)(struct ssx3_player *,struct ssx3_replay_input_record *);
 void (*observe_maximum)(struct ssx3_player *,float); /*Human virtual+40. */
 void (*set_measurement)(struct ssx3_player *,float); /*Human virtual+44. */
 int (*update_vibration)(struct ssx3_player *,struct ssx3_native_gameplay_state *);
};
/* Player+90 six live proximity records. Their actual sensing and collision
 *producers write these same values; no synthetic nearby-player discovery. */
struct ssx3_player_proximity {
 float distance,heading;
 uint32_t value_9c,collision_tick,value_a4,reaction_tick;
 uint8_t active,other_human,contact;
};
struct ssx3_player {
 struct ssx3_player_lifetime *lifecycle;
 struct ssx3_player_manager *manager_owner;
 struct ssx3_native_speech_entity *speech_entity;
 struct ssx3_player_animation_sound_operation *rider_sound;
 const struct ssx3_player_class *player_class;
 struct ssx3_player_motion motion;
 struct ssx3_player_impact_publication impact_publication; /*9A0/A20; contact.object is9F0. */
 struct ssx3_player_track_state track;
 struct ssx3_player_shadow shadow;
 struct ssx3_player_scene_load scene_load;
 struct ssx3_player_load_prefix load_prefix;
 struct ssx3_player_nearby_query nearby;
 struct ssx3_player_proximity proximity[6];
 struct ssx3_menu_scene_lifetime *scene_lifetime;
 struct ssx3_player_physics physics;
 struct ssx3_player_reset_state reset;
 unsigned camera_borrowers; /* A live target must retire before Player mutation/free. */
 struct ssx3_player_attached_effects attached_effects;
 struct ssx3_player_bolt_on bolt_on;
 unsigned resources_started;
 int resource_retirement_error,load_error;unsigned load_error_is_cleanup;
 struct ssx3_runtime_cancel resource_cancel;
 int32_t load_state; /* Source Player+848, distinct from resource adoption. */
 uint8_t source_flag_84c; /*24320 constructor;13110/13190 clear it. */
 int32_t source_frame_850; /* actual renderer-frame deadline, initially -1. */
 struct ssx3_player_contact_physics *contact_physics;
 struct ssx3_player_focus_box *focus_box;
 struct ssx3_rider_metrics *metrics;
 struct ssx3_player_intersect_hints intersect_hints;
 struct ssx3_quadratic_lighting draw_lighting;
 float bounds_center[4];
 float orientation[4],transform[16],board_transform[16];
 float physics_pose_position[4],physics_pose_orientation[4];
 uint64_t physics_pose_matrix_generation;
 float pose_override_transform[8]; /* ActualPlayer+1A0, distinct from +180. */
 float surface_normal[4],surface_previous_normal[4],surface_tangent[4],surface_lateral[4];
 float camera_contact_axis_420[4]; /* Player +420; actual 2CD00 writes this live vector. */
 float pose_twist_axis_3f0[4];
 /* +3D0, +3E0, +400, +410 respectively; 238ED produces +3E0. */
 float surface_contact_position[4]; /* Live Player-view +4C0. */
 float velocity[4],vertical_speed; /* vertical_speed is Source Player+72C. */
 float surface_angle_610; /*25FF0 smoothed inclination; original parent zero-fill, not reset.*/
 float surface_plane_offset_4b4; /* 23CAE/49926/4A140; reset by 25610. */
 float ground_forward_force_458; /* Player+458, 43D00 publication. */
 int32_t loop_sound[2]; /*Player744/748,112630/112940 and1128F0/112C00. */
 float ground_sound_pressure_728; /* 42BF0 publication, 10FC50 reader. */
 float crash_sound_strength_740; /* 41D80 landing publication; 112410 input. */
 int32_t ground_sound_mode_730,ground_sound_mode_734,ground_sound_surface_738,ground_sound_surface_73c; /* 115F40 / monitor callbacks */
 float ground_sound_turn_720,ground_sound_side_724; /* 45880 post-frame live publications. */
 float speed_limit_350; /*36550's live smoothed output;2E870 consumes it. */
 struct ssx3_player_channel channels[SSX3_PLAYER_CHANNEL_COUNT];
 uint8_t animation_events_enabled; /* Player+846, initialized by24320. */
 float camera_scalar_368,camera_contact_value_604; /*5F6F0 reads368; the distinct5F710 reads channel290. */
 float effect_intensity_354,air_stream_intensity,effect_intensity_35c;
 float effect_intensity_3b0; /* 25CC6 clears; live Human producers 2EBF0/2ED74. */
 int32_t effect_mode_360;
 float effect_scalar_364,effect_scalar_378,effect_scalar_37c,effect_scalar_380;
 float pose_feet_weight_384,pose_twist_lift_388;
 float rotation_348,rotation_34c; /* Actual3C700 inputs, reset by25610. */
 uint32_t effect_value_370;
 uint8_t effect_flag_374; /*24320 initializes;13FC70 updates from actual special state. */
 int32_t surface_kind; /* Live Player +494, authored by real contact logic. */
 int32_t surface_material_index; /* Live Player +498, indexes SurfPropCache. */
 uint8_t pose_override,spawn_stance,current_stance,animation_filter; /*+1C0,+38D,+38C,filter. */
 uint8_t view_icon_class; /* Real Player view +844, initialized by 24320. */
 uint8_t excluded_845; /* +845: 24320 initializes, 172D0 sets. */
 union {uint8_t frame_flag_45c;uint8_t surface_blend;};
 uint8_t frame_flag_a64;
 uint8_t camera_flag_609; /* +609; 266D3 clears it during actual 264E0 reset. */
 uint8_t effect_draw_suppressed;
 uint8_t effect_owner_active,effect_draw_visible; /* Player +A84/+AC4; real producers remain required. */
 uint8_t effect_flag_a87,effect_flag_aac,effect_flag_aad;
 int32_t effect_distance_class; /* Actual1F5C0 production at+860. */
 uint16_t surface_patch_flags; /*23943 copies the actual patch record+0A;2D45B readsbit20. */
 int32_t source_value_4b0;
 int32_t surface_patch_key; /* 23926/2394C publish a real patch key or -1. */
 uint8_t score_disqualified_4e0,score_winner_178;
 int32_t computer_wait_4e4; /* Source1A040;13CC0 zero-filled allocation, retained across reset. */
 int32_t relationship_kind_174; /*14150, last other-Player relationship. */
 int32_t course_rank_160; /* 2F240 snapshots +164. */
 int32_t course_rank_164; /*11A3F0 reads live Player+164; ranking producers remain under conversion. */
 float course_start_baseline_538;
 uint32_t effect_value_ac8,effect_value_ad0,effect_value_ad4;
 float contact_elapsed_4d0; /* Live12AA0 predicate;264E0 writes-1 after route. */
 uint32_t contact_start_tick_4d4;
 int32_t start_delay_ad8; /*39420 compares the real race elapsed time to this. */
 int32_t speed_stat_override_adc; /*24320 initializes0;57130 uses only positive overrides. */
 float surface_patch_coordinates[2]; /* Real 1F41A0 result, not a default. */
 struct ssx3_native_ui_controller *input; /* Real 139C0 Player input owner. */
 int32_t selection_index,local_human_index,animation_state_398;
 int32_t collision_object_keys[65]; /*Source+614, up to64 keys followed by -1. */
 unsigned load_finalizing,load_reset_pending;
};
/* 118C0 and 1C140: live Player-view byte used by the course HUD. */
uint8_t ssx3_player_view_icon_class(const struct ssx3_player *);
void ssx3_player_mark_excluded(struct ssx3_player *);
void ssx3_player_view_set_icon_class(struct ssx3_player *);
/* Real 20CA0 / 1F300 / 20BDB operations. The manager owns the list and
 * outlives its actual Players. */
int ssx3_player_prepare_focus(struct ssx3_player *,struct ssx3_player_focus_list *);
void ssx3_player_publish_focus(struct ssx3_player *);
int ssx3_player_retire_focus(struct ssx3_player *,struct ssx3_player_focus_list *);
/* 1EA90 creates/binds real RiderMetrix using Player +840; 264E0 resets
 * that same owner, and 20B10 retires it after its actual readers join. */
int ssx3_player_prepare_metrics(struct ssx3_player *);
int ssx3_player_reset_metrics(struct ssx3_player *);
void ssx3_player_retire_metrics(struct ssx3_player *);
/* 1F050: normalize the live quaternion and publish its real pose matrix.
 * Refinement vectors are the actual process-owned 37E0B0 and 37E0D0. */
int ssx3_player_update_transform(struct ssx3_player *,const float refinement[4],const float half[4]);
/* 25610 after its real ground query: publish the actual position, heading,
 * surface tilt and 1F050 pose. Inputs are operation-scoped real owners. */
int ssx3_player_place_orientation(struct ssx3_player *,const float position[4],float heading,const float normal[4],const float up[4],const float refinement[4],const float half[4]);
/*2E4B0 -> 1F050 -> 2D710: rotate the live Player in place, then turn
 * existing Rider nodes, stance, contact axes and motion channels together. */
struct ssx3_render_world;
/*2D710: ungated actual stance/Rider/contact-axis/channel operation. */
int ssx3_player_toggle_stance(struct ssx3_player *,const struct ssx3_render_world *);
/*20DB0: premultiply orientation about the actual supplied axis, then1F050. */
int ssx3_player_turn_axis(struct ssx3_player *,const struct ssx3_render_world *,const float axis[4],float angle);
int ssx3_player_reverse_stance(struct ssx3_player *,const struct ssx3_render_world *,int *taken);
/*36C10 changes future Rider stance and balance, not Player orientation,
 * existing Rider-node transforms or contact axes. */
int ssx3_player_lean_toggle_stance(struct ssx3_player *,const struct ssx3_render_world *);
struct ssx3_character_process;
/* 264E0: capture 4DC40 from the real selected character before 35630. */
int ssx3_player_prepare_spawn_stance(struct ssx3_player *,const struct ssx3_character_process *);
struct ssx3_player_world_owner;
/* 25610's real geometry stage; a negative or unordered lift skips the
 * world query and lift, as in the authored branch. */
int ssx3_player_place_geometry(struct ssx3_player *,struct ssx3_player_world_owner *,
 const float position[4],const float direction[4],float lift,float query_radius,
 const float up[4],const float zero[4],const float refinement[4],const float half[4]);
/* 35630(1) placement geometry, including 25610's reset of both Player-owned
 * intersect hints. Scale is freshly read from 4DDD0 at the 2C580 call;
 * World, track and process numeric vectors are real borrows. */
int ssx3_player_spawn_geometry_after_hints(struct ssx3_player *,const struct ssx3_player_track_data *,struct ssx3_player_world_owner *,float service_scale,float query_radius,const float up[4],const float zero[4],const float refinement[4],const float half[4]);
struct ssx3_animation_process;struct ssx3_menu_animation_catalog;struct ssx3_game_random;
/* 25E00/25EF0 geometry after their actual preceding Physics/metrics
 * operations; special_lift is the live 2EF8DC process value. */
int ssx3_player_course_geometry(struct ssx3_player *,const struct ssx3_player_track_data *,
 struct ssx3_player_world_owner *,const struct ssx3_player_reset_route *,float service_scale,
 float special_lift,float query_radius,const float up[4],const float zero[4],
 const float refinement[4],const float half[4]);
/* 1F100(6) from 264E0: actual Physics mode-13 exit and 39310 RiderAnim
 * selection. The real embedded Physics and its RiderAnim must already exist. */
int ssx3_player_initial_physics_enter_six(struct ssx3_player *,struct ssx3_animation_process *,
  const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,const float identity[8],
  const float origin[4],const float up[4]);
/*39310 after its caller has performed the actual previous-submode exit. */
int ssx3_player_start_physics_enter(struct ssx3_player *,struct ssx3_animation_process *,
 const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,const float [8],const float [4],const float [4]);
/* The actual 25610 RiderAnim reset/selection and 1F0B0 tick. */
int ssx3_player_spawn_animation(struct ssx3_player *,struct ssx3_animation_process *,const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *,uint32_t selection,const float identity[8],const float origin[4],const float up[4]);
struct ssx3_render_world;
struct ssx3_course_progress;
/*25610's call verifies its actual embedded Physics submode, then uses the
 * same complete pose operation as the Script callback. */
int ssx3_player_compose_placement_pose(struct ssx3_player *,struct ssx3_menu_mesh_scene *,const struct ssx3_render_world *,int32_t physics_submode);
/*24630: actual authored pose operation, including nonzero motion channels.
 * Uses the Player's live embedded Physics submode. */
int ssx3_player_compose_pose(struct ssx3_player *,struct ssx3_menu_mesh_scene *,const struct ssx3_render_world *);
/*214A0: publish just the bent root transform to caller-owned native locals. */
int ssx3_player_bent_root(const struct ssx3_player *,const struct ssx3_menu_mesh_scene *,const struct ssx3_render_world *,float out[8]);
/*3C700 and3CAB0's actual output to Player position/orientation on3F1C0. */
float ssx3_player_rotation_blend_target(const struct ssx3_player *,const struct ssx3_render_world *);
int ssx3_player_rotation_publish_root(struct ssx3_player *,const struct ssx3_menu_mesh_scene *,const struct ssx3_render_world *);
/* 25610's post-animation pose, bounds, overlap, light and course-dirty work.
 * The concrete Player reset callback runs after dirty publication; the
 * following GameView callback remains a separate effect. */
int ssx3_player_finish_placement_pose(struct ssx3_player *,struct ssx3_menu_mesh_scene *,const struct ssx3_render_world *,int32_t physics_submode,struct ssx3_course_progress *);
int ssx3_player_rejoin_pose(struct ssx3_player *,struct ssx3_menu_mesh_scene *,const struct ssx3_render_world *);
/* The manager serializes this real operation with Player update and owns
 * the borrowed AIPaths data until the Player is reattached or retired.
 * The reposition branch calls the still-unconverted 25610 Player reset. */
struct ssx3_player_process;
int ssx3_player_reset_track(struct ssx3_player *,const struct ssx3_player_track_data *,const struct ssx3_player_process *,int reposition);
#endif
