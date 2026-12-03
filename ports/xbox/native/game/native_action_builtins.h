#ifndef SSX3_NATIVE_ACTION_BUILTINS_H
#define SSX3_NATIVE_ACTION_BUILTINS_H
#include <stdint.h>
/* 1FD9E0 and 1FDA50: names are NUL-terminated lexer identifiers; return -1
 * for an unknown spelling. Results are
 * game-language button indices and script argument/configuration indices. */
int32_t ssx3_action_builtin_button(const char *name);
int32_t ssx3_action_builtin_argument(const char *name);
/* 1FDB40 classifies a complete identifier as one of the language's
 * case-insensitive function tokens, or token 2 for an ordinary identifier. */
uint32_t ssx3_action_identifier_token(const char *name);
#endif
