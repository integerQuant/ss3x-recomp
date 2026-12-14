#ifndef SSX3_NATIVE_AUDIO_THREAD_H
#define SSX3_NATIVE_AUDIO_THREAD_H
struct ssx3_audio_tick_owner;
struct ssx3_audio_thread;
/* Private candidate for 1921D0/1922A0. It uses the actual accepted ring-input
 * consumption position. Hardware-list, callback and layer owners still need
 * joining before a production caller may start it. The native priority request is
 * reported separately and does not revoke the worker on failure; its native
 * scheduling-policy equivalence still requires review. The tick,
 * voice, actor and output owners remain live until the actual thread joins.
 * Do not hold the sound actor lock across stop/join. If start returns an
 * error after creating the worker, *out retains the partial owner. */
int ssx3_audio_thread_start(struct ssx3_audio_thread **,struct ssx3_audio_tick_owner *,int *priority_error);
/* The caller retains the thread owner through this lock-free observation. */
int ssx3_audio_thread_status(struct ssx3_audio_thread *,int *finished,int *thread_error);
int ssx3_audio_thread_stop(struct ssx3_audio_thread **,int *thread_error);
#endif
