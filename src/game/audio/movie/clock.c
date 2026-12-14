#include "audio/movie/clock.h"
#include "services/process/game_scheduler.h"
#include "audio/movie/audio.h"
#include "audio/device/sound_device.h"
#include "audio/mixer/voice_pool.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>

static int32_t signed_bits(uint32_t bits)
{int32_t value;memcpy(&value,&bits,sizeof value);return value;}
static int actor(struct ssx3_native_movie_clock *clock)
{
 if(!clock||!clock->scheduler)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(clock->scheduler)))return EPERM;
 return 0;
}
static void accumulate(struct ssx3_native_movie_clock *clock)
{
 uint32_t now=ssx3_native_game_scheduler_elapsed_ticks(clock->scheduler);
 uint32_t delta=now-clock->previous_tick;
 /* Both MUL operands are unsigned in17355D..173575. The unity branch
  * simply adds the wrapped32-bit delta to the64-bit accumulated time. */
 clock->scaled_ticks+=((uint64_t)delta*clock->rate)>>12;
 clock->previous_tick=now;
}
int ssx3_native_movie_clock_open(struct ssx3_native_movie_clock *clock,
 struct ssx3_native_game_scheduler *scheduler)
{
 if(!clock||clock->scheduler||!scheduler)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(scheduler)))return EPERM;
 *clock=(struct ssx3_native_movie_clock){.scheduler=scheduler,.rate=4096,
  .previous_tick=ssx3_native_game_scheduler_elapsed_ticks(scheduler)};
 return 0;
}
int ssx3_native_movie_clock_elapsed(struct ssx3_native_movie_clock *clock,uint32_t *milliseconds)
{
 if(!milliseconds)return EINVAL;
 int error=actor(clock);if(error)return error;
 accumulate(clock);
 uint32_t frequency=ssx3_native_game_scheduler_frequency(clock->scheduler);
 if(!frequency)return EDOM;
 uint32_t product=(uint32_t)clock->scaled_ticks*1000u;
 *milliseconds=product/frequency;return 0;
}
int ssx3_native_movie_clock_begin(struct ssx3_native_movie_clock *clock,
 struct ssx3_native_movie_audio *audio)
{
 int error=actor(clock);if(error)return error;
 if(clock->started||(audio&&(!audio->opened||audio->closing)))return EINVAL;
 uint32_t milliseconds;error=ssx3_native_movie_clock_elapsed(clock,&milliseconds);if(error)return error;
 clock->base_ms=milliseconds;clock->last_audio_ms=clock->drift=0;
 clock->audio=audio;clock->synchronize_audio=audio&&audio->stream>=0;clock->started=1;return 0;
}
int ssx3_native_movie_clock_set_rate(struct ssx3_native_movie_clock *clock,uint32_t rate)
{
 int error=actor(clock);if(error)return error;
 accumulate(clock);clock->rate=rate;return 0;
}
static int audio_position(struct ssx3_native_movie_clock *clock,uint32_t *milliseconds)
{
 struct ssx3_audio_stream_registry *audio=clock->audio->registry;
 int error=ssx3_native_audio_actor_lock(audio->actor);if(error)return error;
 struct ssx3_audio_stream_query_result stream=ssx3_audio_stream_query(audio,clock->audio->stream);
 struct ssx3_audio_track_query_result track={0};
 if(!stream.native_error){
  /* Original18F4F0/18E2C0 zero their outputs on negative game results;
   *173D90 ignores those game results and still queries the returned handle.
   * In particular an invalid stream can supply actual handle0 here. */
  track=ssx3_audio_stream_track_query(audio,signed_bits(stream.first_track_handle));
 }
 error=stream.native_error?stream.native_error:track.native_error;
 int unlock=ssx3_native_audio_actor_unlock(audio->actor);
 if(error||unlock)return error?error:unlock;
 /*190F40 skips195790 when the device is uninitialized.195790 otherwise
  * performs exactly this real barrier and returns zero, not host latency. */
 if(audio->device->initialized){
  error=ssx3_native_audio_actor_lock(audio->actor);if(error)return error;
  error=ssx3_native_audio_actor_unlock(audio->actor);if(error)return error;
 }
 *milliseconds=(uint32_t)track.elapsed_ms;return 0;
}
int ssx3_native_movie_clock_position(struct ssx3_native_movie_clock *clock,uint32_t *milliseconds)
{
 if(!milliseconds)return EINVAL;
 int error=actor(clock);if(error)return error;if(!clock->started)return EINVAL;
 uint32_t now;error=ssx3_native_movie_clock_elapsed(clock,&now);if(error)return error;
 uint32_t elapsed=now-clock->base_ms;
 if(clock->synchronize_audio){
  uint32_t audio_ms;error=audio_position(clock,&audio_ms);if(error)return error;
  if(signed_bits(audio_ms)>signed_bits(clock->last_audio_ms)){
   int32_t eighth=signed_bits(clock->drift)/8;
   uint32_t drift=clock->drift-(uint32_t)eighth-elapsed+audio_ms;
   clock->last_audio_ms=audio_ms;clock->drift=drift;
   int32_t positive=signed_bits(drift),negative=signed_bits(0u-drift);
   int32_t magnitude=positive>negative?positive:negative;
   /* Preserve the source's signed compare, including INT32_MIN negation.
    * Its threshold is264, and the division truncates toward zero. */
   if(magnitude>264){
    clock->base_ms-=(uint32_t)(signed_bits(drift)/8);
    clock->drift=0;elapsed=now-clock->base_ms;
   }
  }
 }
 *milliseconds=elapsed;return 0;
}
static double unsigned_load(uint32_t value)
{
 int32_t integer=signed_bits(value);double retained=(double)integer;
 if(integer<0)retained=ssx3_native_pc24_add_memory_extended(retained,4294967296.0f);
 return retained;
}
int ssx3_native_movie_clock_due(struct ssx3_native_movie_clock *clock,uint32_t offset,
 float frame_rate,uint32_t counter,int *due)
{
 if(!due)return EINVAL;
 uint32_t milliseconds;int error=ssx3_native_movie_clock_position(clock,&milliseconds);if(error)return error;
 /* Authenticated27D6C8=0x3A83126F,27CD4C=1.0f,27D028=2^32. */
 uint32_t scale_bits=0x3a83126fu;float scale;memcpy(&scale,&scale_bits,sizeof scale);
 double rate=ssx3_native_pc24_mul_pair_extended(frame_rate,scale);
 double position=ssx3_native_pc24_mul_registers(rate,unsigned_load(offset+milliseconds));
 clock->frame_position=ssx3_native_pc24_store_extended(position);
 double next=ssx3_native_pc24_add_memory_extended(unsigned_load(counter),1.0f);
 *due=ssx3_native_pc24_compare_registers(position,next)!=SSX3_NUM_LESS;return 0;
}
int ssx3_native_movie_clock_close(struct ssx3_native_movie_clock *clock)
{
 int error=actor(clock);if(error)return error;
 *clock=(struct ssx3_native_movie_clock){0};return 0;
}
