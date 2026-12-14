#ifndef SSX3_NATIVE_MOVIE_CLOCK_H
#define SSX3_NATIVE_MOVIE_CLOCK_H
#include <stdint.h>
struct ssx3_native_game_scheduler;
struct ssx3_native_movie_audio;

/* Source-owned movie time, reconstructed from173500/173530/173D90.
 * The scheduler outlives this owner; real movie audio outlives its timing calls.
 * No host-wall-clock substitution or represented Xbox machine state. */
struct ssx3_native_movie_clock {
 struct ssx3_native_game_scheduler *scheduler;
 struct ssx3_native_movie_audio *audio;
 uint64_t scaled_ticks;
 uint32_t previous_tick,rate,base_ms,last_audio_ms,drift;
 unsigned started,synchronize_audio;
 float frame_position;
};
/* Fresh zero-initialized storage; one actual delivered-tick sample. */
int ssx3_native_movie_clock_open(struct ssx3_native_movie_clock *,struct ssx3_native_game_scheduler *);
/*174050..17407D, after the real initial video decode/audio construction.
 * A negative actual stream handle disables audio correction as in173F89.
 * Queries read the real audio owner, not a separately maintained handle.
 * Audio reset/start and the subsequent rate change remain ordered caller
 * effects; this function does not fabricate them. */
int ssx3_native_movie_clock_begin(struct ssx3_native_movie_clock *,struct ssx3_native_movie_audio *);
/*173580 updates the old rate's elapsed ticks before storing the new rate.
 *1739C0's movie-level clamp/audio pitch effect belongs to its caller. Pause
 * and resume use0/4096 only after their actual audio effect completes. */
int ssx3_native_movie_clock_set_rate(struct ssx3_native_movie_clock *,uint32_t rate);
/*173B80: low32 elapsed ticks times1000 wraps BEFORE unsigned division. */
int ssx3_native_movie_clock_elapsed(struct ssx3_native_movie_clock *,uint32_t *milliseconds);
/*173D90: actual stream/track timing under the real recursive sound actor,
 * followed by190F40/195790's separate lock/unlock barrier. Native errors
 * retain already accumulated ticks and never supply a made-up position. */
int ssx3_native_movie_clock_position(struct ssx3_native_movie_clock *,uint32_t *milliseconds);
/*1740C0: caller supplies its actual saved decoder counter, real rate and
 * original time offset. Stores frame_position before comparing the retained
 * native PC24 value with counter+1. Unordered is true as in the original.
 * This makes no decode/draw/frame-completion decision on behalf of a caller. */
int ssx3_native_movie_clock_due(struct ssx3_native_movie_clock *,uint32_t offset_ms,
 float frame_rate,uint32_t saved_frame_counter,int *due);
/* All movie actor calls are joined before releasing this borrow. */
int ssx3_native_movie_clock_close(struct ssx3_native_movie_clock *);
#endif
