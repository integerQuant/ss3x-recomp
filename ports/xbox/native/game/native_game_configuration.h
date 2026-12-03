#ifndef SSX3_NATIVE_GAME_CONFIGURATION_H
#define SSX3_NATIVE_GAME_CONFIGURATION_H
#include <stdint.h>
/* These two game option bitsets retain meaningful original 32-bit arithmetic.
 * They contain no addresses. Save/load callers decode serialized references
 * before supplying this native owner. The process actor serializes mutation. */
struct ssx3_game_configuration_values {uint32_t flags,values;};
struct ssx3_game_configuration {
 struct ssx3_game_configuration_values current,stored;
};
/* 506A0 / 506C0: genuine current/stored game values, not audit histories. */
void ssx3_game_configuration_store(struct ssx3_game_configuration *);
void ssx3_game_configuration_restore(struct ssx3_game_configuration *);
/* 50910's four ordered native operations. The real process system owner
 * supplies its mode; this function does not fabricate configuration input. */
void ssx3_game_configuration_defaults(struct ssx3_game_configuration *,int32_t system_mode);
#endif
