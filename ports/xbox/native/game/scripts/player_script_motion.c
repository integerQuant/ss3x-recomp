#include "scripts/player_script_motion.h"
#include "scripts/player_script_lifecycle.h"
#include "scripts/player_script.h"
#include "scripts/player_script_animation_event.h"
#include "scripts/player_script_effect_event.h"
#include "scripts/player_script_velocity.h"
#include "scripts/player_script_visibility.h"
#include "scripts/player_script_refresh.h"
#include "player/player_owner.h"
#include "frontend/menu_animation_update.h"
#include "frontend/menu_animation_owner.h"
#include "frontend/menu_mesh_scene.h"
#include "scripts/script_scope.h"
#include "scripts/script_event_value.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <string.h>
/* Full 24630, supplied by the real Player owner. */
int ssx3_player_compose_pose(struct ssx3_player *,struct ssx3_menu_mesh_scene *,const struct ssx3_render_world *);

/* 25040 after the authored locals have been read. A true skip is the source
 * early return from this operation; the enclosing 26480 still performs its
 * separate sound-event continuation. */
static int motion(struct ssx3_player_script *o,const struct ssx3_native_script_value_view values[9],
 float time,float elapsed,uint32_t changed,const struct ssx3_player_script_motion_inputs *in)
{
 struct ssx3_player *p=o->player;
 if(values[0].kind!=1)return EINVAL;
 const struct ssx3_native_script_event_item *event=values[0].extra.events;
 int error;
 if(changed&1u){
  if(!values[0].current.count||!event)return 0;
  float start=ssx3_native_original_i32_f32((int32_t)event->start);
  if(!ssx3_native_float_equal(start,time))return 0;
  error=ssx3_player_script_start_animation_event(o,event,in->animations,in->catalog,in->random,in->mode,
   in->identity,in->origin,in->zero,in->axis,in->refinement,in->half);
  if(error)return error;
 }else if((changed&2u)&&!values[0].current.count){
  error=ssx3_player_script_empty_animation(p,in->animations,in->catalog,in->random,in->identity);if(error)return error;
 }
 float scalars[6];for(unsigned i=0;i<6;i++){if(values[i+3].kind!=0)return EINVAL;scalars[i]=values[i+3].current.scalar;}
 error=ssx3_player_script_update_motion(o,scalars,in->refinement,in->half);if(error)return error;
 struct ssx3_menu_animation_owner *animation=p->load_prefix.animation.animation;
 if(!animation||!animation->scene)return ENODATA;
 struct ssx3_menu_mesh_scene *scene=animation->scene;
 int32_t board=p->load_prefix.binding.board_root;
 if(board<0||(size_t)board>=scene->pose_count||!scene->bone_transforms)return ENODATA;
 float before[4];memcpy(before,scene->bone_transforms[board],sizeof before);
  error=ssx3_player_animation_update(animation,in->animations,in->catalog,in->random,
   p->load_prefix.character_mask,p->animation_filter,elapsed,in->identity,p);if(error)return error;
 error=ssx3_player_compose_pose(p,scene,in->world);if(error)return error;
 error=ssx3_player_script_finish_velocity(p,before,scene->bone_transforms[board],elapsed);if(error)return error;
 error=ssx3_player_script_consume_visibility(o);if(error)return error;
 return ssx3_player_script_refresh_bounds(o);
}

/* 26480: Player +A84 gates the whole callback. Both continuations use the
 * same actual live scope values and their native errors stop the operation. */
int ssx3_player_script_finish(struct ssx3_player_script *o,struct ssx3_native_script_scope *scope,
 float time,float elapsed,uint32_t changed,const struct ssx3_player_script_motion_inputs *in)
{
 if(!o||!o->player||!scope||!in)return EINVAL;
 if(!o->player->effect_owner_active)return 0;
 struct ssx3_native_script_value_view values[9];int error=ssx3_native_script_scope_read_values(scope,values,9);
 if(error)return error;
 error=motion(o,values,time,elapsed,changed,in);if(error)return error;
 ssx3_player_script_pose_trace("motion",o->player,scope);
 if(values[1].kind!=1)return EINVAL;
 return ssx3_player_script_effect_events(o,in->sound,values[1].extra.events,time,changed);
}
