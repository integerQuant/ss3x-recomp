#ifndef SSX3_NATIVE_SOUND_CONTEXT_H
#define SSX3_NATIVE_SOUND_CONTEXT_H
#include "audio/process/event.h"
#include <stdint.h>
#include <stddef.h>
#include <errno.h>
#include <stdatomic.h>
/* An actual dynamic position owner starts with references=1 and a destructor.
 * Source serializes transfers. The construction reference may retire after
 * unpublication; live monitor captures retain the real CPU backing separately. */
struct ssx3_sound_attachment_owner {
 atomic_size_t references;void (*destroy)(void *);void *receiver;
};
static inline int ssx3_sound_attachment_owner_retain(struct ssx3_sound_attachment_owner *o)
{if(!o)return 0;if(!o->destroy)return EINVAL;size_t n=atomic_load_explicit(&o->references,memory_order_acquire);
 for(;;){if(!n)return EINVAL;if(n==SIZE_MAX)return EOVERFLOW;
  if(atomic_compare_exchange_weak_explicit(&o->references,&n,n+1,memory_order_acq_rel,memory_order_acquire))return 0;}}
static inline void ssx3_sound_attachment_owner_release(struct ssx3_sound_attachment_owner *o)
{if(o&&atomic_fetch_sub_explicit(&o->references,1,memory_order_acq_rel)==1)o->destroy(o->receiver);}
struct ssx3_sound_context_attachment {float values[4];struct ssx3_sound_attachment_owner *owner;const float *vector;};
struct ssx3_player;
enum ssx3_sound_subject_kind {SSX3_SOUND_SUBJECT_NONE,SSX3_SOUND_SUBJECT_PLAYER,SSX3_SOUND_SUBJECT_CATEGORY};
struct ssx3_sound_subject {enum ssx3_sound_subject_kind kind;union {struct ssx3_player *player;int32_t category;} value;};
struct ssx3_sound_bank_monitor;
struct ssx3_sound_monitor_callback_result {int native_error;unsigned completed;};
typedef struct ssx3_sound_monitor_callback_result (*ssx3_sound_monitor_method)(void *,struct ssx3_sound_bank_monitor *,float);
/* The original member-function descriptor is resolved by its converted
 * producer. Execution borrows the actual native receiver, never a guest
 * function address or an offset into a represented object. */
struct ssx3_sound_monitor_callback {
 ssx3_sound_monitor_method invoke;
 void *receiver;
};
struct ssx3_sound_delay { int32_t values[4]; };
/* Direct native owners for the four live 1068D0 context frames. */
struct ssx3_sound_context {
 struct ssx3_audio_event_request defaults,*current;
 unsigned push_blocked;
 int32_t depth;
 uint8_t *position_static,*external_volume,*close_on_end,*two_player_pan;
 int32_t *base_volume,*viewport,*vanish,*radius,*map_to_max_volume,*two_player_side;
 float **volume_control;
 struct ssx3_sound_context_attachment **attachment;
 struct ssx3_sound_subject *subject;
 struct ssx3_sound_delay *delay;
 /* 202A0 clears the member-function descriptor on each new context frame. */
 struct ssx3_sound_monitor_callback frame_control[4];
 int32_t frame_flag[4];
};
/* The enclosing 10C8F0 owner must be zero-initialized at its real allocation.
 * On an allocation error all obtained fields remain owned for close. */
int ssx3_sound_context_construct(struct ssx3_sound_context *);
int ssx3_sound_context_push(struct ssx3_sound_context *);
int ssx3_sound_context_pop(struct ssx3_sound_context *);
/*FF660 mutates the actual current frame and its cached base volume. */
int ssx3_sound_context_scale_volume(struct ssx3_sound_context *,float scale);
void ssx3_sound_context_close(struct ssx3_sound_context *);
#endif
