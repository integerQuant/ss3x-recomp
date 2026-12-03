#ifndef SSX3_NATIVE_INPUT_SAMPLE_H
#define SSX3_NATIVE_INPUT_SAMPLE_H
#include <stdint.h>
#include <stdatomic.h>
/* Semantic host binding destinations; no serialized report or guest pointer. */
enum ssx3_native_input_digital {SSX3_INPUT_UP,SSX3_INPUT_DOWN,SSX3_INPUT_LEFT,SSX3_INPUT_RIGHT,SSX3_INPUT_START,SSX3_INPUT_BACK,SSX3_INPUT_LEFT_STICK,SSX3_INPUT_RIGHT_STICK,SSX3_INPUT_DIGITAL_COUNT};
enum ssx3_native_input_pressure {SSX3_INPUT_A,SSX3_INPUT_B,SSX3_INPUT_X,SSX3_INPUT_Y,SSX3_INPUT_BLACK,SSX3_INPUT_WHITE,SSX3_INPUT_LEFT_TRIGGER,SSX3_INPUT_RIGHT_TRIGGER,SSX3_INPUT_PRESSURE_COUNT};
enum ssx3_native_input_axis {SSX3_INPUT_LEFT_X,SSX3_INPUT_LEFT_Y,SSX3_INPUT_RIGHT_X,SSX3_INPUT_RIGHT_Y,SSX3_INPUT_AXIS_COUNT};
struct ssx3_native_controller_state {unsigned char digital[8],pressure[8];int16_t axis[4];};
struct ssx3_native_input_calibration {float threshold,minimum;};
/* These 32-bit values are concurrently published/consumed by the original
 * timer and engine actors. Relaxed lock-free operations retain ordinary x64
 * scalar access while preserving each control's source-order visibility. */
struct ssx3_native_input_controls {_Atomic(uint32_t) bits[24];};
float ssx3_native_input_control_get(const struct ssx3_native_input_controls *,unsigned);
/* Once per actual process input-owner initialization. Entries remain live and
 * can be changed by the real calibration owner. */
void ssx3_native_input_calibration_default(struct ssx3_native_input_calibration [24]);
void ssx3_native_input_convert(const struct ssx3_native_controller_state *,const struct ssx3_native_input_calibration [24],struct ssx3_native_input_controls *);
#endif
