#ifndef SSX3_NATIVE_RIDER_METRICS_FINISH_H
#define SSX3_NATIVE_RIDER_METRICS_FINISH_H
#include <stdint.h>
struct ssx3_rider_metrics; struct ssx3_rider_metrics_assets;
struct ssx3_native_sound_context; struct ssx3_wscript_process;
struct ssx3_player_manager; struct ssx3_game_mode_selection;
/* Service operations below must execute the actual GameMode operations and
 * propagate failures. Their owner and Player remain borrowed for this call. */
struct ssx3_rider_finish_services {
 const struct ssx3_rider_metrics_assets *assets;
 struct ssx3_native_sound_context *sound;
 struct ssx3_wscript_process *scripts;
 struct ssx3_player_manager *manager;
 void *mode_owner;
 int (*mode_get_zero)(void *); /* 4BD20(0), 4BB70 */
 int (*special_award)(void *,struct ssx3_rider_metrics *,int32_t,int32_t); /* 33E40(kind,amount) */
 const struct ssx3_game_mode_selection *selection;
};
int ssx3_rider_metrics_finish(struct ssx3_rider_metrics *,const struct ssx3_rider_finish_services *,int32_t,int32_t,int32_t,int32_t,uint8_t,float *);
int ssx3_rider_metrics_finish_lean(struct ssx3_rider_metrics *,const struct ssx3_rider_finish_services *,float *);
int ssx3_rider_metrics_finish_wall(struct ssx3_rider_metrics *,const struct ssx3_rider_finish_services *,float *);
int ssx3_rider_metrics_finish_jump(struct ssx3_rider_metrics *,const struct ssx3_rider_finish_services *,uint8_t,uint8_t,float *);
int ssx3_rider_metrics_finish_landing(struct ssx3_rider_metrics *,const struct ssx3_rider_finish_services *,int32_t,int32_t,int32_t,int32_t,float *);
int ssx3_rider_metrics_finish_special(struct ssx3_rider_metrics *,const struct ssx3_rider_finish_services *,int32_t,float *);
#endif
