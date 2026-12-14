#ifndef SSX3_TEST_GROUP_AUDIO_SOUND_H
#define SSX3_TEST_GROUP_AUDIO_SOUND_H
#include <stdint.h>

struct ssx3_sound_device;
struct ssx3_native_sound_context;
struct ssx3_player_human;
struct ssx3_native_speech_entity;

int ssx3_test_group_ring_nonzero(struct ssx3_sound_device *device,int *nonzero);
int ssx3_test_group_stop_nonspatial(struct ssx3_native_sound_context *sound,int32_t *handle);
int ssx3_test_group_wait_effect_retired(struct ssx3_native_sound_context *sound,int32_t handle);
int ssx3_test_group_check_effect_range(struct ssx3_native_sound_context *sound,int32_t bank,int32_t instrument);
int ssx3_test_group_wait_midi_retired(struct ssx3_native_sound_context *sound,int32_t handle);
int ssx3_test_group_speech_loan(struct ssx3_native_sound_context *sound,
 struct ssx3_player_human *human,struct ssx3_native_speech_entity *entity);
#endif
