#ifndef SSX3_NATIVE_FE_BRAG_VALUES_H
#define SSX3_NATIVE_FE_BRAG_VALUES_H
#include "frontend/frontend_rules.h"
#include <stdint.h>
/* These operations use the same process owner as Rule20 and save restore. */
int32_t ssx3_fe_brag_value_get(const struct ssx3_frontend_rules *,unsigned player,unsigned kind);
void ssx3_fe_brag_value_set(struct ssx3_frontend_rules *,unsigned player,unsigned kind,uint32_t value);
void ssx3_fe_brag_values_reset(struct ssx3_frontend_rules *);
#endif
