#ifndef SSX3_NATIVE_MOVIE_AUDIO_H
#define SSX3_NATIVE_MOVIE_AUDIO_H
#include "native_audio_stream_registry.h"
/*174130 native owner. The enclosing movie owns the routed STRM and request;
 * this owner allocates real native stream/track/chunk storage and retires it
 * before that shared backing is released. No unused guest-layout workspace. */
struct ssx3_native_movie_audio {
 struct ssx3_audio_stream_registry *registry;
 int32_t stream,retained_slot,track;
 unsigned opened,closing;
 int operation_error,cleanup_error;
};
/* Fresh NULL owner. Failure can retain actual partial ownership in*out.
 * Negative game stream/track results remain actual negative values; they do
 * not imply a native error or an invented active voice. */
int ssx3_native_movie_audio_open(struct ssx3_native_movie_audio **,
 struct ssx3_audio_stream_registry *,struct ssx3_native_strm *,unsigned audio_route,
 struct ssx3_native_strm_file_entry *actual_request);
/*174200/174240/174270: completed distinguishes a finished mutation from
 * a later unlock error, so the real controller can continue without replay. */
struct ssx3_audio_stream_mutation_result ssx3_native_movie_audio_set_rate(struct ssx3_native_movie_audio *,int32_t);
struct ssx3_audio_stream_mutation_result ssx3_native_movie_audio_start(struct ssx3_native_movie_audio *);
struct ssx3_audio_stream_mutation_result ssx3_native_movie_audio_set_volume(struct ssx3_native_movie_audio *,int32_t);
/*1742B0 preserves the actual negative-query branch and remaining-ms test.
 * The video/controller separately decides whole-movie completion. */
int ssx3_native_movie_audio_drained(struct ssx3_native_movie_audio *,int *drained);
/*1741D0/1902A0: may consume*out even if a later native unlock reports an
 * error. The caller keeps the outer STRM/request alive until consumption. */
int ssx3_native_movie_audio_close_continue(struct ssx3_native_movie_audio **,struct ssx3_native_strm_retirement *);
int ssx3_native_movie_audio_close(struct ssx3_native_movie_audio **);
#endif
