#include "native_game_derived_particle.h"
#include "native_menu_particles.h"
#include "native_renderer_internal.h"
#include "native_renderer_owner.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static void release_tracks(struct ssx3_menu_particle_effect *effect)
{
 struct ssx3_game_derived_particle *d=effect->derived_owner;
 free(d->extra_track);d->extra_track=NULL;
 ssx3_menu_particle_effect_release_base_tracks(effect);
}
static int allocate_tracks(struct ssx3_menu_particle_effect *effect)
{
 struct ssx3_game_derived_particle *d=effect->derived_owner;
 if(!ssx3_menu_particle_effect_allocate_base_tracks(effect))return 0;
 d->extra_track=malloc((size_t)effect->track_count*sizeof *d->extra_track);
 return d->extra_track!=NULL;
}
static int reset_tracks(struct ssx3_menu_particle_effect *effect,const float initial[4])
{
 struct ssx3_game_derived_particle *d=effect->derived_owner;
 if(!ssx3_menu_particle_effect_reset_base_tracks(effect,initial))return 0;
 if(effect->track_count>0&&!d->extra_track)return 0;
 /* 1C8E80 copies 37E0A0 (the actual zero vector). */
 for(int32_t i=0;i<effect->track_count;i++)memset(d->extra_track[i],0,4*sizeof(float));
 return 1;
}
static int destroy(struct ssx3_menu_particle_effect **slot)
{
 if(!slot||!*slot)return 1;
 struct ssx3_game_derived_particle *d=(*slot)->derived_owner;
 free(d->extra_track);d->extra_track=NULL;
 return ssx3_menu_particle_effect_ops.destroy(slot);
}
static const struct ssx3_menu_particle_effect_ops ops={
 .destroy=destroy,.release_tracks=release_tracks,.allocate_tracks=allocate_tracks,.reset_tracks=reset_tracks};
int ssx3_game_derived_particle_open(struct ssx3_game_derived_particle *d)
{
 if(!d||d->base||d->extra_track)return EINVAL;
 if(!ssx3_menu_particle_effect_create(&d->base))return ENOMEM;
 d->base->derived_owner=d;d->base->ops=&ops;return 0;
}
int ssx3_game_derived_particle_open_static(struct ssx3_game_derived_particle *d)
{int e=ssx3_game_derived_particle_open(d);if(!e)d->base->curve.random_cursor=0;return e;}
int ssx3_game_derived_particle_create(struct ssx3_game_derived_particle **slot)
{
 if(!slot||*slot)return EINVAL;
 struct ssx3_game_derived_particle *d=calloc(1,sizeof *d);if(!d)return ENOMEM;
 int e=ssx3_game_derived_particle_open(d);if(e){free(d);return e;}
 *slot=d;return 0;
}
int ssx3_game_derived_particle_destroy(struct ssx3_game_derived_particle **slot)
{
 if(!slot)return EINVAL;if(!*slot)return 0;
 int e=ssx3_game_derived_particle_close(*slot);if(e)return e;
 free(*slot);*slot=NULL;return 0;
}
int ssx3_game_derived_particle_close(struct ssx3_game_derived_particle *d)
{
 if(!d)return EINVAL;
 if(d->base&&!d->base->ops->destroy(&d->base))return EBUSY;
 return 0;
}
int ssx3_game_derived_particle_update(struct ssx3_game_derived_particle *d,
 const float *first,const float *second,const float *third,uint8_t active,float elapsed)
{
 if(!d||!d->base)return EINVAL;
 struct ssx3_menu_particle_effect *e=d->base;
 if(e->track_count<=0||e->track_cursor<0||e->track_cursor>=e->track_count||
    (size_t)e->track_count>e->track_capacity||!d->extra_track)return EINVAL;
 if(third)memmove(e->previous_third,third,4*sizeof(float));
 memcpy(d->extra_track[e->track_cursor],e->previous_third,4*sizeof(float));
 return ssx3_menu_particle_effect_update(e,first,second,active,elapsed)?0:EIO;
}
int ssx3_game_derived_particle_draw(struct ssx3_game_derived_particle *d,int32_t priority,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,const struct ssx3_menu_particle_modes *modes)
{
 if(!d||!d->base||!r||!banks)return EINVAL;
 struct ssx3_menu_particle_effect *e=d->base;
 if(!e->enabled||!e->active_entries)return 0;
 uint32_t bits=(uint32_t)ssx3_float_to_game_int(e->texture_frame)+(uint32_t)e->texture_selector_base;
 int32_t index;memcpy(&index,&bits,sizeof index);
 if(index<0||index>=SSX3_EFFECT_ASSET_COUNT||!r->effect_assets){ssx3_renderer_native_fail(r);return EINVAL;}
 int32_t selector=r->effect_assets->selectors[index];if(selector<0)return 0;
 if(!modes||!modes->values||e->raster_mode<0||(size_t)e->raster_mode>=modes->count){ssx3_renderer_native_fail(r);return EINVAL;}
 e->state.raster=(e->state.raster&~0x7cu)|((modes->values[e->raster_mode]<<2)&0x7cu);
 e->state.sort_mode=(e->state.sort_mode&0x03ffffffu)|((uint32_t)priority<<26);
 e->state.texture_id[0]=(int16_t)(uint16_t)selector;
 if(!r->owner||!ssx3_renderer_state_scope_available(r)){ssx3_renderer_native_fail(r);return EINVAL;}
 struct ssx3_render_state *state=r->current_draw_state;state[1]=state[0];r->current_draw_state=state+1;
 *r->current_draw_state=e->state;
 ssx3_renderer_produce_animated_color_tracks_gpu(r,banks,d);
 --r->current_draw_state;
 return ssx3_renderer_has_error(r)?EIO:0;
}
