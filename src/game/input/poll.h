#ifndef SSX3_NATIVE_INPUT_POLL_H
#define SSX3_NATIVE_INPUT_POLL_H
#include "input/input_sample.h"
#define SSX3_INPUT_POLL_NS UINT64_C(1000000)
enum { SSX3_INPUT_POLL_CAPACITY=128 };
struct ssx3_native_pad_report {
 struct ssx3_native_controller_state state;
 uint64_t end_ns;
};
struct ssx3_native_pad_history {
 struct ssx3_native_pad_report samples[SSX3_INPUT_POLL_CAPACITY];
 unsigned next,count;
};
struct ssx3_native_pad_window {
 struct ssx3_native_pad_report last;
 uint64_t token;
 unsigned polls,taps;
};
void ssx3_native_pad_publish(struct ssx3_native_pad_history *,const struct ssx3_native_controller_state *,uint64_t);
int ssx3_native_pad_read(const struct ssx3_native_pad_history *,uint64_t,uint64_t,struct ssx3_native_pad_window *);
struct ssx3_native_pad_cursor {
 uint64_t token,cutoff_ns;
 uint32_t active;
};
struct ssx3_native_game_controls;
void ssx3_native_pad_controls(const struct ssx3_native_pad_window *,const struct ssx3_native_input_calibration *,
 const struct ssx3_native_pad_cursor *,struct ssx3_native_game_controls *,struct ssx3_native_pad_cursor *);
struct ssx3_native_controller;
struct ssx3_native_controller_result;
void ssx3_native_controller_start_polling(struct ssx3_native_controller *);
int ssx3_native_controller_poll(struct ssx3_native_controller *,struct ssx3_native_controller_result *);
int ssx3_native_controller_read(struct ssx3_native_controller *,uint64_t,uint64_t,struct ssx3_native_pad_window *);
#endif
