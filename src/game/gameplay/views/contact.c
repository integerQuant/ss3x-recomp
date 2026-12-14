#include "gameplay/views/contact.h"
#include "player/state/owner.h"
#include "physics/contacts/contact_physics.h"
#include "frontend/scenes/direction.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <xmmintrin.h>
static __m128 square_sum(__m128 v)
{
 __m128 a=_mm_mul_ps(v,v),b=_mm_shuffle_ps(a,a,0xb1);
 a=_mm_add_ps(a,b);b=_mm_shuffle_ps(a,a,0x4e);return _mm_add_ps(a,b);
}
int ssx3_game_view_target_contact_state(const struct ssx3_game_view_target *target,int *out)
{
 if(!target||!target->player||!target->player->contact_physics||!out)return EINVAL;
 int32_t state=target->player->contact_physics->state;
 *out=state==1||state==3;return 0;
}
int ssx3_game_view_target_contact_angle(const struct ssx3_game_view_target *target,
 const float process_vector[4],float *out)
{
 if(!target||!target->player||!target->player->contact_physics||!process_vector||!out)return EINVAL;
 const struct ssx3_player_contact_physics *p=target->player->contact_physics;
 float axis_length=_mm_cvtss_f32(square_sum(_mm_loadu_ps(p->axis)));
 if(ssx3_native_original_compare_f32(axis_length,0.0f)!=SSX3_NUM_GREATER){*out=0.0f;return 0;}
 float origin_length=_mm_cvtss_f32(square_sum(_mm_loadu_ps(p->origin)));
 if(ssx3_native_original_compare_f32(origin_length,0.0f)!=SSX3_NUM_GREATER){*out=0.0f;return 0;}
 float difference[4];_mm_storeu_ps(difference,_mm_sub_ps(_mm_loadu_ps(process_vector),_mm_loadu_ps(p->origin)));
 *out=ssx3_menu_direction_angle_between(p->axis,difference);return 0;
}
