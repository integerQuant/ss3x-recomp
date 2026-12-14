#include "scripts/player/refresh.h"
#include "scripts/player/player_script.h"
#include "player/state/owner.h"
#include "player/physics/bounds.h"
#include "physics/contacts/collision.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include <errno.h>
int ssx3_player_script_refresh_bounds(struct ssx3_player_script *o)
{
 if(!o||!o->player||!o->player->scene_lifetime)return EINVAL;
 struct ssx3_player *p=o->player;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 int32_t head=p->load_prefix.binding.head;
 if(!scene||!scene->bone_transforms||head<0||(size_t)head>=scene->pose_count)return ENODATA;
 const float *bone=scene->bone_transforms[head];
 float position[4]={bone[0],bone[1],p->motion.position[2],bone[3]};
 ssx3_player_update_bounds(&p->motion,p->bounds_center,p->transform,p->transform+4,p->transform+8,position);
 return ssx3_player_rider_collision_refresh(&p->motion);
}
