#ifndef SSX3_NATIVE_PARTICLE_ATTACHMENT_H
#define SSX3_NATIVE_PARTICLE_ATTACHMENT_H
#include <stdint.h>
struct ssx3_menu_particle_collection;
struct ssx3_menu_particle_effect;
struct ssx3_menu_mesh_scene;
/* 134DCA–134EEA consumes the live preset and effect identity, updates the
 * real process LCG when required and writes the source attachment vector. */
int ssx3_menu_particle_attachment_vector(struct ssx3_menu_particle_collection *,
 const struct ssx3_menu_particle_effect *,uint32_t *process_rng,float out[4]);
/* 134EEE–135016 uses the bound scene's live scale and actual pose owner.
 * The source actor must own both through this synchronous operation. */
int ssx3_menu_particle_attachment_position(const struct ssx3_menu_particle_collection *,
 const struct ssx3_menu_particle_effect *,const struct ssx3_menu_mesh_scene *,
 const float process_origin[4],float offset[4],float position[4]);
#endif
