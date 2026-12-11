#ifndef SSX3_NATIVE_INPUT_TIMELINE_H
#define SSX3_NATIVE_INPUT_TIMELINE_H
#include "native_controller.h"
#include <stdint.h>
struct ssx3_native_input_timeline;
struct ssx3_native_input_observation {
 uint64_t generation,sequence,begin_ns,end_ns;
 struct ssx3_native_controller_state state[4];
 struct ssx3_native_controller_result result[4];
};
struct ssx3_native_input_reader {uint64_t generation,token;unsigned slot;};
int ssx3_native_input_timeline_open(struct ssx3_native_input_timeline **);
int ssx3_native_input_timeline_publish(struct ssx3_native_input_timeline *,const struct ssx3_native_input_observation *);
int ssx3_native_input_timeline_register_at(struct ssx3_native_input_timeline *,uint64_t,struct ssx3_native_input_reader *);
int ssx3_native_input_timeline_register(struct ssx3_native_input_timeline *,struct ssx3_native_input_reader *);
int ssx3_native_input_timeline_claim(struct ssx3_native_input_timeline *,struct ssx3_native_input_reader,uint64_t,struct ssx3_native_input_observation *);
int ssx3_native_input_timeline_ack(struct ssx3_native_input_timeline *,struct ssx3_native_input_reader,uint64_t);
int ssx3_native_input_timeline_rebase(struct ssx3_native_input_timeline *,struct ssx3_native_input_reader,uint64_t,uint64_t,uint64_t);
int ssx3_native_input_timeline_pending_before(struct ssx3_native_input_timeline *,struct ssx3_native_input_reader,uint64_t,int *);
int ssx3_native_input_timeline_cancel(struct ssx3_native_input_timeline *,struct ssx3_native_input_reader);
int ssx3_native_input_timeline_close(struct ssx3_native_input_timeline **);
#endif
