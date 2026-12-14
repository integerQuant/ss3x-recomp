#include "player/speech/speech_listener.h"
#include "gameplay/views/layout.h"
#include "services/game/game_camera.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <xmmintrin.h>
int ssx3_player_speech_listener(const struct ssx3_native_game_view_layout *views,const float position[4],float range,int32_t *result)
{
 if(!views||!position||!result)return EINVAL;
 if(views->closing)return EBUSY;
 if(views->construction_error)return views->construction_error;
 *result=-1;
 float scaled=ssx3_native_original_mul_f32(range,100.0f);
 float squared=ssx3_native_original_mul_f32(scaled,scaled);
 if(views->active_count>views->camera_count||views->active_count>2)return ERANGE;
 for(unsigned i=0;i<views->active_count;i++){
  if(!views->cameras[i])return ENODATA;
  __m128 v=_mm_sub_ps(_mm_loadu_ps(views->cameras[i]->position),_mm_loadu_ps(position));
  v=_mm_mul_ps(v,v);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
  v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
  float distance=_mm_cvtss_f32(v);
  if(ssx3_native_original_compare_f32(distance,squared)==SSX3_NUM_LESS){*result=(int32_t)i;return 0;}
 }
 return 0;
}
