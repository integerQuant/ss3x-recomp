#ifndef SSX3_NATIVE_ACTION_OPERATORS_H
#define SSX3_NATIVE_ACTION_OPERATORS_H
#include <stddef.h>
#include <stdint.h>
/* 1FDB40 punctuation. Returns zero when the input is not punctuation;
 * token 1 is a source lexical error. Consumed is set only for punctuation. */
uint32_t ssx3_action_operator_token(const unsigned char *,size_t,size_t *consumed);
#endif
