#ifndef SSX3_NATIVE_AUDIO_HOST_H
#define SSX3_NATIVE_AUDIO_HOST_H
#include <stddef.h>
#include <stdint.h>

/* Host service, not a guest SDK object. One actual output device drives
 * render from its audio callback. The caller retains owner and all source
 * backing until close returns, and serializes guest buffer mutations with
 * render. Neither callback may call a host method recursively or invoke
 * guest callbacks. Render reserves up to requested stereo S16 frames and
 * reports the valid prefix even on error; it must not publish source cursor
 * progress. After the actual Pulse write succeeds, the host calls commit once
 * for exactly that prefix. A failed write aborts the operation. Remaining bytes
 * are zero on underrun/fault, with no invented source progress. A failed
 * commit is terminal and retains any unresolved source ownership for the
 * caller's real cleanup. */
/* The caller must not hold a guest RAM ticket or renderer/voice-engine mutex
 * while calling start/stop/close/get_status: start may run a prefill callback
 * synchronously and stop/close wait for in-flight callbacks. */
typedef int (*ssx3_native_audio_render)(void *owner,int16_t *stereo,
                                        size_t requested,size_t *completed);
/* A genuinely inactive renderer returns IDLE with completed=0; it is not an
 * underrun or a source completion. Zero means an active render attempt. */
enum { SSX3_NATIVE_RENDER_OK=0, SSX3_NATIVE_RENDER_IDLE=1 };
typedef int (*ssx3_native_audio_commit)(void *owner,size_t copied_frames);
/* A failed backend write retires the actual outstanding render transaction
 * without publishing its source progress. The host enters terminal fault. */
typedef void (*ssx3_native_audio_abort)(void *owner);
typedef struct ssx3_native_audio_host ssx3_native_audio_host;
enum { SSX3_NATIVE_HOST_OK=0,SSX3_NATIVE_HOST_INVALID=-1,
       SSX3_NATIVE_HOST_NOMEM=-2,SSX3_NATIVE_HOST_DEVICE=-3,
       SSX3_NATIVE_HOST_FAULT=-4,SSX3_NATIVE_HOST_BUSY=-5,
       SSX3_NATIVE_HOST_UNSUPPORTED=-6 };
typedef struct {
 /* Copied into actual device callback buffers, not hardware playback or an
  * audible completion claim; silence from short renders is excluded. */
 uint64_t rendered_frames,underflows;
 int running,closed,fault,native_error;
} ssx3_native_audio_host_status;
/* Actual output format is 48000 Hz, interleaved stereo signed 16-bit. The
 * device is created paused. A non-output/dummy driver is refused in normal
 * builds. A failure leaves *out NULL; it never reports guest success. */
int ssx3_native_audio_host_create(ssx3_native_audio_host **out,
                                  ssx3_native_audio_render render,
                                  ssx3_native_audio_commit commit,
                                  ssx3_native_audio_abort abort,void *owner);
/* Only frames from successful Pulse writes are counted. This local sequence
 * is not itself a hardware play cursor or a Pulse stream-index origin. */
int ssx3_native_audio_host_accepted_frames(ssx3_native_audio_host *,uint64_t *);
int ssx3_native_audio_host_submission_position(ssx3_native_audio_host *,uint64_t *epoch,uint64_t *frames);
/* The stream-frame position of local accepted frame zero, measured by an
 * actual fresh timing operation while the stream is corked and unwritten. */
int ssx3_native_audio_host_submission_origin(ssx3_native_audio_host *,uint64_t *epoch,uint64_t *stream_frame);
int ssx3_native_audio_host_fresh_read_position(ssx3_native_audio_host *,uint64_t *epoch,uint64_t *stream_frame);
int ssx3_native_audio_host_start(ssx3_native_audio_host *);
/* Stop waits for real callbacks to quiesce; does not complete source packets. */
int ssx3_native_audio_host_stop(ssx3_native_audio_host *);
int ssx3_native_audio_host_get_status(ssx3_native_audio_host *,ssx3_native_audio_host_status *);
/* Latest hardware playback position sampled by the active PulseAudio stream
 * on its own mainloop thread. NOT_READY means no valid server timing has
 * arrived; UNSUPPORTED means the active backend cannot supply this service. */
enum { SSX3_NATIVE_CURSOR_NOT_READY=1,SSX3_NATIVE_CURSOR_UNSUPPORTED=2 };
int ssx3_native_audio_host_playback_position(ssx3_native_audio_host *,uint64_t *frames);
/* Latest paired server timing, including real write-to-hardware latency.
 * Queued frames are rounded upward for ring-lead admission. */
int ssx3_native_audio_host_playback_timing(ssx3_native_audio_host *,uint64_t *frames,uint64_t *queued_frames);
/* Server-side stream consumption and write indexes, sampled together; these
 * are not a final DAC playback claim. */
int ssx3_native_audio_host_stream_positions(ssx3_native_audio_host *,uint64_t *read_frames,uint64_t *write_frames);
/* Caller excludes new users before close/destroy. Close joins the actual audio
 * callback before the caller may release owner/backing. Destruction requires
 * a successfully closed object and consumes *owner only on success. After a
 * failed destruction only destruction retry is permitted. */
int ssx3_native_audio_host_close(ssx3_native_audio_host *);
int ssx3_native_audio_host_destroy(ssx3_native_audio_host **owner);
#endif

