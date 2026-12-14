#ifndef SSX3_NATIVE_MUSIC_SONG_H
#define SSX3_NATIVE_MUSIC_SONG_H
#include <stdint.h>
/* Native 102C20 song data. Names are native owned values, not offsets into
 * the original object or pointers into a serialized image. */
struct ssx3_native_music_song {
 char path_data[32],music_data[32],loop_data[32];
 int32_t loop_count;
 int32_t beats_per_measure,measures_per_bar,phrases_per_bank,beats_per_phrase,phrase_align;
 int32_t delay_count,delay_feedback,delay_time,delay_level,path_level,async_level;
 float bpm;
 int32_t duck_to_loops,sed_value,low_pass,preview,song_big;
};
/* Caller publishes this allocation in the real 103C10 song array only after
 * success. Partial source parsing keeps that same owned song until cleanup. */
struct ssx3_native_music_song *ssx3_native_music_song_create(void);
void ssx3_native_music_song_destroy(struct ssx3_native_music_song **);
#endif
