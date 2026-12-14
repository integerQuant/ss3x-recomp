#include "services/modes/game_state_fade.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
void ssx3_native_game_state_fade_construct(struct ssx3_native_game_state_fade *fade)
{fade->phase=0.2f;fade->stopping=0;}
int ssx3_native_game_state_fade_request_stop(struct ssx3_native_game_state_fade *fade)
{
 /* The original fetches phase before publishing the byte. */
 float phase;memcpy(&phase,&fade->phase,sizeof phase);fade->stopping=1;
 int comparison=ssx3_native_original_compare_f32(phase,0.2f);
 return comparison==SSX3_NUM_EQUAL||comparison==SSX3_NUM_GREATER;
}
void ssx3_native_game_state_fade_update(struct ssx3_native_game_state_fade *fade)
{
 const float step=0x1.111112p-6f; /* Original stored F32 0x3c888889. */
 if(fade->stopping){fade->phase=ssx3_native_original_add_f32(fade->phase,step);return;}
 float next=ssx3_native_original_sub_f32(fade->phase,step);fade->phase=next;
 int comparison=ssx3_native_original_compare_f32(next,0.0f);
 if(comparison==SSX3_NUM_LESS)fade->phase=0.0f;
}
