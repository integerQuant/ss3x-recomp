#ifndef SSX3_NATIVE_GAME_DERIVED_PARTICLE_H
#define SSX3_NATIVE_GAME_DERIVED_PARTICLE_H
#include <stdint.h>
struct ssx3_menu_particle_effect;
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_menu_particle_modes;
/* Real 1CAD00 derived effect. The base and the separately owned +214 track
 * share one actual native lifetime; no original vtable addresses remain. */
struct ssx3_game_derived_particle {
 struct ssx3_menu_particle_effect *base;
 float (*extra_track)[4];
};
int ssx3_game_derived_particle_open(struct ssx3_game_derived_particle *);
/* 223670 constructs the original static BSS-backed instances; their otherwise
 * untouched source cursor is therefore initially zero. */
int ssx3_game_derived_particle_open_static(struct ssx3_game_derived_particle *);
/* Heap-owned 1CAD00 instances have a distinct allocation from the embedded
 * instances; destruction consumes the caller's actual owning slot. */
int ssx3_game_derived_particle_create(struct ssx3_game_derived_particle **);
int ssx3_game_derived_particle_destroy(struct ssx3_game_derived_particle **);
int ssx3_game_derived_particle_close(struct ssx3_game_derived_particle *);
/* 1C8EE0 stores the third track at the old cursor before 1C8BD0 advances it. */
int ssx3_game_derived_particle_update(struct ssx3_game_derived_particle *,
 const float *,const float *,const float *,uint8_t,float);
void ssx3_renderer_produce_animated_color_tracks_gpu(struct ssx3_renderer *,
 struct ssx3_command_banks *,struct ssx3_game_derived_particle *);
/* 1CAD70 publishes this real derived effect through the color-track native
 * Vulkan producer; the queued command owns its three track snapshots. */
int ssx3_game_derived_particle_draw(struct ssx3_game_derived_particle *,int32_t,
 struct ssx3_renderer *,struct ssx3_command_banks *,const struct ssx3_menu_particle_modes *);
#endif
