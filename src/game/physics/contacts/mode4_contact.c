#include "physics/contacts/mode4_contact.h"
#include "player/state/owner.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <xmmintrin.h>
static float dot(__m128 a,__m128 b)
{__m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));}
static __m128 cross(__m128 a,__m128 b)
{
 __m128 br=_mm_shuffle_ps(b,b,0xc9);
 __m128 x=_mm_mul_ps(a,br);x=_mm_shuffle_ps(x,x,0xc9);
 return _mm_sub_ps(x,_mm_mul_ps(br,_mm_shuffle_ps(a,a,0xd2)));
}
static __m128 normalize(__m128 v,const struct ssx3_render_world *w)
{
 __m128 n=_mm_mul_ps(v,v);n=_mm_add_ps(n,_mm_shuffle_ps(n,n,0xb1));n=_mm_add_ps(n,_mm_shuffle_ps(n,n,0x4e));
 __m128 r=_mm_rsqrt_ps(n);__m128 s=_mm_sub_ps(_mm_loadu_ps(w->normalization_refinement),_mm_mul_ps(_mm_mul_ps(n,r),r));
 return _mm_mul_ps(_mm_mul_ps(_mm_mul_ps(s,r),_mm_loadu_ps(w->normalization_half)),v);
}
int ssx3_player_mode4_axis(const struct ssx3_player_mode4_contact *state,
 const struct ssx3_player *p,const struct ssx3_render_world *w,const float normal[4],float out[4])
{
 if(!state||!p||!w||!normal||!out)return EINVAL;
 float cosine,sine;if(!ssx3_native_original_sincos_f32(state->angle_10,&cosine,&sine))return EDOM;
 __m128 n=_mm_loadu_ps(normal),basis=_mm_loadu_ps(p->transform+8),axis;
 uint32_t bits;memcpy(&bits,&normal[2],4);bits&=0x7fffffffu;float z;memcpy(&z,&bits,4);
 if(ssx3_native_original_compare_f32(z,0x1.d70a3ep-1f)==SSX3_NUM_GREATER){
  __m128 tangent=normalize(cross(basis,n),w);
  axis=_mm_sub_ps(_mm_mul_ps(cross(n,tangent),_mm_set1_ps(cosine)),_mm_mul_ps(tangent,_mm_set1_ps(sine)));
 }else{
  axis=normalize(_mm_sub_ps(_mm_loadu_ps(w->unit_axes[2]),_mm_mul_ps(n,_mm_set1_ps(normal[2]))),w);
  if(ssx3_native_original_compare_f32(dot(axis,basis),0.0f)==SSX3_NUM_LESS)
   axis=_mm_mul_ps(axis,_mm_set1_ps(-1.0f));
 }
 _mm_storeu_ps(out,axis);return 0;
}
int ssx3_player_mode4_contact_normal(struct ssx3_player_mode4_contact *state,
 const struct ssx3_player *p,const struct ssx3_render_world *w,const float normal[4])
{
 if(!state||!p||!w||!normal)return EINVAL;
 float computed[4];int e=ssx3_player_mode4_axis(state,p,w,normal,computed);if(e)return e;
 __m128 n=_mm_loadu_ps(normal),axis=_mm_loadu_ps(computed),first=_mm_loadu_ps(p->transform+4);
 float value=ssx3_action_atan2(dot(first,cross(axis,n)),dot(first,n));
 if(ssx3_native_original_compare_f32(value,-0x1.921fb6p-1f)==SSX3_NUM_LESS)value=-0x1.921fb6p-1f;
 else if(ssx3_native_original_compare_f32(value,0x1.921fb6p-1f)==SSX3_NUM_GREATER)value=0x1.921fb6p-1f;
 state->result_1c=value;return 0;
}

/* 469E0: preserve the bent root before clearing its source channels. */
int ssx3_player_mode4_enter(struct ssx3_player_mode4_contact *state,struct ssx3_player *p,
 const struct ssx3_menu_mesh_scene *scene,const struct ssx3_render_world *w)
{
 if(!state||!p||!scene||!w)return EINVAL;
 float root[8];int e=ssx3_player_bent_root(p,scene,w,root);if(e)return e;
 memcpy(p->motion.position,root,16);memcpy(p->orientation,root+4,16);
 e=ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);if(e)return e;
 memset(&p->channels[SSX3_PLAYER_BEND_260],0,sizeof p->channels[0]);
 memset(&p->channels[SSX3_PLAYER_BEND_278],0,sizeof p->channels[0]);
 memset(&p->channels[SSX3_PLAYER_ROLL_2C0],0,sizeof p->channels[0]);
 state->angle_10=state->value_14=state->value_18=0.0f;p->rotation_348=0.0f;
 p->channels[SSX3_PLAYER_CHANNEL_9].target=0.0f;
 p->channels[SSX3_PLAYER_CHANNEL_9].step=0x1.99999cp-5f;
 state->flag_20=0;state->result_1c=0.0f;
 memcpy(state->position_30,p->motion.position,16);state->value_40=0;return 0;
}
/* 46CD0: channel's second target overwrites the first one in source order. */
int ssx3_player_mode4_exit(struct ssx3_player *p,float unused)
{
 (void)unused;if(!p)return EINVAL;
 struct ssx3_player_channel *c=&p->channels[SSX3_PLAYER_CHANNEL_9];
 c->target=-0.25f;c->current=-0.25f;c->step=0.0f;
 c->target=1.0f;c->step=0x1.111112p-5f;p->camera_flag_609=0;return 0;
}
