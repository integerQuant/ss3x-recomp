#ifndef SSX3_NATIVE_PLAYER_DOMAIN_TIMING_H
#define SSX3_NATIVE_PLAYER_DOMAIN_TIMING_H
#include "native_fixed_clock.h"
#include "native_sound_cancel_outcome.h"
struct ssx3_player_manager;
struct ssx3_player_causal_inputs;
struct ssx3_player_domain_timing {
 struct ssx3_native_fixed_clock clock;
 struct ssx3_player_causal_inputs *inputs;
 const void *owner;
 uint64_t generation,epoch,cutoff_ns,sequence,expected_step;
 unsigned prepared,closing;int error;
 struct ssx3_sound_cancel_outcome retirement;
};
int ssx3_player_domain_timing_prepare(struct ssx3_player_manager *,const void *,uint64_t *,int *);
int ssx3_player_domain_timing_complete(struct ssx3_player_manager *);
int ssx3_player_domain_timing_abort(struct ssx3_player_manager *,const void *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_domain_timing_validate(const struct ssx3_player_manager *,uint64_t,uint64_t);
#endif
