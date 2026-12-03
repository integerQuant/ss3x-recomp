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
 * progress. After copying that prefix into the real device callback buffer,
 * the host calls commit once for exactly that prefix. Remaining device bytes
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
typedef struct ssx3_native_audio_host ssx3_native_audio_host;
enum { SSX3_NATIVE_HOST_OK=0,SSX3_NATIVE_HOST_INVALID=-1,
       SSX3_NATIVE_HOST_NOMEM=-2,SSX3_NATIVE_HOST_DEVICE=-3,
       SSX3_NATIVE_HOST_FAULT=-4,SSX3_NATIVE_HOST_BUSY=-5 };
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
                                  ssx3_native_audio_commit commit,void *owner);
int ssx3_native_audio_host_start(ssx3_native_audio_host *);
/* Stop waits for real callbacks to quiesce; does not complete source packets. */
int ssx3_native_audio_host_stop(ssx3_native_audio_host *);
int ssx3_native_audio_host_get_status(ssx3_native_audio_host *,ssx3_native_audio_host_status *);
/* Caller excludes new users before close/destroy. Close joins the actual audio
 * callback before the caller may release owner/backing. Destruction requires
 * a successfully closed object and consumes *owner only on success. After a
 * failed destruction only destruction retry is permitted. */
int ssx3_native_audio_host_close(ssx3_native_audio_host *);
int ssx3_native_audio_host_destroy(ssx3_native_audio_host **owner);
#endif

