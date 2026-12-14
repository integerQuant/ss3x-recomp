#include "player/spray/spray.h"
#include "player/spray/spray_internal.h"
#include "player/state/owner.h"
#include "player/effects/attached_effects.h"
#include "frontend/scenes/particles.h"
#include "physics/world/surface_properties.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include <errno.h>
#include <xmmintrin.h>
/* 141DC0: snow surface plume, including inactive track publication. */
int ssx3_player_spray_writer0(struct ssx3_player_spray *s,const struct ssx3_player *p,
 const struct ssx3_surface_properties *surface,struct ssx3_render_world *w)
{
 if(!s||!p||!surface||!w||!s->preset)return EINVAL;
 if(!s->tracks_active||ssx3_native_original_compare_f32(s->abs_speed,0x1.bc71c8p+7f)!=SSX3_NUM_GREATER||!surface->word58)
  return ssx3_game_derived_particle_update(&s->emitter[0],s->board_position,NULL,NULL,0,0x1.111112p-6f);
 struct ssx3_menu_particle_collection *collection=p->attached_effects.collection;
 if(!collection)return ENODATA;
 if(collection->special_attachment_active)
  return ssx3_game_derived_particle_update(&s->emitter[0],s->board_position,NULL,NULL,0,0x1.111112p-6f);
 float point[4],velocity[4];
 _mm_storeu_ps(point,_mm_add_ps(_mm_loadu_ps(s->board_position),_mm_mul_ps(_mm_loadu_ps(s->basis1),_mm_set1_ps(15.0f))));
 ssx3_player_spray_scatter(s,w,point);
 __m128 norm=_mm_loadu_ps(p->surface_normal);
 __m128 v=_mm_add_ps(_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(s->preset[0].extra[0])),
  _mm_mul_ps(norm,_mm_set1_ps(s->preset[0].extra[1])));
 __m128 add=_mm_mul_ps(norm,_mm_set1_ps(s->preset[0].extra[2]));
 add=_mm_mul_ps(add,_mm_set1_ps(s->abs_speed));
 _mm_storeu_ps(velocity,_mm_add_ps(v,add));
 return ssx3_game_derived_particle_update(&s->emitter[0],point,velocity,s->rider_color,1,0x1.111112p-6f);
}
