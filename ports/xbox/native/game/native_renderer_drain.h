#ifndef SSX3_NATIVE_RENDERER_DRAIN_H
#define SSX3_NATIVE_RENDERER_DRAIN_H
struct ssx3_renderer_owner;
/* 1BD160. Poll the actual current CPU command bank after resetting the real
 * light provider. A healthy busy bank reports success with *ready==0; no
 * frame, unbind, wait or GPU completion is performed by this predicate. */
int ssx3_renderer_frame_ready(struct ssx3_renderer_owner *,unsigned char *ready);
/* 1C32E0: caller holds the admitted Source actor and the actual process
 * light provider; its backing can be genuinely empty.
 * Success means the current CPU command bank has no allocated
 * records; it does not mean that unrelated GPU work has completed. */
int ssx3_renderer_drain(struct ssx3_renderer_owner *);
#endif
