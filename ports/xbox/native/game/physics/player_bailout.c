#include "physics/player_bailout.h"
#include "player/player_owner.h"
#include "player/player_lifecycle.h"
#include "player/player_transition.h"
#include "player/player_animation_ops.h"
#include "player/player_transform.h"
#include "player/player_spray.h"
#include "frontend/menu_mesh_scene.h"
#include "frontend/menu_animation_owner.h"
#include "player/animation_process.h"
#include "frontend/menu_animation_select.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include "rendering/renderer_owner.h"
#include "physics/sound_player_jump.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

/* 2F5B0 and 40150 share the same authored root sample/rebase sequence;
 * each caller supplies its distinct process-owned mutable selector. */
int ssx3_player_bailout_rebase_animation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 uint32_t selection,uint32_t selector_value)
{
 if(!p||!s||!s->module||!s->module->process||!s->animations||!s->catalog||!s->random||!s->render_world)return EINVAL;
 const struct ssx3_render_world *w=s->render_world;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_menu_mesh_scene *scene=a?a->scene:NULL;
 if(!scene||!scene->ready)return ENODATA;
 int e;uint32_t selector=selector_value;
 if(selector==0xffu){
  uint32_t name;enum ssx3_menu_animation_select_result chosen=ssx3_menu_animation_select(s->catalog,selection,
   p->load_prefix.character_mask,s->random,&name);
  if(chosen!=SSX3_MENU_ANIMATION_SELECTED){e=chosen==SSX3_MENU_ANIMATION_DIVIDE_BY_ZERO?EDOM:EINVAL;return e;}
  if(name>=SSX3_ANIMATION_NAME_COUNT){e=ERANGE;return e;}
  selector=s->animations->selector[name];
 }
 float sampled[8],bone[8],inverse[8],adjustment[8],result[8];
 e=ssx3_player_animation_sample_root(a,s->animations,selection,selector,0.0f,w->identity_transform,w->homogeneous_origin,sampled);if(e)return e;
 int32_t index=p->load_prefix.binding.hips; /*Source864, not board-root868. */
 if(index<0||(size_t)index>=scene->pose_count||!scene->bone_positions||!scene->bone_rotations){e=ENODATA;return e;}
 _mm_storeu_ps(bone,_mm_mul_ps(_mm_loadu_ps(scene->bone_positions[index]),_mm_loadu_ps(scene->scale)));
 memcpy(bone+4,scene->bone_rotations[index],4*sizeof(float));
 ssx3_player_transform_inverse(inverse,sampled,w->homogeneous_origin,w->zero_vector);
 ssx3_player_transform_multiply(adjustment,bone,inverse,w->homogeneous_origin);
 float root[8];memcpy(root,p->motion.position,4*sizeof(float));memcpy(root+4,p->orientation,4*sizeof(float));
 ssx3_player_transform_multiply(result,root,adjustment,w->homogeneous_origin);
 memcpy(p->motion.position,result,4*sizeof(float));memcpy(p->orientation,result+4,4*sizeof(float));
 e=ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);if(e)return e;
 ssx3_player_transform_inverse(inverse,adjustment,w->homogeneous_origin,w->zero_vector);
 e=ssx3_player_script_animation_transform(a,inverse,w->homogeneous_origin);if(e)return e;
 e=ssx3_player_initial_animation_select(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,selection,w->identity_transform);if(e)return e;
 return 0;
}

int ssx3_player_bailout(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 uint32_t selection,int special,int32_t material,const struct ssx3_player_bailout_contact *contact)
{
 if(!p||!s||!contact||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;
 if(p->physics.input_failure)return p->physics.input_failure;
 const struct ssx3_render_world *w=s->render_world;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_menu_mesh_scene *scene=a?a->scene:NULL;
 if(!w||!a||!a->lists||!scene||!scene->ready||!s->module||!s->module->process||!s->animations||!s->catalog||!s->random)return ENODATA;
 float penalty;int e=ssx3_player_apply_wipeout_score(p,contact->strength,special,&penalty);if(e)goto failed;
 struct ssx3_native_sound_context *sound;e=ssx3_player_sound_binding(p,&sound);if(e)goto failed;
 e=ssx3_sound_player_crash(sound,p,s);if(e)goto failed;
 e=ssx3_sound_player_wipeout_speech(sound,p,s,0,0);if(e)goto failed;
 e=ssx3_sound_player_score_reaction(sound,p,s,penalty);if(e)goto failed;
 int accepted;e=ssx3_player_spray_impact(&p->physics.effects.spray,p,contact->point,contact->normal,
  contact->strength,material,0,&accepted);if(e)goto failed;
 e=ssx3_player_physics_change_submode(p,s,13);if(e)goto failed;
 if(p->reset.value_390==3||p->reset.value_390==4){
  float angle=p->reset.value_390==3?0x1.921fb6p+0f:-0x1.921fb6p+0f;
  float up[4];memcpy(up,p->transform+8,sizeof up);
  e=ssx3_player_turn_axis(p,w,up,angle);if(e)goto failed;
  e=ssx3_player_script_animation_turn(a,angle,w->unit_axes[2],w->homogeneous_origin);if(e)goto failed;
  if(p->reset.value_390==3)memcpy(a->transform,w->identity_transform,8*sizeof(float));
  else {e=ssx3_player_animation_future_turn(a,0.0f,w->unit_axes[2],w->homogeneous_origin);if(e)goto failed;}
 }
 p->reset.value_390=0; /*2C5E0 is a genuine RET. */
 float root[8];e=ssx3_player_bent_root(p,scene,w,root);if(e)goto failed;
 memcpy(p->motion.position,root,4*sizeof(float));memcpy(p->orientation,root+4,4*sizeof(float));
 e=ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);if(e)goto failed;
 memset(&p->channels[SSX3_PLAYER_BEND_260],0,sizeof p->channels[0]);
 memset(&p->channels[SSX3_PLAYER_BEND_278],0,sizeof p->channels[0]);
 memset(&p->channels[SSX3_PLAYER_ROLL_2C0],0,sizeof p->channels[0]);
 p->animation_state_398=0;
 e=ssx3_player_bailout_rebase_animation(p,s,selection,s->module->process->player.bailout_selector);if(e)goto failed;
 e=ssx3_player_physics_change_submode(p,s,8);if(e)goto failed;
 e=ssx3_player_physics_change_mode(p,s,2);if(e)goto failed;
 return 0;
failed:p->physics.input_failure=e;return e;
}
