#ifndef SSX3_NATIVE_ACTION_CONTROL_H
#define SSX3_NATIVE_ACTION_CONTROL_H
#include "native_input_consumer.h"
#include <stdint.h>
/* 1FE9B0's actual six game-script control properties. */
enum ssx3_action_control_property {
 SSX3_ACTION_CONTROL_VALUE, SSX3_ACTION_CONTROL_HELD,
 SSX3_ACTION_CONTROL_PRESSED, SSX3_ACTION_CONTROL_RELEASED,
 SSX3_ACTION_CONTROL_REPEAT, SSX3_ACTION_CONTROL_DEFAULT
};
/* Binding admission establishes a nonnegative control index. The value
 * consumer supplies the live process controls and the map's default property. */
float ssx3_action_control_value(const struct ssx3_native_game_controls *,uint32_t,
 enum ssx3_action_control_property,enum ssx3_action_control_property);
#endif
