#ifndef SSX3_NATIVE_INPUT_CONSUMER_H
#define SSX3_NATIVE_INPUT_CONSUMER_H
#include "native_replay_input.h"
struct ssx3_native_game_control {float value;unsigned char pressed,released,active,repeat;int32_t repeat_delay,change_age;};
struct ssx3_native_game_controls {int32_t count;struct ssx3_native_game_control controls[24];};
/* Owner initializes these real four control consumers and serializes replay
 * replacement/consumption with the source's actual actor synchronization. */
struct ssx3_native_input_consumer {struct ssx3_native_replay_input **current_replay;struct ssx3_native_game_controls *channels[4];};
void ssx3_native_game_controls_init(struct ssx3_native_game_controls *);
int ssx3_native_game_controls_update(struct ssx3_native_game_controls *,const float *,uint32_t);
int ssx3_native_input_consume(struct ssx3_native_input_consumer *);
int ssx3_native_input_consume_checked(struct ssx3_native_input_consumer *,int *);
#endif
