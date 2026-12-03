#ifndef SSX3_NATIVE_PLAYER_EFFECT_SURFACE_H
#define SSX3_NATIVE_PLAYER_EFFECT_SURFACE_H
struct ssx3_renderer;
struct ssx3_native_grid_actor;
struct ssx3_renderer_grid_patch;
/* 148620 writes both vectors only for an active real surface. The actor owns
 * the patch and renderer texture table during the synchronous Source call. */
int ssx3_player_effect_surface(struct ssx3_renderer *,const struct ssx3_native_grid_actor *,
 const struct ssx3_renderer_grid_patch *,float u,float v,const float tint[4],float color[4],float ambient[4]);
#endif
