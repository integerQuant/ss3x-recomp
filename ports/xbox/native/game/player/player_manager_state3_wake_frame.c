#include "player/player_manager_frame.h"
#include "player/player_manager_state3_wake_frame.h"
#include "player/player_manager_state3_post_effects.h"
#include "player/player_manager.h"
#include "player/player_manager_state3_effect_frame.h"
#include "player/player_owner.h"
#include "player/player_reset.h"
#include "player/player_effects.h"
#include "physics/surface_properties.h"
#include "frontend/menu_scene_lifetime.h"
#include "frontend/menu_mesh_scene.h"
#include "rendering/renderer_owner.h"
#include <errno.h>
#include <string.h>
static int wake(struct ssx3_player_manager *m,struct ssx3_player *p)
{
 struct ssx3_player_reset_services s={0};int e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)return e;
 if(!s.effects||!s.render_world||!s.surfaces||!s.surfaces->rows||!p->scene_lifetime)return ENODATA;
 int32_t surface=p->surface_material_index,bone=p->load_prefix.binding.board_child;
 if(surface<0||surface>=SSX3_SURFACE_PROPERTY_COUNT)return ERANGE;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene||!scene->pose_current||!scene->scaled_pose||bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 struct ssx3_player_wake_inputs in={
  .velocity_250=p->velocity,.direction_3d0=p->surface_normal,.velocity_axis_410=p->surface_lateral,
  .bone_matrix_30=scene->pose_current[bone],.bone_matrix_34=scene->scaled_pose[bone],
  .motion_260=&p->channels[SSX3_PLAYER_BEND_260].current,.motion_278=&p->channels[SSX3_PLAYER_BEND_278].current,
  .motion_284=&p->channels[SSX3_PLAYER_BEND_284].current,.motion_2e4=&p->channels[SSX3_PLAYER_WAKE_2E4].current,
  .flip_38c=&p->current_stance,.physics_state_e60=&p->physics.mode,.surface=&s.surfaces->rows[surface].wake};
 struct ssx3_player_wake_tuning tuning=s.effects->wake;
 tuning.zero_vector=s.render_world->zero_vector;
 tuning.initial_offset=s.render_world->zero_vector;
 tuning.noise=&s.render_world->particle_inputs.noise;
 if(p->selection_index<0||p->selection_index>=8)return ERANGE;
 tuning.effect_color=s.render_world->player_effects.records[p->selection_index].color;
 return ssx3_player_board_wake_update(&p->physics.effects.board_wake,&in,&tuning);
}
int ssx3_player_manager_state3_through_wake(struct ssx3_player_manager *m,int *completed)
{
 if(!m||!completed||!m->constructed)return EINVAL;*completed=0;
 if(m->populated_init.stage||m->mission_construct.stage)return EBUSY;
 if(ssx3_player_manager_cancellation_busy(m))return EBUSY;
 if(m->state3_wake_frame.error)return m->state3_wake_frame.error;
 if(!m->state3_wake_frame.stage)m->state3_wake_frame.stage=1;
 if(m->state3_wake_frame.stage==1){int done=0;int e=ssx3_player_manager_state3_through_sound_danger(m,&done);
  if(done)m->state3_wake_frame.stage=2;if(e){if(e!=EBUSY)m->state3_wake_frame.error=e;return e;}if(!done)return EBUSY;}
 while(m->state3_wake_frame.index<ssx3_player_manager_frame_count(m)){unsigned i=m->state3_wake_frame.index;struct ssx3_player *p=ssx3_player_manager_frame_player(m,i);
  if(!ssx3_player_manager_frame_owns(m,i,p)){m->state3_wake_frame.error=ENODATA;return ENODATA;}
  int e=wake(m,p);if(e){m->state3_wake_frame.error=e;return e;}++m->state3_wake_frame.index;
 }
 memset(&m->state3_wake_frame,0,sizeof m->state3_wake_frame);*completed=1;return 0;
}
int ssx3_player_manager_state3_through_wake_abort_continue(struct ssx3_player_manager *m,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!m)return EINVAL;
 struct ssx3_runtime_cancel *c=&m->cancellations.wake;
 ssx3_runtime_cancel_begin(c,m->state3_wake_frame.error);
 if(m->state3_post_effects.stage||m->state3_post_effects.aborting){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_through_sound_danger_abort_continue(m,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 {struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_manager_state3_through_effects_abort_continue(m,&child);
  ssx3_runtime_cancel_join(c,&child);if(!child.completed)return ssx3_runtime_cancel_pending(c,out,e);}
 memset(&m->state3_wake_frame,0,sizeof m->state3_wake_frame);
 return ssx3_runtime_cancel_complete(c,out);
}
int ssx3_player_manager_state3_through_wake_abort(struct ssx3_player_manager *m)
{
 if(!m||!m->state3_wake_frame.stage)return EINVAL;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_player_manager_state3_through_wake_abort_continue(m,&out);return out.operation_error?out.operation_error:e;
}
