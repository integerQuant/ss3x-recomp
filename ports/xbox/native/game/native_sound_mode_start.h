#ifndef SSX3_NATIVE_SOUND_MODE_START_H
#define SSX3_NATIVE_SOUND_MODE_START_H
struct ssx3_native_sound_context;
struct ssx3_player_manager;
struct ssx3_sound_mode_start {
 struct ssx3_player_manager *manager;
 unsigned stage,loan,speech_error;
 int error;
};
int ssx3_sound_mode_start(struct ssx3_native_sound_context *,struct ssx3_sound_mode_start *,int *);
int ssx3_sound_mode_start_abort(struct ssx3_native_sound_context *,struct ssx3_sound_mode_start *,int *);
#endif
