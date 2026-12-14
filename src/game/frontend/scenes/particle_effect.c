#include "frontend/scenes/particles.h"
#include "frontend/scenes/particle_sample.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>
/* 1345D0 / 134AA0 -> 1CA8A0 -> 1C8AD0(1): each source effect owns the two
 * track allocations and finally the native effect object. */
static int destroy_effect(struct ssx3_menu_particle_effect **slot)
{
 if(!slot||!*slot)return 1;
 struct ssx3_menu_particle_effect *effect=*slot;
 free(effect->first_track);effect->first_track=NULL;
 free(effect->second_track);effect->second_track=NULL;
 effect->track_count=-1;effect->track_capacity=0;effect->tracks_active=0;
 free(effect);*slot=NULL;return 1;
}
const struct ssx3_menu_particle_effect_ops ssx3_menu_particle_effect_ops={.destroy=destroy_effect};
int ssx3_menu_particle_effect_create(struct ssx3_menu_particle_effect **out)
{
 if(!out||*out)return 0;
 struct ssx3_menu_particle_effect *effect=malloc(sizeof *effect);
 if(!effect)return 0;
 /* The native allocation itself supplies the source cursor bits. The raw
  * machine load precedes typed construction; no historical heap address or
  * invented seed is carried into the native object. */
 uint32_t initial_cursor;
 __asm__ volatile ("movl %1, %0" : "=r"(initial_cursor)
                   : "m"(effect->curve.random_cursor));
 effect->curve.random_cursor=initial_cursor;
 effect->ops=&ssx3_menu_particle_effect_ops;
 effect->derived_owner=NULL;
 effect->preset=NULL;effect->attachment_identifier=0;
 effect->manually_suppressed=0;effect->selection_phase=0.0f;
 effect->texture_frame_count=0;effect->texture_frame=0.0f;effect->texture_frame_rate=0.0f;
 effect->tracks_active=0;effect->enabled=1;
 effect->track_count=-1;effect->track_cursor=0;effect->track_capacity=0;
 effect->first_track=NULL;effect->second_track=NULL;effect->active_entries=0;
 effect->state.flags=effect->state.raster=effect->state.sort_mode=0;
 for(unsigned i=0;i<4;i++)effect->state.texture_id[i]=-1;
 effect->owner_active=0;
 *out=effect;return 1;
}

/* The asset owner establishes a positive signed track count before this
 * operation; source 1C33A0 subsequently divides and indexes by that count. */
int ssx3_menu_particle_effect_allocate_base_tracks(struct ssx3_menu_particle_effect *effect)
{
 if(!effect||effect->first_track||effect->second_track||effect->track_count<=0||
    (uint32_t)effect->track_count>UINT32_MAX/16u)return 0;
 size_t bytes=(size_t)(uint32_t)effect->track_count*16u;
 effect->first_track=malloc(bytes);
 effect->second_track=malloc(bytes);
 effect->track_capacity=(size_t)effect->track_count;
 return effect->first_track&&effect->second_track;
}
int ssx3_menu_particle_effect_allocate_tracks(struct ssx3_menu_particle_effect *effect)
{return effect&&effect->ops&&effect->ops->allocate_tracks?effect->ops->allocate_tracks(effect):ssx3_menu_particle_effect_allocate_base_tracks(effect);}
void ssx3_menu_particle_effect_release_base_tracks(struct ssx3_menu_particle_effect *effect)
{
 free(effect->first_track);effect->first_track=NULL;
 free(effect->second_track);effect->second_track=NULL;effect->track_capacity=0;
}
void ssx3_menu_particle_effect_release_tracks(struct ssx3_menu_particle_effect *effect)
{if(effect->ops&&effect->ops->release_tracks)effect->ops->release_tracks(effect);else ssx3_menu_particle_effect_release_base_tracks(effect);}

int ssx3_menu_particle_effect_reset_base_tracks(struct ssx3_menu_particle_effect *effect,
 const float process_initial[4])
{
 if(!effect)return 0;
 effect->track_cursor=0;
 if(effect->track_count<=0)return 1;
 if(!process_initial||!effect->first_track||!effect->second_track||
    (size_t)effect->track_count>effect->track_capacity)return 0;
 for(int32_t i=0;i<effect->track_count;i++) {
  memcpy(effect->first_track[i],process_initial,4*sizeof(float));
  memcpy(effect->second_track[i],process_initial,4*sizeof(float));
  effect->track_cursor=0;
  effect->active_entries=0;
 }
 return 1;
}
int ssx3_menu_particle_effect_reset_tracks(struct ssx3_menu_particle_effect *effect,const float initial[4])
{return effect&&effect->ops&&effect->ops->reset_tracks?effect->ops->reset_tracks(effect,initial):ssx3_menu_particle_effect_reset_base_tracks(effect,initial);}

/* 1C8BD0: source updates active count, saved vectors, current track pair,
 * cursor and texture phase in that order. */
int ssx3_menu_particle_effect_update(struct ssx3_menu_particle_effect *effect,
 const float *first,const float *second,uint8_t active,float elapsed)
{
 if(!effect)return 0;
 if(!effect->enabled)return 1;
 if(effect->track_count<=0||effect->track_cursor<0||
    effect->track_cursor>=effect->track_count||
    (size_t)effect->track_count>effect->track_capacity||
    !effect->first_track||!effect->second_track)return 0;
 int32_t cursor=effect->track_cursor;
 enum ssx3_numeric_order old=ssx3_native_original_compare_f32(effect->second_track[cursor][3],0.0f);
 if(old==SSX3_NUM_GREATER) {
  if(!active)--effect->active_entries;
 } else if(active)++effect->active_entries;
 if(first)memmove(effect->previous_first,first,4*sizeof(float));
 if(second)memmove(effect->previous_second,second,4*sizeof(float));
 memcpy(effect->first_track[cursor],effect->previous_first,4*sizeof(float));
 effect->first_track[cursor][3]=0.0f;
 memcpy(effect->second_track[cursor],effect->previous_second,4*sizeof(float));
 effect->second_track[cursor][3]=active?1.0f:0.0f;
 if(ssx3_native_original_compare_f32(effect->stream_advance_control,0.0f)==SSX3_NUM_LESS) {
  int32_t quotient=effect->curve.particle_count/effect->track_count;
  ssx3_menu_particle_skip(&effect->curve.random_cursor,(uint32_t)quotient*(uint32_t)-9);
 }
 effect->track_cursor=cursor==0?effect->track_count-1:cursor-1;
 effect->texture_frame=ssx3_native_original_mul_add_f32(elapsed,effect->texture_frame_rate,effect->texture_frame);
 if(ssx3_float_to_game_int(effect->texture_frame)>=effect->texture_frame_count)
  effect->texture_frame=0.0f;
 return 1;
}

static float particle_frame_random(int32_t count,struct ssx3_game_random *random)
{
 float converted=ssx3_native_original_i32_f32(count);
 uint32_t bits=(ssx3_game_random_next(random)&0x007fffffu)|0x3f800000u;
 float value;memcpy(&value,&bits,sizeof value);
 double fraction=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(value),1.0f);
 double range=ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(converted),0.0f);
 double result=ssx3_native_pc24_mul_registers(fraction,range);
 result=ssx3_native_pc24_add_memory_extended(result,0.0f);
 return ssx3_native_pc24_store_extended(result);
}
/* 1CA900; caller owns the admitted preset and the process actor through the
 * synchronous operation. Failed real track allocation retains partial backing. */
int ssx3_menu_particle_effect_configure(struct ssx3_menu_particle_effect *effect,
 const struct ssx3_particle_curve_preset *preset,float random_selector,
 const float matrix[16],const float initial_vector[4],
 const struct ssx3_render_state *default_state,struct ssx3_game_random *random)
{
 if(!effect||!preset||!matrix||!initial_vector||!default_state||!random)return 0;
 effect->texture_frame_count=preset->texture_frame_count;
 effect->texture_frame_rate=preset->texture_frame_rate;
 effect->texture_frame=preset->texture_frame_count>1 ?
  particle_frame_random(preset->texture_frame_count,random) : 0.0f;
 effect->raster_mode=preset->raster_mode;
 effect->texture_selector_base=preset->texture_selector_base;
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(preset->duration,0.0f);
 if(order!=SSX3_NUM_LESS) {
  double total=ssx3_native_pc24_mul_pair_extended(preset->phase_width,0.5f);
  total=ssx3_native_pc24_add_memory_extended(total,preset->phase_center);
  total=ssx3_native_pc24_add_memory_extended(total,preset->duration);
  effect->stream_advance_control=ssx3_native_pc24_store_extended(total);
 } else effect->stream_advance_control=preset->duration;
 order=ssx3_native_original_compare_f32(preset->duration,0.0f);
 float track_duration=order==SSX3_NUM_LESS ?
  ssx3_native_original_mul_add_f32(preset->phase_width,0.5f,preset->phase_center):preset->duration;
 float count_value=ssx3_native_original_mul_f32(track_duration,60.0f);
 int32_t new_count=ssx3_native_original_ceil_i32_f32(count_value);
 int changed=effect->track_count!=new_count;
 if(changed)effect->track_count=ssx3_native_original_ceil_i32_f32(count_value);
 memcpy(effect->previous_first,initial_vector,sizeof effect->previous_first);
 memcpy(effect->previous_second,initial_vector,sizeof effect->previous_second);
 memcpy(effect->previous_third,initial_vector,sizeof effect->previous_third);
 order=ssx3_native_original_compare_f32(preset->duration,0.0f);
 float curve_duration=order==SSX3_NUM_LESS ?
  ssx3_native_original_mul_add_f32(preset->phase_width,0.5f,preset->phase_center):preset->duration;
 uint32_t product=(uint32_t)preset->samples_per_track*(uint32_t)effect->track_count;
 int32_t particle_count;memcpy(&particle_count,&product,sizeof particle_count);
 float velocity[4]={preset->initial_velocity[0],preset->initial_velocity[1],preset->initial_velocity[2],0.0f};
 ssx3_particle_curve_initialize(&effect->curve,particle_count,preset->additional_copies,
  curve_duration,preset->curve_lifetime,velocity,preset->scale,initial_vector);
 ssx3_particle_curve_configure_values(&effect->curve,preset,matrix,initial_vector,random_selector,random);
 ssx3_particle_curve_calculate_bounds(&effect->curve,&effect->visibility_bounds);
 if(changed) {
  ssx3_menu_particle_effect_release_tracks(effect);
  if(!ssx3_menu_particle_effect_allocate_tracks(effect))return 0;
  if(!ssx3_menu_particle_effect_reset_tracks(effect,initial_vector))return 0;
 }
 effect->tracks_active=1;
 effect->state=*default_state;
 effect->state.raster=(effect->state.raster|0x00020000u)&0xfffe7fffu;
 effect->state.sort_mode=((effect->state.sort_mode&0xfeffffffu)|0x02000000u)&0xff00001fu;
 return 1;
}

/* 135300: first free effect slot, real native allocation, then configuration
 * using the cursor bits present in that allocation. A failed configuration
 * leaves the published partial effect for the collection destructor. */
int ssx3_menu_particles_create_effect(struct ssx3_menu_particle_collection *collection,
 unsigned preset_index,int32_t attachment,const float matrix[16],
 const float initial_vector[4],const struct ssx3_render_state *default_state,
 struct ssx3_game_random *random,int32_t *slot_out)
{
 if(!collection||!slot_out)return 0;
 *slot_out=-1;
 unsigned slot=0;
 while(slot<10&&collection->effect[slot])++slot;
 if(slot==10)return 1;
 if(!collection->shared||!matrix||!initial_vector||!default_state||!random)return 0;
 const struct ssx3_menu_particle_preset *preset=
  ssx3_menu_particle_manager_preset(collection->shared,preset_index);
 if(!preset)return 0;
 struct ssx3_menu_particle_effect *effect=NULL;
 if(!ssx3_menu_particle_effect_create(&effect))return 0;
 collection->effect[slot]=effect;
 effect->attachment_identifier=attachment;effect->manually_suppressed=0;effect->preset=preset;
 float selector;memcpy(&selector,&effect->curve.random_cursor,sizeof selector);
 if(!ssx3_menu_particle_effect_configure(effect,&preset->curve,selector,matrix,
                                         initial_vector,default_state,random))return 0;
 if(!ssx3_menu_particle_effect_reset_tracks(effect,initial_vector))return 0;
 *slot_out=(int32_t)slot;return 1;
}
