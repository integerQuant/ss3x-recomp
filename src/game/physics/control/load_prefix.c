#include "physics/control/load_prefix.h"
#include "player/physics/bounds.h"
#include "physics/contacts/collision.h"
#include "physics/contacts/nearby_query.h"
#include "player/state/service_scale.h"
#include "player/presentation/shadow.h"
#include "frontend/scenes/mesh_scene.h"
#include "scene/spatial/spatial_query.h"
#include <errno.h>
#include <string.h>
int ssx3_player_load_prepare_prefix(struct ssx3_player_load_prefix *o,struct ssx3_player *player,
 struct ssx3_player_motion *motion,float center[4],struct ssx3_player_shadow *shadow,
 struct ssx3_player_nearby_query *nearby,struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_character_process *characters,const struct ssx3_game_mode_selection *mode,unsigned index,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,const float identity[8],const float axis[4],
 const float axis210[4],const float axis220[4],const float axis230[4],const struct ssx3_render_world *world)
{
 if(!o||!player||!motion||!center||!shadow||!nearby||!scene||!characters||!mode||!process||
    !catalog||!random||!identity||!axis||!axis210||!axis220||!axis230||!world||o->started)return EINVAL;
 o->started=1;int e=ssx3_player_scene_initialize_animation_masks(scene);if(e)goto fail;
 e=ssx3_player_initial_animation_construct(&o->animation,player,scene,identity);if(e)goto fail;
 e=ssx3_player_pose_binding_resolve(&o->binding,scene);if(e)goto fail;
 e=ssx3_player_character_animation_mask(characters,index,&o->character_mask);if(e)goto fail;
 e=ssx3_player_scene_apply_service_scale(scene,characters,mode,index,&o->service_scale);if(e)goto fail;
 const int32_t shadow_bones[6]={o->binding.head,o->binding.left_hand,o->binding.right_hand,
  o->binding.left_foot,o->binding.right_foot,o->binding.hips};
 ssx3_player_shadow_set_bones(shadow,shadow_bones);
 e=ssx3_player_initial_animation_apply(&o->animation,process,catalog,random,o->character_mask,identity);if(e)goto fail;
 e=ssx3_player_initial_pose_capture(&o->pose,&o->animation,&o->binding,scene,process,catalog,random,
  o->character_mask,identity,axis,world);if(e)goto fail;
 e=ssx3_player_pose_binding_finish_availability(&o->binding,scene);if(e)goto fail;
 ssx3_player_update_bounds(motion,center,axis210,axis220,axis230,NULL);
 struct ssx3_scene_spatial_box box;memcpy(box.minimum,motion->pose_460,16);memcpy(box.maximum,motion->pose_470,16);
 e=ssx3_player_nearby_refresh(nearby,&box);if(e)goto fail;
 if(o->binding.hips<0||(size_t)o->binding.hips>=scene->pose_count){e=ENODATA;goto fail;}
 e=ssx3_player_nearby_select_lights(nearby,scene->bone_transforms[o->binding.hips],o->lights);if(e)goto fail;
 e=ssx3_player_rider_collision_open(motion);if(e)goto fail;
 e=ssx3_player_rider_collision_setup(motion,scene,o->service_scale);if(e)goto fail;
 return 0;
fail:o->failure=e;return e;
}
void ssx3_player_load_prefix_close(struct ssx3_player_load_prefix *o)
{
 if(!o)return;ssx3_player_initial_animation_close(&o->animation);
 *o=(struct ssx3_player_load_prefix){0};
}
