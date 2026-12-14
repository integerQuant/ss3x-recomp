#include "player/spray/spray.h"
#include "frontend/scenes/particles.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_lifetime.h"
#include "scene/mesh/hierarchy_asset.h"
#include "physics/world/surface_properties.h"
#include "player/effects/effect_process.h"
#include "player/animation/process.h"
#include "frontend/animation/owner.h"
#include <limits.h>
#include <xmmintrin.h>
#include "player/state/owner.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "player/spray/spray_internal.h"
void ssx3_player_spray_tuning_initialize(struct ssx3_player_spray_tuning *t)
{
 memset(t,0,sizeof *t);t->timer_scale=2.0f;
 t->parameter_1928=1100; t->parameter_192c=0x1.99999ap-1f; t->parameter_1930=200;
 t->parameter_1934=0x1.333334p-2f; t->parameter_1938=1200; t->parameter_193c=500;
 t->parameter_1940=.75f; t->parameter_1944=0x1.ae147ap-1f; t->parameter_1948=0x1.99999ap-5f;
 t->parameter_194c=-0x1.99999ap-5f; t->parameter_1950=1.5f; t->parameter_1954=.5f;
 t->parameter_1958=-0x1.99999ap-3f; t->parameter_195c=0x1.99999ap-1f;
 t->parameter_1960=150; t->parameter_1964=0x1.333334p-2f;
#include "player/spray/spray_defaults.inc"
}
static int configure_one(struct ssx3_player_spray *s,unsigned i,struct ssx3_renderer *r)
{
 struct ssx3_render_world *w=r->owner->world;
 struct ssx3_menu_particle_effect *e=s->emitter[i].base;
 struct ssx3_particle_curve_preset *p=&s->preset[i].curve;
 p->vectors.motion_divisor=p->scale;
 float selector;memcpy(&selector,&e->curve.random_cursor,sizeof selector);
 return ssx3_menu_particle_effect_configure(e,p,selector,w->identity_matrix,w->zero_vector,
  &r->globals->default_state,&w->random)?0:EIO;
}
int ssx3_player_spray_configure_all(struct ssx3_player_spray *s,struct ssx3_renderer *r)
{
 if(!s||!s->preset||s->constructed!=10||!r||!r->owner||!r->owner->world||!r->globals)return EINVAL;
 for(unsigned i=0;i<10;i++){int e=configure_one(s,i,r);if(e)return e;}
 s->dirty=0;return 0;
}
int ssx3_player_spray_impact(struct ssx3_player_spray *s,const struct ssx3_player *p,
 const float point[4],const float normal[4],float strength,int32_t material,int32_t flag,int *accepted)
{
 if(!accepted)return EINVAL;*accepted=0;
 if(!s||!p||!point||!normal||s!=&p->physics.effects.spray||s->constructed!=10)return EINVAL;
 __m128 delta=_mm_sub_ps(_mm_loadu_ps(s->impact_point),_mm_loadu_ps(point));
 __m128 square=_mm_mul_ps(delta,delta);
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0xb1));
 square=_mm_add_ps(square,_mm_shuffle_ps(square,square,0x4e));
 float distance=_mm_cvtss_f32(_mm_sqrt_ps(square));
 uint32_t bits;memcpy(&bits,&strength,4);bits&=0x7fffffffu;memcpy(&strength,&bits,4);
 if(ssx3_native_original_compare_f32(strength,s->maximum)!=SSX3_NUM_GREATER)return 0;
 float threshold=s->human?100.0f:180.0f;
 if(ssx3_native_original_compare_f32(distance,threshold)!=SSX3_NUM_GREATER&&
    !(p->effect_owner_active&&!p->effect_flag_a87&&p->effect_flag_aac&&p->effect_flag_aad))return 0;
 s->maximum=flag?strength:ssx3_native_original_add_f32(strength,strength);
 memcpy(s->impact_point,point,sizeof s->impact_point);memcpy(s->impact_normal,normal,sizeof s->impact_normal);
 s->impact_material=material;s->impact_flag=flag;*accepted=1;return 0;
}
int ssx3_player_spray_close(struct ssx3_player_spray *s)
{
 if(!s)return EINVAL;
 while(s->constructed){int e=ssx3_game_derived_particle_close(&s->emitter[s->constructed-1]);if(e)return e;--s->constructed;}
 free(s->preset);s->preset=NULL;free(s->bone_indices);s->bone_indices=NULL;return 0;
}
/* 143500 changes the actual two presets and immediately reconfigures them. */
static int configure_human(struct ssx3_player_spray *s,const struct ssx3_player_spray_tuning *t,
 int human,struct ssx3_renderer *r)
{
 s->human=human!=0;
 struct ssx3_particle_curve_preset *a=&s->preset[5].curve,*b=&s->preset[6].curve;
 const struct ssx3_particle_curve_preset *x=&t->preset[5].curve,*y=&t->preset[6].curve;
 a->radius_center=human?x->radius_center:ssx3_native_original_mul_f32(x->radius_center,.45f);
 a->radius_end=human?x->radius_end:ssx3_native_original_mul_f32(x->radius_end,.2f);
 a->radius=human?x->radius:ssx3_native_original_mul_f32(x->radius,.45f);
 b->radius_center=human?y->radius_center:ssx3_native_original_mul_f32(y->radius_center,.65f);
 b->radius_end=human?y->radius_end:ssx3_native_original_mul_f32(y->radius_end,.4f);
 b->radius=human?y->radius:ssx3_native_original_mul_f32(y->radius,.65f);
 int error=configure_one(s,5,r);return error?error:configure_one(s,6,r);
}
/* 143360: branch selection follows the live Player +860 and +A84 values. */
void ssx3_player_spray_select_emitters(struct ssx3_player_spray *s,int32_t selection,int active)
{
 s->previous_bone=selection;
 uint8_t *v[10];for(unsigned i=0;i<10;i++)v[i]=&s->emitter[i].base->enabled;
 if(selection==0){
  *v[5]=*v[6]=*v[0]=1;*v[4]=(uint8_t)(s->human||active);
  *v[1]=*v[2]=*v[3]=*v[7]=*v[8]=*v[9]=s->human;
 }else if(selection==1){
  *v[5]=*v[6]=*v[0]=1;*v[1]=*v[2]=*v[3]=*v[7]=*v[8]=s->human;
  *v[4]=*v[9]=0;
 }else{
  *v[5]=1;*v[6]=s->human;*v[0]=*v[1]=*v[2]=*v[3]=*v[4]=*v[7]=*v[8]=*v[9]=0;
 }
}
/* Construct and reset take the actual live Player +840, +860 and +A84
 * values. Their Player producers must be joined before this owner is used. */
int ssx3_player_spray_reset(struct ssx3_player_spray *s,const struct ssx3_player_spray_tuning *t,
 struct ssx3_renderer *r,const struct ssx3_player *p)
{
 if(!s||!t||!r||!p||!s->preset||s->constructed!=10)return EINVAL;
 for(unsigned i=0;i<4;i++)s->rider_color[i]=1;
 s->value_1c=0;s->previous_speed=0;s->timer_10=0;s->value_28=0;
 s->phase_130=.5f;s->bound=0;s->bone_cursor=0;s->maximum=0;s->direction_13c=0;
 if(s->human!=(p->local_human_index>=0)){
  int error=configure_human(s,t,p->local_human_index>=0,r);if(error)return error;
 }
 ssx3_player_spray_select_emitters(s,p->effect_distance_class,p->effect_owner_active);return 0;
}
int ssx3_player_spray_construct(struct ssx3_player_spray *s,const struct ssx3_player_spray_tuning *t,
 struct ssx3_renderer *r,const struct ssx3_player *p)
{
 if(!s||!t||!r||!p||!r->owner||!r->owner->world||!r->globals||s->constructed||s->preset||s->bone_indices)return EINVAL;
 s->baseline=50;s->initial_flag=1;s->dirty=1;s->maximum=0;s->impact_material=0;
 s->value_1c=0;s->emission_accumulator=0;s->toggle_elapsed=0;s->toggle_period=0;s->toggle_active=0;
 for(unsigned i=0;i<10;i++){
  int error=ssx3_game_derived_particle_open(&s->emitter[i]);if(error)return error;
  ++s->constructed;
 }
 s->preset=malloc(sizeof t->preset);if(!s->preset)return ENOMEM;
 memcpy(s->preset,t->preset,sizeof t->preset);
 s->emitter[5].base->owner_active=1;
 s->bone_indices=malloc(30*sizeof *s->bone_indices);if(!s->bone_indices)return ENOMEM;
 int error=configure_human(s,t,p->local_human_index>=0,r);if(error)return error;
 error=ssx3_player_spray_configure_all(s,r);if(error)return error;
 return ssx3_player_spray_reset(s,t,r,p);
}

void ssx3_player_distance_tuning_initialize(struct ssx3_player_distance_tuning *t)
{t->near_limit=6;t->far_limit=10;}
void ssx3_splash_tuning_initialize(struct ssx3_splash_tuning *t)
{t->radius=450;t->threshold=105;t->state_threshold=1;t->scale=0x1.19999ap+0f;}
