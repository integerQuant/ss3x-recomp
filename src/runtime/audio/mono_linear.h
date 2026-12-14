#ifndef SSX3_NATIVE_MONO_LINEAR_H
#define SSX3_NATIVE_MONO_LINEAR_H
#include "runtime/audio/mono_voice.h"
/* Independent native linear interpolation policy; MCPX hardware kernel is
 * unknown. One retained backing loan and external serialization cover render
 * through commit. No cursor publication before copied output is committed. */
typedef struct ssx3_mono_linear ssx3_mono_linear;
typedef struct {int status,source_error;size_t samples;uint64_t ticket;uint32_t play_cursor,fetched_cursor;uint64_t consumed_frames,fetched_frames,phase_q32;unsigned finished;} ssx3_mono_linear_result;
ssx3_mono_linear *ssx3_mono_linear_create(const ssx3_mono_source *,ssx3_mono_state *);
ssx3_mono_linear_result ssx3_mono_linear_render(ssx3_mono_linear *,float *,size_t);
int ssx3_mono_linear_commit(ssx3_mono_linear *,uint64_t);
int ssx3_mono_linear_abort(ssx3_mono_linear *,uint64_t);
/* Active loop changes and repeat play with no CBO write: caller updates the
 * source and state/generation first; committed cursor must remain unchanged.
 * Preserves Q32 phase, discards prefetch and refetches the live backing.
 * Geometry that puts the current cursor beyond end is refused. */
int ssx3_mono_linear_retarget(ssx3_mono_linear *);
/* Use reset after actual CBO seek, voice-on, rebind, or fault. */
int ssx3_mono_linear_reset(ssx3_mono_linear *);
void ssx3_mono_linear_destroy(ssx3_mono_linear *);
#endif
