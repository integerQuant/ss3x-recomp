#ifndef SSX3_NATIVE_ACTION_BINDING_H
#define SSX3_NATIVE_ACTION_BINDING_H
#include "scripts/actions/text.h"
#include "scripts/actions/map.h"
#include <stdint.h>
/* Process-owned E0AD0 binding. The file channel and its live priority belong
 * to the game process and remain valid until close completes. */
struct ssx3_native_action_binding {
 struct ssx3_native_file_channel *channel;
 struct ssx3_action_text text;
 struct ssx3_native_action_map map;
 int native_error;
};
int ssx3_native_action_binding_open(struct ssx3_native_action_binding *,
 struct ssx3_native_file_channel *,const int32_t *priority,const char *path,int method_on_lt);
/* If a file retirement fails, keep the owner and retry this operation. */
int ssx3_native_action_binding_close(struct ssx3_native_action_binding *);
#endif
