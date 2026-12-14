#include "physics/control/human.h"
#include "input/controller.h"
#include "frontend/ui/input.h"
#include "services/game/game_services.h"
#include "services/process/game_process_input.h"
#include "input/process_input.h"
#include "frontend/startup/owner.h"
#include "replay/replay_owner.h"
#include "physics/control/input.h"
#include "services/numeric/renderer_numeric.h"
#include <stddef.h>
#include <errno.h>
static void reset_after_placement(struct ssx3_player *base)
{ssx3_player_human_reset_measurements((struct ssx3_player_human *)base);}
static int read_input(struct ssx3_player *base,struct ssx3_replay_input_record *packet)
{return ssx3_player_human_read_input((struct ssx3_player_human *)base,packet);}
static void observe_maximum(struct ssx3_player *base,float value)
{ssx3_player_human_observe_maximum((struct ssx3_player_human *)base,value);}
static void set_measurement(struct ssx3_player *base,float value)
{ssx3_player_human_set_measurement((struct ssx3_player_human *)base,value);}
#include "physics/contacts/contact_physics.h"
#include "player/state/reset.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <xmmintrin.h>
/* Human virtual +0C is the inherited 23DA0 operation. */
int ssx3_player_common_apply_impulse(struct ssx3_player *p,const struct ssx3_player_reset_services *s,const float impulse[4])
{
 if(!p||!s||!impulse)return EINVAL;
 _mm_storeu_ps(p->velocity,_mm_add_ps(_mm_loadu_ps(p->velocity),_mm_loadu_ps(impulse)));
 if(p->physics.mode==1){
  if(!s->module||!s->module->process||!s->render_world||!p->contact_physics)return ENODATA;
  const struct ssx3_render_world *w=s->render_world;
  float extent=ssx3_native_original_mul_f32(s->module->process->player.external_impulse_extent,0x1.bc71c8p+4f);
  ssx3_player_contact_physics_configure(p->contact_physics,p->motion.position,p->velocity,extent,
   w->zero_vector,w->unit_axes[2],w->contact_coordinates_default);
 }
 return 0;
}
static uint8_t track_class(const struct ssx3_player *p){return !p->view_icon_class;}
static int track_cost(const struct ssx3_player *p,const struct ssx3_player_track_path *path,const struct ssx3_player_reset_services *s,float *out)
{(void)p;(void)path;(void)s;if(!out)return EINVAL;*out=0.0f;return 0;} /* 11750 ->11760. */
static int update_vibration(struct ssx3_player *p,struct ssx3_native_gameplay_state *g)
{return ssx3_player_human_update_vibration((struct ssx3_player_human *)p,g);}
static const struct ssx3_player_class human_class={.apply_impulse=ssx3_player_common_apply_impulse,.track_class=track_class,.track_cost=track_cost,.reset_after_placement=reset_after_placement,.read_input=read_input,.observe_maximum=observe_maximum,.set_measurement=set_measurement,.update_vibration=update_vibration};
void ssx3_player_human_reset_measurements(struct ssx3_player_human *human)
{human->maximum_measurement=0.0f;human->current_measurement=0.0f;}
int ssx3_player_human_initialize_measurements(struct ssx3_player_human *human)
{
 if(!human)return EINVAL;int e=ssx3_native_input_delivery_init(&human->input_delivery);if(e)return e;
 human->player.player_class=&human_class;
 /* 1CC30 clears the action binding before manager supplies the real input. */
 human->player.input=NULL;
 ssx3_player_human_reset_measurements(human);
 /*1CC30: vbtable27D45C+4 is E78; E78+86C-(E78+28)=844.
  * This is the actual Human class byte, not a second native field or a
  * reason to leave the base Player's no-sound branch enabled. */
 ssx3_player_view_set_icon_class(&human->player);
 return 0;
}
void ssx3_player_human_observe_maximum(struct ssx3_player_human *human,float value)
{
 /* 1BCF0 retains only an ordered greater previous value. Equality and
  * unordered comparisons both follow its original assignment branch. */
 if(ssx3_native_original_compare_f32(human->maximum_measurement,value)!=SSX3_NUM_GREATER)
  human->maximum_measurement=value;
}
void ssx3_player_human_set_measurement(struct ssx3_player_human *human,float value)
{human->current_measurement=value;}

int ssx3_player_human_acquire_replay_input(struct ssx3_player_human *human,
 struct ssx3_replay_input_history *owner)
{
 if(!human||!owner)return EINVAL;
 if(human->replay_input||human->replay_input_owner)return EBUSY;
 int error=ssx3_replay_input_history_acquire(owner,&human->replay_input);
 if(!error&&human->replay_input)human->replay_input_owner=owner;
 return error;
}
int ssx3_player_human_release_replay_input(struct ssx3_player_human *human)
{
 if(!human)return EINVAL;
 if(human->replay_input){
  if(!human->replay_input_owner)return EINVAL;
  ssx3_replay_input_history_release(human->replay_input_owner,&human->replay_input);
  if(human->replay_input)return EBUSY;
 }
 human->replay_input_owner=NULL;return 0;
}

int ssx3_player_human_update_vibration(struct ssx3_player_human *h,struct ssx3_native_gameplay_state *g)
{
 if(!h)return EINVAL;struct ssx3_player *p=&h->player;if(!p->input)return 0;
 if(!g||!g->process||!g->process->frontend||!g->process->frontend->services||
    !g->process->engine||!g->process->engine->input)return ENODATA;
 int enabled=0,native=0;
 if(!ssx3_game_services_selection_rumble(g->process->frontend->services,(unsigned)p->selection_index,&enabled,&native))return native?native:EIO;
 if(!g->replay)return ENODATA;
 struct ssx3_native_controller *controller=ssx3_native_process_input_motor_controller(g->process->engine->input,p->input->device,&native);
 if(!controller)return native?native:ENODATA;
 if(!enabled||(g->replay->state!=0&&g->replay->state<10)){
  h->current_measurement=0.0f;h->maximum_measurement=0.0f;
  (void)ssx3_native_controller_set_motor_strength(controller,0,0.0f);
  (void)ssx3_native_controller_set_motor_strength(controller,1,0.0f);return 0;
 }
 double value=ssx3_native_pc24_mul_pair_extended(h->maximum_measurement,0.9133333563804626f);
 float peak=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(value,18.518518447875977f));
 if(ssx3_native_original_compare_f32(0.0f,peak)==SSX3_NUM_GREATER)peak=0.0f;
 double current_extended=ssx3_native_pc24_mul_pair_extended(h->current_measurement,0.9916666746139526f);
 h->maximum_measurement=peak;float current=ssx3_native_pc24_store_extended(current_extended);
 const float divisors[2]={972.22222900390625f,3888.888916015625f};
 const float offsets[2]={0.1f,0.5f},thresholds[2]={0.5f,80.0f};
 for(unsigned motor=0;motor<2;motor++){
  value=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(peak),divisors[motor]);
  if(!motor)h->current_measurement=current;
  float first=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(value,offsets[motor]));
  value=ssx3_native_pc24_sub_extended(current,thresholds[motor]);
  float second=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(value,200.0f));
  float strength=ssx3_native_original_compare_f32(first,second)==SSX3_NUM_GREATER?first:second;
  if(ssx3_native_original_compare_f32(0.0f,strength)==SSX3_NUM_GREATER)strength=0.0f;
  (void)ssx3_native_controller_set_motor_strength(controller,motor,strength);
 }
 return 0;
}
