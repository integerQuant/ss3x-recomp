#ifndef SSX3_NATIVE_ACTION_MAP_H
#define SSX3_NATIVE_ACTION_MAP_H
#include "input/input_consumer.h"
#include <stdint.h>
#include <stddef.h>
#include "scripts/actions/names.h"
/* Instructions are decoded at binding load; targets are native instruction
 * pointers and operands are the game's meaningful temporary/control indices. */
struct ssx3_action_instruction {
 uint8_t opcode,destination;
 uint16_t left,right;
 float immediate;
 const struct ssx3_action_instruction *target;
};
struct ssx3_native_action_map {
 const struct ssx3_action_instruction *actions[SSX3_GAME_ACTION_COUNT];
 struct ssx3_action_instruction *instructions;
 size_t instruction_count;
};
/* Accepts the real compiler's script words and action offsets, translating
 * branches once. UINT32_MAX denotes an unbound action. No partial map is
 * published on failure. Unsupported operations fail explicitly. */
int ssx3_native_action_decode(struct ssx3_native_action_map *,const uint32_t *,size_t,
 const uint32_t offsets[SSX3_GAME_ACTION_COUNT]);
void ssx3_native_action_close(struct ssx3_native_action_map *);
/* Original 1FCBD0/1FD0E0 returns the actual expression value, including
 * numeric menu action results. The caller owns the native output. */
int ssx3_native_action_value(const struct ssx3_native_action_map *,
 const struct ssx3_native_game_controls *,uint32_t action,float *value);
/* Original 1FCC30/1FD130 returns whether the mapped expression is nonzero.
 * A failure reports a real malformed binding or native operation error. */
int ssx3_native_action_test(const struct ssx3_native_action_map *,
 const struct ssx3_native_game_controls *,uint32_t action,int *nonzero);
#endif
