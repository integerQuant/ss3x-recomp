#ifndef SSX3_NATIVE_WSCRIPT_ACTOR_PARAMETERS_H
#define SSX3_NATIVE_WSCRIPT_ACTOR_PARAMETERS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_wscript_vm_argument;
/* Exact 15B3A0/15AEB0/15D700/15D940/163740/163B00/164DB0 copied defaults and
 * Source slot coercions. Output is the caller's actual native-operation
 * parameter words; concrete World effects are separate typed owners. */
int ssx3_wscript_actor_parameters(unsigned index,const struct ssx3_wscript_vm_argument *,size_t,uint32_t words[13],size_t *word_count);
union ssx3_wscript_105_value {int32_t integer;float real;uint32_t bits;};
struct ssx3_wscript_105_parameters {
 union ssx3_wscript_105_value preset[54];int32_t slot_index,capacity;union ssx3_wscript_105_value unused;
};
/* Source 302718 tag per slot: 1 integer, 2 float. */
extern const uint8_t ssx3_wscript_105_types[57];
int ssx3_wscript_105_parameters(const struct ssx3_wscript_vm_argument *,size_t,struct ssx3_wscript_105_parameters *);
#endif
