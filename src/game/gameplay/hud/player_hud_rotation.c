#include "gameplay/hud/player_hud_rotation.h"
#include "player/physics/physics.h"
#include "player/state/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include <stdint.h>
#include <string.h>
static float magnitude(float value)
{uint32_t bits;memcpy(&bits,&value,4);bits&=UINT32_C(0x7fffffff);memcpy(&value,&bits,4);return value;}
/* 3AC10 reads the two actual animation channels after its vbtable adjustment. */
float ssx3_player_hud_jump_input(const struct ssx3_player *p,uint8_t *neutral)
{
 float a=p->channels[SSX3_PLAYER_ANIMATION_320].current;
 float b=p->channels[SSX3_PLAYER_ANIMATION_314].current;
 if(ssx3_native_original_compare_f32(magnitude(a),0x1.99999ap-4f)==SSX3_NUM_LESS)a=0.0f;
 if(ssx3_native_original_compare_f32(magnitude(b),0x1.99999ap-4f)==SSX3_NUM_LESS)b=0.0f;
 *neutral=(uint8_t)(ssx3_native_float_equal(a,0.0f)&&ssx3_native_float_equal(b,0.0f));
 return *neutral?0.0f:ssx3_action_atan2(a,b);
}
/* 3C3A0: each unordered input takes the source zero sign, not +1. */
float ssx3_player_hud_rotation_direction(const struct ssx3_player_rotation_pose *r,uint8_t *neutral)
{
 enum ssx3_numeric_order a=ssx3_native_original_compare_f32(r->angle_history[0],0.0f);
 enum ssx3_numeric_order b=ssx3_native_original_compare_f32(r->angle_history[1],0.0f);
 float first=a==SSX3_NUM_LESS?-1.0f:a==SSX3_NUM_GREATER?1.0f:0.0f;
 float second=b==SSX3_NUM_LESS?-1.0f:b==SSX3_NUM_GREATER?1.0f:0.0f;
 *neutral=(uint8_t)(first==0.0f&&second==0.0f);
 return *neutral?0.0f:ssx3_action_atan2(first,second);
}
/* 3C470 compares the sentinel by bits before loading the float. */
float ssx3_player_hud_rotation_input(const struct ssx3_player_rotation_pose *r,uint8_t *neutral)
{
 uint32_t bits;memcpy(&bits,&r->next_time,4);*neutral=(uint8_t)(bits==UINT32_C(0x7149f2ca));
 return *neutral?0.0f:r->next_time;
}
/* 3C4A0 and 3C540 retain source stored intermediates and unordered branches. */
float ssx3_player_hud_rotation_primary(const struct ssx3_player_rotation_pose *r)
{
 float a=magnitude(ssx3_action_wrap_angle(r->angle_history[0]));
 a=ssx3_native_original_mul_f32(a,0x1.45f306p-2f);
 a=ssx3_native_original_sub_f32(a,0.5f);
 if(ssx3_native_original_compare_f32(a,0.0f)==SSX3_NUM_LESS)a=0.0f;
 return ssx3_native_original_add_f32(a,a);
}
float ssx3_player_hud_rotation_secondary(const struct ssx3_player_rotation_pose *r)
{
 float a=magnitude(ssx3_action_wrap_angle(r->angle_history[1]));
 a=ssx3_native_original_mul_f32(a,0x1.45f306p-1f);
 if(ssx3_native_original_compare_f32(a,1.0f)==SSX3_NUM_GREATER)a=ssx3_native_original_sub_f32(2.0f,a);
 a=ssx3_native_original_sub_f32(a,0.25f);
 if(ssx3_native_original_compare_f32(a,0.0f)==SSX3_NUM_LESS)a=0.0f;
 return ssx3_native_original_mul_f32(a,0x1.555556p+0f);
}
