#ifndef SSX3_NATIVE_RIDER_METRICS_FRAME_H
#define SSX3_NATIVE_RIDER_METRICS_FRAME_H
struct ssx3_rider_metrics;struct ssx3_rider_finish_services;struct ssx3_player_reset_services;
struct ssx3_game_services_owner;
/* 34850 synchronous component operation; caller supplies real retained owners. */
int ssx3_rider_metrics_update_frame(struct ssx3_rider_metrics *,const struct ssx3_rider_finish_services *,
 const struct ssx3_player_reset_services *,struct ssx3_game_services_owner *);
#endif
