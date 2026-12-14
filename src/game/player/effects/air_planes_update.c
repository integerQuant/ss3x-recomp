#include "player/effects/air_planes.h"
#include "player/effects/air_streamer.h"
#include "player/state/owner.h"
#include "player/effects/effect_vectors.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <xmmintrin.h>

/* 150740: even if the Physics mode is not 1, the active effect-vector
 * publication precedes the mode test and count reset. */
int ssx3_player_air_planes_update(struct ssx3_player_air_planes *o,struct ssx3_player *p,const struct ssx3_player_air_tuning *t)
{
 if(!o||!p||!t)return EINVAL;
 if(!t->force_37a18c&&ssx3_native_original_compare_f32(p->air_stream_intensity,0.0f)!=SSX3_NUM_GREATER){o->count=0;return 0;}
 const float direction[4]={0,0,1,0},size[3]={2,2,2};
 ssx3_player_effect_vectors_set_second(&p->physics.effect_vectors,1);
 int e=ssx3_player_effect_vectors_append(&p->physics.effect_vectors,direction,size);if(e)return e;
 if(p->physics.mode!=1){o->count=0;return 0;}
 if(!p->scene_lifetime)return ENODATA;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 int32_t bone=p->load_prefix.binding.board_child;
 if(!scene||!scene->pose_current||bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 if(o->cursor<0||o->cursor>=3||o->count<0||o->count>3)return ERANGE;
 o->cursor=(o->cursor+2)%3;if(++o->count>3)o->count=3;
 const float *matrix=scene->pose_current[bone];
 __m128 center=_mm_loadu_ps(matrix+12),side=_mm_loadu_ps(matrix+8),front=_mm_loadu_ps(matrix);
 __m128 endpoint=_mm_mul_ps(side,_mm_set1_ps(12.0f));
 _mm_storeu_ps(o->endpoints[0],_mm_sub_ps(center,endpoint));
 _mm_storeu_ps(o->endpoints[1],_mm_add_ps(center,endpoint));
 side=_mm_mul_ps(side,_mm_set1_ps(18.0f));front=_mm_mul_ps(front,_mm_set1_ps(70.0f));
 __m128 plus=_mm_add_ps(center,front),minus=_mm_sub_ps(center,front);
 _mm_storeu_ps(o->quads[o->cursor][0],_mm_sub_ps(plus,side));
 _mm_storeu_ps(o->quads[o->cursor][1],_mm_add_ps(plus,side));
 _mm_storeu_ps(o->quads[o->cursor][2],_mm_add_ps(minus,side));
 _mm_storeu_ps(o->quads[o->cursor][3],_mm_sub_ps(minus,side));
 return 0;
}
