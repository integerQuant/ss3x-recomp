#include "physics/control/button_animation.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "player/physics/step_time.h"
#include "player/animation/initial_animation.h"
#include "frontend/animation/owner.h"
#include "player/animation/process.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static int category(const struct ssx3_player_reset_services *s,const struct ssx3_menu_animation_owner *a,unsigned list,uint32_t *out)
{return ssx3_animation_process_category(s->animations,a,list,out)?0:EINVAL;}
static int select_masked(struct ssx3_player *p,const struct ssx3_player_reset_services *s,uint32_t selection,uint8_t restart)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;uint64_t mask=p->load_prefix.binding.full_upper;
 a->mask[0]=(uint32_t)mask;a->mask[1]=(uint32_t)(mask>>32);
 int e=ssx3_player_initial_animation_select_restart(&p->load_prefix.animation,s->animations,s->catalog,s->random,
  p->load_prefix.character_mask,selection,restart,s->render_world->identity_transform);
 a->mask[0]=a->mask[1]=UINT32_MAX;return e;
}
/*20D7F0(0,.1): this base list and the list1 playback rate are distinct. */
static int fade_base(struct ssx3_menu_animation_owner *a)
{
 if(!a->lists[1].head)return ENODATA;
 a->lists[1].head->transform_parameter=UINT32_C(0x3f800000);
 for(struct ssx3_menu_animation_node *n=a->lists[0].head;n;n=n->next){
  struct ssx3_menu_animation_modifier **link=&n->modifiers;
  while(*link){if((*link)->is_filter&&(*link)->key==63u){struct ssx3_menu_animation_modifier *old=*link;*link=old->next;free(old);break;}link=&(*link)->next;}
  if(!ssx3_native_float_equal(n->target_gain,0.0f)||ssx3_native_float_equal(n->transition_remaining,0.0f)||
   ssx3_native_original_compare_f32(n->transition_remaining,0.1f)==SSX3_NUM_GREATER)n->transition_remaining=0.1f;
  n->target_gain=0.0f;n->transition_removes=1;
 }
 a->current[0]=0x1b6u;return 0;
}
static void facing(struct ssx3_player *p,const struct ssx3_render_world *w,int reverse)
{
 if(reverse)ssx3_native_sse_sub4(p->reset.vector_3a0,w->zero_vector,p->transform);
 else memcpy(p->reset.vector_3a0,p->transform,sizeof p->reset.vector_3a0);
}
int ssx3_player_update_button_animation_outcome(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 uint8_t first,uint8_t second,int *active,int *selected)
{
 if(!active||!selected)return EINVAL;*active=0;*selected=0;
 if(!p||!s||!p->physics.constructed||p->load_state!=7)return EINVAL;
 if(p->reset.failure)return p->reset.failure;if(p->physics.input_failure)return p->physics.input_failure;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!a->lists||!s->animations||!s->catalog||!s->random||!s->render_world)return ENODATA;
 uint32_t kind;int e=category(s,a,1,&kind);if(e)goto failed;
 if(kind==3){
  struct ssx3_menu_animation_node *n=a->lists[1].head;if(!n){e=ENODATA;goto failed;}
  if(first&&second){
   if((n->event_active&n->event_new)&UINT64_C(4)){
    n->transform_parameter=0;
    e=select_masked(p,s,0x145u,0);if(e)goto failed;*selected=1;
    n=a->lists[1].head;struct ssx3_menu_animation_node *base=a->lists[0].head;
    if(!n||!base){e=ENODATA;goto failed;}
    float gain=n->gain,target=n->target_gain,duration=n->transition_remaining;
    base->gain=base->target_gain=gain;
    if(!ssx3_native_float_equal(duration,0.0f)){base->target_gain=target;base->transition_remaining=duration;base->transition_removes=0;}
   }
  }else {e=fade_base(a);if(e)goto failed;}
 }
 e=category(s,a,1,&kind);if(e)goto failed;
 if(kind==13){
  struct ssx3_menu_animation_node *n=a->lists[1].head;if(!n){e=ENODATA;goto failed;}
  uint32_t selection=a->current[1];int was_first=selection==0x144u-p->current_stance;
  if((!first&&second&&!was_first)||(first&&!second&&was_first)){
   if((n->event_active&n->event_new)&UINT64_C(4)){
    n->transform_parameter=0;e=select_masked(p,s,selection==0x143u?0x146u:0x147u,0);if(e)goto failed;*selected=1;
   }
   uint32_t base_kind;e=category(s,a,0,&base_kind);if(e)goto failed;
   if(base_kind==13){
    struct ssx3_player_step_time timing;e=ssx3_player_step_time_read(s,&timing);if(e)goto failed;
    float interval=timing.rate==60?0x1.111112p-6f:timing.seconds;
    float step=ssx3_native_original_mul_div_f32(p->reset.value_36c,interval,1.5f);
    p->effect_intensity_3b0=ssx3_player_channel_approach(p->effect_intensity_3b0,1.0f,step);
    struct ssx3_menu_animation_node *base=a->lists[0].head;if(!base){e=ENODATA;goto failed;}
    base->gain=base->target_gain=p->effect_intensity_3b0;
   }
   facing(p,s->render_world,was_first);
  }else {e=fade_base(a);if(e)goto failed;}
 }
 if(first&&second){
  e=category(s,a,1,&kind);if(e)goto failed;
  struct ssx3_menu_animation_node *n=a->lists[1].head;
  if(kind==13){if(!n){e=ENODATA;goto failed;}
   if((n->event_active&UINT64_C(1))&&!(n->event_active&UINT64_C(2))){*active=1;return 0;}}
  e=category(s,a,1,&kind);if(e)goto failed;
  if(kind==3){if(!n){e=ENODATA;goto failed;}if(!(n->event_active&UINT64_C(2))){*active=1;return 0;}}
  e=select_masked(p,s,0x142u,1);if(e)goto failed;*selected=1;p->effect_intensity_3b0=0.0f;
 }else if(first||second){
  e=category(s,a,1,&kind);if(e)goto failed;
  struct ssx3_menu_animation_node *n=a->lists[1].head;
  if(kind==3){if(!n){e=ENODATA;goto failed;}if(n->event_active&UINT64_C(1)){*active=1;return 0;}}
  e=category(s,a,1,&kind);if(e)goto failed;
  if(kind==13){if(!n){e=ENODATA;goto failed;}if(!(n->event_active&UINT64_C(2))){*active=1;return 0;}}
  facing(p,s->render_world,first!=0);
  uint32_t selection=first?0x144u-p->current_stance:0x143u+p->current_stance;
  e=select_masked(p,s,selection,1);if(e)goto failed;*selected=1;p->effect_intensity_3b0=0.0f;
 }
 e=category(s,a,1,&kind);if(e)goto failed;
 if(kind==3||kind==13){*active=1;return 0;}
 return 0;
failed:p->physics.input_failure=e;return e;
}

int ssx3_player_update_button_animation(struct ssx3_player *p,const struct ssx3_player_reset_services *s,
 uint8_t first,uint8_t second,int *active)
{int selected=0;return ssx3_player_update_button_animation_outcome(p,s,first,second,active,&selected);}
