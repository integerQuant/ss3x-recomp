#ifndef SSX3_NATIVE_ANIMATION_RUNTIME_H
#define SSX3_NATIVE_ANIMATION_RUNTIME_H
#include "native_animation_source.h"
#include "native_animation_selection_owner.h"
/* 0E23xx's two distinct native process owners and 80960's live FE bank. */
struct ssx3_animation_runtime {
 struct ssx3_animation_selection_owner *selection;
 struct ssx3_animation_process *mapping;
 struct ssx3_animation_registry *registry;
 struct ssx3_animation_source front_end;
 int native_error;
};
/* 20D690 precedes mapping and bank-registry construction. */
enum ssx3_animation_runtime_result ssx3_animation_runtime_open_selection(struct ssx3_animation_runtime *);
void ssx3_animation_runtime_close_selection(struct ssx3_animation_runtime *);
/* Call in source construction order: mapping before bank registry. */
enum ssx3_animation_runtime_result ssx3_animation_runtime_open_mapping(struct ssx3_animation_runtime *);
enum ssx3_animation_runtime_result ssx3_animation_runtime_open_registry(struct ssx3_animation_runtime *);
/* 80960/809D0: real file operation and exact bank-zero publication. */
enum ssx3_animation_runtime_result ssx3_animation_runtime_load_front_end(
 struct ssx3_animation_runtime *,struct ssx3_native_file_channel *,const int *live_priority);
enum ssx3_animation_runtime_result ssx3_animation_runtime_unload_front_end(
 struct ssx3_animation_runtime *,struct ssx3_native_file_channel *);
/* Retry genuine pending archive cleanup at real outer-owner destruction;
 * 809D0 itself does not invent a second unmount. */
enum ssx3_animation_runtime_result ssx3_animation_runtime_cleanup_archive(
 struct ssx3_animation_runtime *,struct ssx3_native_file_channel *);
/* Outer process destruction calls after actual banks/actors have retired. */
enum ssx3_animation_runtime_result ssx3_animation_runtime_close_registry(struct ssx3_animation_runtime *);
enum ssx3_animation_runtime_result ssx3_animation_runtime_close_mapping(struct ssx3_animation_runtime *);
#endif
