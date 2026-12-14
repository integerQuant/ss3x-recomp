#ifndef SSX3_NATIVE_PLAYER_MANAGER_ANIMATION_H
#define SSX3_NATIVE_PLAYER_MANAGER_ANIMATION_H
#include "player/animation/runtime.h"
struct ssx3_player_animation_source {struct ssx3_animation_source owner;};
int ssx3_player_animation_source_construct(struct ssx3_player_animation_source *,struct ssx3_animation_runtime *);
enum ssx3_animation_runtime_result ssx3_player_animation_source_load(struct ssx3_player_animation_source *,struct ssx3_native_file_channel *,const int *);
enum ssx3_animation_runtime_result ssx3_player_animation_source_unload(struct ssx3_player_animation_source *,struct ssx3_native_file_channel *);
enum ssx3_animation_runtime_result ssx3_player_animation_source_cleanup_archive(struct ssx3_player_animation_source *,struct ssx3_native_file_channel *);
enum ssx3_animation_runtime_result ssx3_player_animation_source_close(struct ssx3_player_animation_source *,struct ssx3_native_file_channel *);
int ssx3_player_animation_source_close_continue(struct ssx3_player_animation_source *,struct ssx3_native_file_channel *,struct ssx3_sound_cancel_outcome *);
#endif
