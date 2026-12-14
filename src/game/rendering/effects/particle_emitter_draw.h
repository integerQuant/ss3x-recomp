#ifndef SSX3_NATIVE_PARTICLE_EMITTER_DRAW_H
#define SSX3_NATIVE_PARTICLE_EMITTER_DRAW_H
struct ssx3_particle_emitter;struct ssx3_render_world;struct ssx3_renderer;
/* Actual 1CA6C0 draw over the live particle and renderer owners. */
int ssx3_particle_emitter_draw(struct ssx3_particle_emitter *,const struct ssx3_render_world *,struct ssx3_renderer *);
#endif
