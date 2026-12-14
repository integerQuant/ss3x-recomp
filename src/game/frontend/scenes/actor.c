#include "frontend/equipment/bolt_catalog.h"
#include "frontend/scenes/actor.h"
#include <stdio.h>
#include "frontend/scenes/scene_admission.h"
#include "rendering/renderer/owner.h"
#include "scene/particles/actions.h"
#include "scene/particles/action_update.h"
#include "scene/particles/update.h"
#include "frontend/animation/evaluate.h"
#include "frontend/animation/update.h"
int ssx3_menu_actor_prepare_particle_scene(struct ssx3_menu_actor *actor,struct ssx3_renderer *renderer)
{
 if(!actor||!renderer||!renderer->owner||!renderer->owner->world||actor->stop_busy||
    actor->scene||actor->lifetime||actor->auxiliary_c70||actor->auxiliary_c74||
    (actor->stop_phase!=0&&actor->stop_phase!=7))return 0;
 if(actor->stop_phase==7) {
  if(actor->retiring_scene||actor->retiring_auxiliary||actor->animation)return 0;
  actor->stop_phase=0;actor->loading_started=0;
 }
 actor->pose_bones_resolved=0;
 struct ssx3_render_world *world=renderer->owner->world;
 struct ssx3_menu_particle_collection *collection=NULL;
 if(!ssx3_menu_particle_collection_create(&collection,&world->menu_particles,actor))return 0;
 actor->auxiliary_c70=&collection->base;
 struct ssx3_menu_particle_actions *actions=NULL;
 if(!ssx3_menu_particle_actions_create(&actions,actor,collection))return 0;
 actor->auxiliary_c74=&actions->base;
 if(!ssx3_menu_mesh_scene_construct(&actor->scene))return 0;
 if(!ssx3_menu_mesh_scene_initialize_groups(actor->scene))return 0;
 return ssx3_menu_particles_bind_actor_scene(collection,actor);
}
enum ssx3_menu_actor_start_result ssx3_menu_actor_start(
    struct ssx3_menu_actor *actor,
    struct ssx3_renderer *renderer,struct ssx3_texture_registry *registry,
    const int32_t environment[10],const float zero_vector[4],
    const struct ssx3_menu_animation_catalog *catalog,struct ssx3_animation_process *animation_process,
    struct ssx3_game_random *random,
    struct ssx3_texture_load_outcome *outcome,int32_t *partial_texture)
{
    if(!actor || !actor->scene || !registry || actor->stop_busy ||
       (actor->stop_phase!=0 && actor->stop_phase!=7) ||
       (actor->loading_started && actor->stop_phase!=7) ||
       actor->saved_texture_count>256)return SSX3_MENU_ACTOR_INVALID;
    /* 826B0 can reuse the same actor after 82390 has completed. */
    if(actor->stop_phase==7) {
        if(actor->retiring_scene || actor->retiring_auxiliary || actor->lifetime || actor->animation ||
           actor->auxiliary_c74 || actor->auxiliary_c70 || actor->stop_busy)
            return SSX3_MENU_ACTOR_INVALID;
        actor->stop_phase=0;
    }
    if(!actor->auxiliary_c70||!actor->auxiliary_c74 ||
       ((struct ssx3_menu_particle_collection *)actor->auxiliary_c70)->pending_actor_scene!=actor->scene)
        return SSX3_MENU_ACTOR_INVALID;
    actor->loading_started=1;
    ssx3_texture_registry_set_collections(registry,NULL,0);
    if(!ssx3_texture_registry_restore(registry,actor->saved_textures,actor->saved_texture_count))
        return SSX3_MENU_ACTOR_INVALID;
    enum ssx3_menu_mesh_scene_result scene_result=ssx3_menu_mesh_scene_load_admitted(actor->scene,renderer,registry,environment,
        zero_vector,outcome,partial_texture);
    if(scene_result!=SSX3_MENU_SCENE_OK){fprintf(stderr,"character scene load: result=%d group=%d category=%d\n",scene_result,actor->asset_group,actor->asset_category);return SSX3_MENU_ACTOR_SCENE_FAILED;}
    if(!ssx3_menu_scene_lifetime_adopt(&actor->lifetime,actor->scene,renderer,
                                      actor->backings,actor->backing_count))
        return SSX3_MENU_ACTOR_OWNERSHIP_FAILED;
    if(!ssx3_menu_particles_publish_actor_scene((struct ssx3_menu_particle_collection *)actor->auxiliary_c70))
        return SSX3_MENU_ACTOR_OWNERSHIP_FAILED;
    if(!renderer->owner || !renderer->owner->world ||
       !ssx3_menu_animation_owner_create(&actor->animation,actor->scene,
                 renderer->owner->world->identity_transform))
        return SSX3_MENU_ACTOR_ANIMATION_FAILED;
    enum ssx3_menu_animation_select_result selected=ssx3_menu_animation_select(
        catalog,0x1b2u,actor->animation_mask,random,&actor->selected_animation);
    if(selected!=SSX3_MENU_ANIMATION_SELECTED){fprintf(stderr,"character animation selection: result=%d group=%d mask=%u\n",selected,actor->asset_group,actor->animation_mask);return SSX3_MENU_ACTOR_ANIMATION_FAILED;}
    /* 20E0B0 installs the resolved clip from the process-owned bank map. */
    if(actor->selected_animation!=0x207u) {
        uint32_t result;
        if(!animation_process||!ssx3_animation_process_apply(animation_process,actor->animation,
             0x1b2u,actor->selected_animation,0,-1.0f,
             renderer->owner->world->identity_transform,&result))
            {fprintf(stderr,"character animation apply: selection=%u group=%d\n",actor->selected_animation,actor->asset_group);return SSX3_MENU_ACTOR_ANIMATION_FAILED;}
    }
    enum ssx3_menu_animation_eval_result evaluation=ssx3_menu_animation_evaluate(actor->animation);
    if(evaluation!=SSX3_MENU_ANIMATION_EVAL_OK){fprintf(stderr,"character animation evaluate: result=%d group=%d selection=%u\n",evaluation,actor->asset_group,actor->selected_animation);return SSX3_MENU_ACTOR_ANIMATION_FAILED;}
    if(!ssx3_menu_actor_finish_initial_pose(actor,renderer)){fprintf(stderr,"character initial pose: group=%d\n",actor->asset_group);return SSX3_MENU_ACTOR_ANIMATION_FAILED;}
    return SSX3_MENU_ACTOR_READY;
}

int ssx3_menu_actor_update_particle_continuation(struct ssx3_menu_actor *actor,struct ssx3_renderer *renderer,
 struct ssx3_animation_process *animation_process,const struct ssx3_particle_action_game_data *action_data,
 const struct ssx3_menu_animation_catalog *catalog,struct ssx3_game_random *random)
{
 if(!actor||!renderer||!renderer->owner||!renderer->owner->world||actor->stop_busy||actor->stop_phase)return 0;
 if(!actor->effects_visible)return 1;
 if(actor->animation&&(!animation_process||
    !ssx3_menu_animation_update(actor->animation,animation_process,catalog,random,actor->animation_mask,renderer->owner->world->identity_transform,1.0f)))return 0;
 if(!ssx3_menu_actor_update_pose(actor,renderer))return 0;
 if(!actor->auxiliary_c70)return 0;
 struct ssx3_render_world *world=renderer->owner->world;
 if(!ssx3_menu_particles_update_actor((struct ssx3_menu_particle_collection *)actor->auxiliary_c70,
                                     world,&world->particle_inputs))return 0;
 struct ssx3_menu_particle_actions *actions=(void *)actor->auxiliary_c74;
 return actions&&ssx3_menu_particle_actions_update(actions,action_data,world);
}

/* A native destructor may report a real cleanup failure after consuming its
 * object. Record that completed ownership transfer so retry does not invoke
 * it twice; the actor fields remain in their original positions until 823DD. */
static int destroy_auxiliary(struct ssx3_menu_auxiliary *original,
                             struct ssx3_menu_auxiliary **pending,int *consumed)
{
    *consumed=0;
    struct ssx3_menu_auxiliary *current=*pending?*pending:original;
    if(!current){*consumed=1;return 1;}
    if(!current->ops||!current->ops->destroy){*pending=current;return 0;}
    int ok=current->ops->destroy(&current);
    /* Native cleanup may leave a different partial owner on failure. */
    *pending=current;
    if(!current)*consumed=1;
    return ok && !current;
}
int ssx3_menu_actor_stop(struct ssx3_menu_actor *actor,struct ssx3_renderer *renderer)
{
    if(!actor||!renderer||actor->stop_busy)return 0;
    if(actor->stop_phase==7)return 1;
    actor->stop_busy=1;
    if(actor->stop_phase==0) {
        if(!actor->scene && actor->lifetime)goto failed;
        if(actor->lifetime) {
            if(!ssx3_menu_scene_lifetime_retain_existing(actor->lifetime))goto failed;
            actor->retiring_scene=actor->lifetime;
        }
        actor->stop_phase=1;
    }
    if(actor->stop_phase==1) {
        if(actor->scene) {
            if(actor->lifetime) {
                if(!ssx3_menu_scene_lifetime_actor_stop(&actor->lifetime))goto failed;
            } else if(!actor->retiring_scene) {
                /* A never-published partial load has no original actor field
                 * visible to game callbacks. */
                if(!ssx3_menu_scene_lifetime_dispose_unpublished(&actor->scene,renderer))goto failed;
            }
        }
        actor->stop_phase=2;
    }
    if(actor->stop_phase==2) {
        struct ssx3_menu_animation_owner *animation=actor->animation;
        ssx3_menu_animation_owner_destroy(&animation);
        actor->stop_phase=3;
    }
    if(actor->stop_phase==3) {
        int consumed=0;
        int ok=destroy_auxiliary(actor->auxiliary_c74,&actor->retiring_auxiliary,&consumed);
        if(consumed)actor->stop_phase=4;
        if(!ok)goto failed;
    }
    if(actor->stop_phase==4) {
        int consumed=0;
        int ok=destroy_auxiliary(actor->auxiliary_c70,&actor->retiring_auxiliary,&consumed);
        if(consumed)actor->stop_phase=5;
        if(!ok)goto failed;
    }
    if(actor->stop_phase==5) {
        /* 823DD..823E9 clear all four source fields together, before 81550. */
        actor->scene=NULL;actor->animation=NULL;
        actor->auxiliary_c70=actor->auxiliary_c74=NULL;
        actor->stop_phase=6;
    }
    if(actor->stop_phase==6) {
        if(actor->partial_texture_selector>=0) {
            if(!ssx3_renderer_texture_remove(renderer,(unsigned)actor->partial_texture_selector))goto failed;
            actor->partial_texture_selector=-1;
        }
        if(actor->unindexed_asset_index>=0) {
            if(!actor->asset_release||!actor->asset_release->manager||actor->unindexed_asset_group<0)goto failed;
            unsigned group=(unsigned)actor->unindexed_asset_group,index=(unsigned)actor->unindexed_asset_index;
            actor->unindexed_asset_group=actor->unindexed_asset_index=-1;
            if(ssx3_scene_asset_release(actor->asset_release->manager,group,index)==SSX3_SCENE_RELEASE_ERROR)goto failed;
        }
        if(actor->asset_group>=0 && actor->asset_category>=0) {
            if(!actor->asset_release || actor->asset_release->live_group!=&actor->asset_group ||
               actor->asset_release->live_category!=&actor->asset_category ||
               ssx3_menu_asset_release_run(actor->asset_release)!=SSX3_MENU_ASSETS_DONE)goto failed;
        }
        ssx3_menu_scene_lifetime_release(&actor->retiring_scene);
        if(actor->catalog_loan){--actor->catalog_loan->borrowers;actor->catalog_loan=NULL;}
        actor->asset_group=actor->asset_category=-1;
        actor->draw_flags=-1;actor->effects_visible=0;
        actor->update_failed=0;
        actor->stop_phase=7;
    }
    actor->stop_busy=0;return 1;
failed:
    actor->stop_busy=0;return 0;
}
