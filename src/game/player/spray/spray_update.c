#include "player/spray/spray.h"
#include "player/spray/spray_internal.h"
#include "player/state/owner.h"
#include "frontend/scenes/particles.h"
#include "physics/world/surface_properties.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include <errno.h>
/* 143760: configuration, position and impact setup followed by the exact
 * source emitter gates. Errors retain preceding effects for parent abort. */
int ssx3_player_spray_update(struct ssx3_player_spray *s,const struct ssx3_player *p,
 struct ssx3_renderer *r,const struct ssx3_animation_process *a,const struct ssx3_player_spray_tuning *t,
 const struct ssx3_surface_properties_cache *surfaces,const struct ssx3_game_splash_views *views,
 const struct ssx3_splash_tuning *splash,const struct ssx3_player_process *process)
{
 if(!s||!p||!r||!r->owner||!r->owner->world||!t||!surfaces||!surfaces->rows||!process||s->constructed!=10)return EINVAL;
 int e=ssx3_player_spray_prepare(s,p,r,surfaces);if(e)return e;
 if(p->surface_material_index<0||p->surface_material_index>=SSX3_SURFACE_PROPERTY_COUNT)return ERANGE;
 const struct ssx3_surface_properties *surface=&surfaces->rows[p->surface_material_index];
 struct ssx3_render_world *world=r->owner->world;
 for(unsigned i=0;i<10;i++)if(!s->emitter[i].base)return ENODATA;
 if(s->emitter[1].base->enabled){e=ssx3_player_spray_writer12(s,p,surface,world,process);if(e)return e;}
 if(s->emitter[3].base->enabled){e=ssx3_player_spray_writer3(s,p,surface,world,process);if(e)return e;}
 if(s->emitter[0].base->enabled){e=ssx3_player_spray_writer0(s,p,surface,world);if(e)return e;}
 if(s->emitter[4].base->enabled){e=ssx3_player_spray_writer4(s,p,a,world,t);if(e)return e;}
 if(s->emitter[5].base->enabled){e=ssx3_player_spray_writer56(s,p,surface,world,views,splash,t);if(e)return e;}
 if(s->emitter[7].base->enabled){e=ssx3_player_spray_writer7(s,p,surface,world,process,t);if(e)return e;}
 if(s->emitter[9].base->enabled){e=ssx3_player_spray_writer9(s,p,t);if(e)return e;}
 if(s->emitter[8].base->enabled){e=ssx3_player_spray_writer8(s,p,surface,world);if(e)return e;}
 return 0;
}
