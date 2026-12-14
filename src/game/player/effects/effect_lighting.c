#include "player/effects/effect_lighting.h"
#include "player/effects/effect_vectors.h"
#include "scene/mesh/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "scene/lighting/accumulate.h"
#include <errno.h>
int ssx3_player_effect_vectors_apply_lighting(const struct ssx3_player_effect_vectors *v,
 struct ssx3_quadratic_lighting *lighting)
{
 if(!v||!lighting)return EINVAL;
 for(unsigned lane=0;lane<3;lane++)
  lighting->constant[lane]=ssx3_native_original_add_f32(v->accumulated[lane],lighting->constant[lane]);
 if(v->count<=0)return 0;
 if(v->count>5)return ERANGE;
 for(int32_t i=0;i<v->count;i++)
  ssx3_scene_light_accumulate(lighting,v->sizes[i],1.0f,v->vectors[i]);
 return 0;
}
