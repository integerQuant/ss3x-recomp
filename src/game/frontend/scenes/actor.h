#ifndef SSX3_NATIVE_MENU_ACTOR_H
#define SSX3_NATIVE_MENU_ACTOR_H
#include "frontend/scenes/mesh_scene.h"
#include "rendering/textures/texture_registry.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/scene_draw.h"
#include "frontend/animation/owner.h"
#include "frontend/animation/select.h"
#include "player/animation/process.h"
#include "frontend/scenes/asset_release.h"
#include "frontend/scenes/particles.h"
#include "scene/particles/action_update.h"
#include "scene/lighting/palette.h"
#include "rendering/textures/texture_table.h"
/* Actor retains its scene and prior texture-name snapshot through teardown. */
struct ssx3_menu_actor {
    /* Actor owns these heap allocations from construction, including on a
     * partial start, until transfer to lifetime or unpublished cleanup. */
    struct ssx3_menu_mesh_scene *scene;
    struct ssx3_menu_scene_lifetime *lifetime;
    struct ssx3_scene_backing *const *backings;
    size_t backing_count;
    /* The original actor itself owns all 256 saved texture entries. */
    struct ssx3_texture_registry_entry saved_textures[256];
    size_t saved_texture_count;
    unsigned char loading_started;
    /* Actual partial teardown and native scene backing retained across it. */
    unsigned char stop_phase,stop_busy;
    unsigned char update_failed;
    struct ssx3_menu_scene_lifetime *retiring_scene;
    struct ssx3_menu_auxiliary *retiring_auxiliary;
    struct ssx3_menu_animation_owner *animation;
    struct ssx3_menu_auxiliary *auxiliary_c74,*auxiliary_c70;
    struct ssx3_bolt_catalog *catalog_loan;
    struct ssx3_menu_asset_release *asset_release;
    struct ssx3_menu_asset_release asset_release_storage;
    int32_t unindexed_asset_group,unindexed_asset_index;
    int32_t partial_texture_selector;
    struct ssx3_texture_load_outcome texture_failure;
    int32_t asset_group,asset_category;
    uint32_t animation_mask,selected_animation;
    int32_t pose_bone_indices[14];
    uint8_t pose_bones_resolved;
    /* Live state used by 82420 and the particle collection. */
    int32_t draw_flags,draw_sort_priority,requested_asset_group;
    uint8_t draw_visible,alternate_palette,effects_visible,requested_mode;
    uint8_t current_mode,transform_override,equipment_changed;
    /* C18/C19 are distinct deferred character-audio requests, consumed by
     * the later 81100 caller; they are not the CB8/CB9 visibility state. */
    uint8_t pending_character_audio[2];
    /* Live actor state-machine flags and its two deferred action flags. */
    uint8_t state_flags[4],activation_requested;
    /* +CBB is not written by 81270; real later asset admission must provide it. */
    
    float current_transform[8],target_transform[8];
};
/* 81270 constructs an embedded actor in caller-owned storage. It initializes
 * only source-defined game fields and native ownership metadata. */
int ssx3_menu_actor_construct(struct ssx3_menu_actor *,const float process_identity[8]);
/* Source 89940 and 8B50B/8B74D write the actual actor selection byte. */
/*80DC0: activate now only after the actual model is ready, otherwise retain
 * the request through826B0 and consume it at829FA. Zero cancels both. */
void ssx3_menu_actor_request_active(struct ssx3_menu_actor *,uint8_t);
/*81330/82AB0: real delayed request, using the live renderer frame value. */
void ssx3_menu_actor_request_model(struct ssx3_menu_actor *,int32_t group,uint8_t mode,int32_t frame);
void ssx3_menu_actor_set_alternate_palette(struct ssx3_menu_actor *,uint8_t);
enum ssx3_menu_actor_start_result {SSX3_MENU_ACTOR_READY,SSX3_MENU_ACTOR_INVALID,SSX3_MENU_ACTOR_SCENE_FAILED,
    SSX3_MENU_ACTOR_ANIMATION_UNJOINED,SSX3_MENU_ACTOR_OWNERSHIP_FAILED,
    SSX3_MENU_ACTOR_ANIMATION_FAILED};
/* Source 826B0 constructs C70, C74, then a scene and binds it before load.
 * Failed allocation retains genuine partial owners for actor_stop. */
int ssx3_menu_actor_prepare_particle_scene(struct ssx3_menu_actor *,struct ssx3_renderer *);
/* 81630. Process catalog and registry are owned by the real outer process. */
enum ssx3_menu_actor_start_result ssx3_menu_actor_start(
    struct ssx3_menu_actor *,
    struct ssx3_renderer *,struct ssx3_texture_registry *,const int32_t environment[10],
    const float zero_vector[4],const struct ssx3_menu_animation_catalog *,
    struct ssx3_animation_process *,struct ssx3_game_random *,
 struct ssx3_texture_load_outcome *,int32_t *partial_texture);
/* 80E10 lookup and 81710 pose update, under the scene actor's real owner. */
int ssx3_menu_actor_resolve_pose_bones(struct ssx3_menu_actor *);
/* 816C9: call after the real animation has evaluated its scene state. */
int ssx3_menu_actor_finish_initial_pose(struct ssx3_menu_actor *,struct ssx3_renderer *);
int ssx3_menu_actor_update_pose(struct ssx3_menu_actor *,struct ssx3_renderer *);
/* 82A54 continuation, after the actual animation operations.
 * Returns false at the still-unconverted enabled C74 update boundary. */
int ssx3_menu_actor_update_particle_continuation(struct ssx3_menu_actor *,struct ssx3_renderer *,
 struct ssx3_animation_process *,const struct ssx3_particle_action_game_data *,
 const struct ssx3_menu_animation_catalog *,struct ssx3_game_random *);
/* 82390: mesh scene, actual animation and auxiliary destructors, then 81550. */
int ssx3_menu_actor_stop(struct ssx3_menu_actor *,struct ssx3_renderer *);
/*82670 releases all256 remaining saved selectors after82390. The embedding
 * state frees its own storage only after this actual destruction succeeds. */
int ssx3_menu_actor_destroy_fields(struct ssx3_menu_actor *,struct ssx3_renderer *);
/*82BB0/82A80/82BE0 use two actual native objects, with forward stop followed
 * by reverse field destruction. No original byte-stride execution remains. */
int ssx3_menu_actor_pair_construct(struct ssx3_menu_actor [2],const float identity[8]);
int ssx3_menu_actor_pair_stop(struct ssx3_menu_actor [2],struct ssx3_renderer *);
int ssx3_menu_actor_pair_destroy_fields(struct ssx3_menu_actor [2],struct ssx3_renderer *);
/* 81100 consumes the two distinct actual speech requests through the native
 * speech scheduler and voice owner; game declines remain separate from errors. */
struct ssx3_native_sound_context;
int ssx3_menu_actor_consume_character_audio(struct ssx3_menu_actor *,struct ssx3_native_sound_context *);
/* Real 82420 draw; palette and mode table belong to process owners. */
void ssx3_menu_actor_draw(struct ssx3_menu_actor *,struct ssx3_renderer *,
 struct ssx3_command_banks *,const struct ssx3_scene_light_palette *,
 const struct ssx3_menu_particle_modes *,int);
#endif
