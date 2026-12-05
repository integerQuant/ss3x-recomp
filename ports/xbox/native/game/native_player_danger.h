#ifndef SSX3_NATIVE_PLAYER_DANGER_H
#define SSX3_NATIVE_PLAYER_DANGER_H
#include <stdint.h>
struct ssx3_danger_manager;struct ssx3_grid_object;
struct ssx3_danger_tuning {float avalanche_far,avalanche_near,group_hold;};
struct ssx3_danger_tuning *ssx3_danger_process_tuning(void);
int ssx3_danger_add_hazard(struct ssx3_danger_manager *,struct ssx3_grid_object *,float,float);
int ssx3_danger_remove_hazard(struct ssx3_danger_manager *,struct ssx3_grid_object *);
int ssx3_danger_add_secondary(struct ssx3_danger_manager *,struct ssx3_grid_object *,int32_t);
int ssx3_danger_remove_secondary(struct ssx3_danger_manager *,struct ssx3_grid_object *);
int ssx3_danger_frame(struct ssx3_danger_manager *);
int ssx3_danger_frame_abort(struct ssx3_danger_manager *);
int ssx3_danger_busy(const struct ssx3_danger_manager *);
struct ssx3_sound_cancel_outcome;
int ssx3_danger_frame_abort_continue(struct ssx3_danger_manager *,struct ssx3_sound_cancel_outcome *);
#endif
