#include "host_time.h"
#include "native_audio_thread.h"
#include "native_actor.h"
#include "native_audio_tick_owner.h"
#include "native_audio_output_owner.h"
#include "native_audio_engine.h"
#include "native_audio_host.h"
#include "native_music_voice.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sched.h>
struct ssx3_audio_thread {
 pthread_t thread;
 struct ssx3_audio_tick_owner *tick;
 _Atomic int stop;
 uint32_t deadline;
 _Atomic int finished,error;
 int joined,output_held;
};
static int time_ms(uint32_t *value)
{
 struct timespec now;int clock_error=ssx3_host_monotonic(&now);if(clock_error)return clock_error;
 *value=(uint32_t)((uint64_t)now.tv_sec*1000u+(uint32_t)(now.tv_nsec/1000000));return 0;
}
static int sleep_ms(uint32_t milliseconds)
{
 if(!milliseconds){int result=sched_yield();return result?errno:0;}
 struct timespec wait={(time_t)(milliseconds/1000u),(long)(milliseconds%1000u)*1000000L};
 while(nanosleep(&wait,&wait)){if(errno!=EINTR)return errno;}
 return 0;
}
static void *audio_thread_main(void *owner)
{
 struct ssx3_audio_thread *t=owner;
 if(!ssx3_native_numeric_thread_init()){
  int expected=0;atomic_compare_exchange_strong(&t->tick->error,&expected,EINVAL);
  atomic_store_explicit(&t->error,EINVAL,memory_order_relaxed);
  atomic_store_explicit(&t->finished,1,memory_order_release);return NULL;
 }
 uint32_t deadline=t->deadline;int e=0;
 while(!atomic_load_explicit(&t->stop,memory_order_acquire)){
  e=ssx3_audio_tick_pre_output(t->tick);if(e)break;
  struct ssx3_native_audio_voice *voice=ssx3_audio_output_owner_voice(t->tick->output);
  uint32_t position;
  int cursor=voice?ssx3_native_audio_voice_input_position(voice,&position):SSX3_NATIVE_HOST_INVALID;
  if(cursor!=SSX3_NATIVE_HOST_OK){e=ssx3_audio_tick_fail(t->tick,cursor==SSX3_NATIVE_CURSOR_NOT_READY?EAGAIN:EIO);break;}
  /* 25B768 uses max(32 PCM frames, block align) and wraps this exact ring. */
  uint32_t write_position=position+32u*12u;if(write_position>=2400u*12u)write_position-=2400u*12u;
  e=ssx3_audio_tick_output(t->tick,write_position);if(e)break;
  uint32_t now;e=time_ms(&now);if(e)break;
  uint32_t bits=deadline-now;int32_t remaining;memcpy(&remaining,&bits,sizeof remaining);
  deadline+=10u;
  e=sleep_ms(remaining<0?1u:(uint32_t)remaining);if(e)break;
 }
 /* Source joins and movie packet waits observe the live tick owner. Publish
  * failures outside the tick itself too (clock, sleep, or thread setup). */
 if(e){int expected=0;atomic_compare_exchange_strong(&t->tick->error,&expected,e);}
 atomic_store_explicit(&t->error,e,memory_order_relaxed);
 atomic_store_explicit(&t->finished,1,memory_order_release);return NULL;
}
int ssx3_audio_thread_start(struct ssx3_audio_thread **out,struct ssx3_audio_tick_owner *tick,int *priority_error)
{
 if(!out||*out||!tick||!tick->actor||!tick->output||!priority_error)return EINVAL;
 *priority_error=0;
 struct ssx3_audio_thread *t=calloc(1,sizeof *t);if(!t)return ENOMEM;
 t->tick=tick;atomic_init(&t->stop,0);atomic_init(&t->finished,0);atomic_init(&t->error,0);
 int e=time_ms(&t->deadline);if(e){free(t);return e;}
 e=ssx3_native_audio_actor_lock(tick->actor);if(e){free(t);return e;}
 if(tick->thread_owned||tick->pending||tick->error){ssx3_native_audio_actor_unlock(tick->actor);free(t);return EBUSY;}
 e=ssx3_audio_output_owner_retain_thread(tick->output);
 if(e){ssx3_native_audio_actor_unlock(tick->actor);free(t);return e;}
 t->output_held=1;
 tick->thread_owned=1;
 e=pthread_create(&t->thread,NULL,audio_thread_main,t);
 if(e){tick->thread_owned=0;ssx3_audio_output_owner_release_thread(tick->output);t->output_held=0;}
 int unlock=ssx3_native_audio_actor_unlock(tick->actor);
 if(e){free(t);return e;}
 *out=t;
 /* 1922D8 requests the worker priority after creation and ignores that
  * result. Ask the native scheduler for a real real-time audio priority;
  * preserve its actual failure while retaining the already-running thread. */
 int priority=sched_get_priority_max(SCHED_RR);
 if(priority<0)*priority_error=errno;
 else {struct sched_param request={.sched_priority=priority};
  *priority_error=pthread_setschedparam(t->thread,SCHED_RR,&request);}
 return unlock;
}
int ssx3_audio_thread_status(struct ssx3_audio_thread *t,int *finished,int *thread_error)
{
 if(!t||!finished||!thread_error)return EINVAL;
 *finished=atomic_load_explicit(&t->finished,memory_order_acquire);
 *thread_error=*finished?atomic_load_explicit(&t->error,memory_order_relaxed):0;
 return 0;
}
int ssx3_audio_thread_stop(struct ssx3_audio_thread **owner,int *thread_error)
{
 if(!owner||!*owner||!thread_error)return EINVAL;
 struct ssx3_audio_thread *t=*owner;
 if(pthread_equal(t->thread,pthread_self()))return EDEADLK;
 int gate=ssx3_native_audio_actor_lock(t->tick->actor);if(gate)return gate;
 int reentry=t->tick->actor->suspended&&t->tick->actor->callback_executing;
 gate=ssx3_native_audio_actor_unlock(t->tick->actor);if(gate)return gate;
 if(reentry)return EDEADLK;
 atomic_store_explicit(&t->stop,1,memory_order_release);
 if(!t->joined){
  while(!atomic_load_explicit(&t->finished,memory_order_acquire)){
   int native=0;if(!ssx3_native_actor_service_current(&native))return native?native:EIO;
   if(!atomic_load_explicit(&t->finished,memory_order_acquire)){
    struct timespec delay={.tv_sec=0,.tv_nsec=1000000};
    while(nanosleep(&delay,&delay)&&errno==EINTR){}
   }
  }
  int e=pthread_join(t->thread,NULL);if(e)return e;t->joined=1;
 }
 int e=ssx3_native_audio_actor_lock(t->tick->actor);if(e)return e;
 if(t->output_held){e=ssx3_audio_output_owner_release_thread(t->tick->output);if(e){ssx3_native_audio_actor_unlock(t->tick->actor);return e;}t->output_held=0;}
 t->tick->thread_owned=0;e=ssx3_native_audio_actor_unlock(t->tick->actor);if(e)return e;
 *thread_error=atomic_load_explicit(&t->error,memory_order_relaxed);free(t);*owner=NULL;return 0;
}
