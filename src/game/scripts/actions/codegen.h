#ifndef SSX3_NATIVE_ACTION_CODEGEN_H
#define SSX3_NATIVE_ACTION_CODEGEN_H
#include "scripts/actions/parser.h"
#include "scripts/actions/map.h"
/* Compile the actual ordered source definitions into one native-owned game
 * expression program. No map is published on failure. */
int ssx3_action_compile_map(struct ssx3_action_parser *,struct ssx3_native_action_map *,int method_on_lt);
#endif
