#include "services/process/game_loop.h"
#include "services/numeric/renderer_numeric.h"
#include <stdint.h>
#include <string.h>
/* These native numeric joins retain PC24's extended exponent across the
 * real intervening shared stores and use the native CRT result/error path. */
static float read_float(_Atomic float *p){atomic_signal_fence(memory_order_seq_cst);float v=atomic_load_explicit(p,memory_order_relaxed);atomic_signal_fence(memory_order_seq_cst);return v;}
static uint32_t read_u32(_Atomic uint32_t *p){atomic_signal_fence(memory_order_seq_cst);uint32_t v=atomic_load_explicit(p,memory_order_relaxed);atomic_signal_fence(memory_order_seq_cst);return v;}
#define LOAD(p) _Generic((p),_Atomic float *:read_float,_Atomic uint32_t *:read_u32)(p)
#define STORE(p,v) do { atomic_signal_fence(memory_order_seq_cst); atomic_store_explicit((p),(v),memory_order_relaxed); atomic_signal_fence(memory_order_seq_cst); } while(0)
void ssx3_native_game_transition_begin(struct ssx3_native_game_transition *t,float duration)
{STORE(&t->duration,duration);STORE(&t->value,0.0f);STORE(&t->target,0.0f);STORE(&t->reference_target,0.0f);STORE(&t->delta,0.0f);STORE(&t->inverse_duration,0.0f);}
void ssx3_native_game_transition_set_target(struct ssx3_native_game_transition *t,float target,_Atomic uint32_t *frame)
{
 double span=ssx3_native_pc24_load_extended(target);uint32_t frame_snapshot=LOAD(frame);
 STORE(&t->previous,LOAD(&t->target));span=ssx3_native_pc24_sub_memory_extended(span,LOAD(&t->previous));
 STORE(&t->start_frame,frame_snapshot);span=ssx3_native_pc24_mul_extended(span,LOAD(&t->duration));
 STORE(&t->target,target);STORE(&t->reference_target,target);float stored_span=ssx3_native_pc24_div_store(span,100.0f);
 STORE(&t->inverse_duration,ssx3_native_original_div_f32(-1.5f,stored_span));
 STORE(&t->delta,ssx3_native_original_sub_f32(LOAD(&t->value),target));
}
int ssx3_native_game_transition_update(struct ssx3_native_game_transition *t,_Atomic uint32_t *frame,_Atomic float *interval,int *error)
{
 if(!t||!frame||!interval||!error)return 0;uint32_t current=LOAD(frame);float rate=LOAD(interval);uint32_t bits=current-LOAD(&t->start_frame);int32_t elapsed;memcpy(&elapsed,&bits,sizeof elapsed);
 float step=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(elapsed),rate);
 float argument=ssx3_native_original_mul_f32(step,LOAD(&t->inverse_duration)),value;
 if(!ssx3_native_original_game_exp(argument,&value,error))return 0;
 double product=ssx3_native_pc24_mul_pair_extended(value,LOAD(&t->delta));
 STORE(&t->value,ssx3_native_pc24_add_store(product,LOAD(&t->reference_target)));return 1;
}
