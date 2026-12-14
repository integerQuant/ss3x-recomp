#ifndef SSX3_NATIVE_GAME_EFFECT_DRAW_H
#define SSX3_NATIVE_GAME_EFFECT_DRAW_H
struct ssx3_game_effect_buckets;struct ssx3_game_effect_draw_context;
/* C9D60: the six process buckets, after the enclosing caller has published
 * its genuine current view and render state. This is not the full GameModule
 * frame or D3416's separate per-view bucket3 pass. */
int ssx3_game_effect_draw_six(struct ssx3_game_effect_buckets *,const struct ssx3_game_effect_draw_context *);
#endif
