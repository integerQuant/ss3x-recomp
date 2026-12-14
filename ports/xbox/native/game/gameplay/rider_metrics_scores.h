#ifndef SSX3_NATIVE_RIDER_METRICS_SCORES_H
#define SSX3_NATIVE_RIDER_METRICS_SCORES_H
#include <stdint.h>
struct ssx3_rider_metrics;struct ssx3_character_process;struct ssx3_game_services_owner;
struct ssx3_native_sound_context;struct ssx3_wscript_process;
/*32760: establish the actual ground-trick state/time and cancel its chain
 * deadline. Returns the original zero contribution, not a completed trick. */
float ssx3_rider_metrics_begin_ground(struct ssx3_rider_metrics *,int32_t);
/*327D0: start the actual wall contribution, retaining its chain fields. */
float ssx3_rider_metrics_begin_wall(struct ssx3_rider_metrics *,uint32_t);
/*32730: begin special trick with authored mode and ground state. */
float ssx3_rider_metrics_begin_special(struct ssx3_rider_metrics *,int32_t mode,int32_t state);
/*32630/327B0 replace the primary-rotation contribution in two actual F32
 * score stores; the latter advances the ground rotation by authored PI. */
float ssx3_rider_metrics_set_rotation(struct ssx3_rider_metrics *,float);
float ssx3_rider_metrics_set_secondary_rotation(struct ssx3_rider_metrics *,float);
float ssx3_rider_metrics_ground_turn(struct ssx3_rider_metrics *,int32_t);
/* Original 322E0 / 322B0: score quantities rounded toward zero to tens after
 * the original PC24 multiply, add and truncating integer conversion. */
int32_t ssx3_rider_metrics_chain_value(const struct ssx3_rider_metrics *);
int32_t ssx3_rider_metrics_secondary_value(const struct ssx3_rider_metrics *);
/* 33FC0: emits/clears the real HUD effects before returning the chain value.
 * On native failure, prior Source-ordered mutations remain applied. */
int ssx3_rider_metrics_finalize_wipeout(struct ssx3_rider_metrics *,int32_t *);
/*34D00: publish wipeout statistics/HUD and the actual penalty, then clear
 * the trick and chain. A native failure preserves all preceding mutations. */
int ssx3_rider_metrics_wipeout(struct ssx3_rider_metrics *,int special,float *penalty);
/* 34BC0: mutates the RiderMetrix owner and returns the actual penalty. */
int ssx3_rider_metrics_course_reset(struct ssx3_rider_metrics *,int wipeout,
                                    float *penalty);
/*32510/325C0: actual trick score, hold state and completion bookkeeping. */
int ssx3_rider_metrics_start_trick(struct ssx3_rider_metrics *,struct ssx3_game_services_owner *,
 const struct ssx3_character_process *,int32_t trick,float *out);
int ssx3_rider_metrics_end_trick(struct ssx3_rider_metrics *,int32_t trick,float *out);
/*353F0/34D80: real trick preview, bonus, history and partial air reset. */
int ssx3_rider_metrics_begin_air(struct ssx3_rider_metrics *,struct ssx3_native_sound_context *,
 struct ssx3_wscript_process *,uint8_t stance,float *out);
#endif
