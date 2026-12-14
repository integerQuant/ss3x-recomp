#ifndef SSX3_NATIVE_RIDER_METRICS_DISPLAY_H
#define SSX3_NATIVE_RIDER_METRICS_DISPLAY_H
struct ssx3_rider_metrics;struct ssx3_native_sound_context;struct ssx3_game_services_owner;
/* 32E60, including the original null-HUD early return. */
int ssx3_rider_metrics_update_display(struct ssx3_rider_metrics *,struct ssx3_native_sound_context *,struct ssx3_game_services_owner *);
#endif
