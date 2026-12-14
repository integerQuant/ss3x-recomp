#include "services/process/process_callbacks.h"
#include <string.h>
void ssx3_process_callbacks_init(struct ssx3_process_callbacks *s,struct ssx3_native_actor *actor)
{ memset(s,0,sizeof *s);s->actor=actor;atomic_init(&s->tick,0);atomic_init(&s->elapsed_ticks,0);atomic_init(&s->error,0); }
void ssx3_process_callbacks_delivered_tick(struct ssx3_process_callbacks *s)
{ atomic_fetch_add_explicit(&s->tick,1,memory_order_relaxed); }
int ssx3_process_callbacks_is_actor(const struct ssx3_process_callbacks *s)
{ return ssx3_native_actor_is_current(s->actor); }
int ssx3_process_callbacks_register(struct ssx3_process_callbacks *s,ssx3_process_callback callback,
 void *context,uint32_t interval,uint32_t delay)
{
 if (!callback) return 0;
 if (interval==UINT32_MAX) interval=0;else if (!interval) interval=1;
 unsigned skip=s->registration_depth++,selected=16;
 for (unsigned i=0;i<16;i++) {
  if (s->slots[i].callback==callback) selected=i;
  else if (!s->slots[i].callback && selected==16) {if (skip) --skip;else selected=i;}
 }
 if (selected<16) {
  struct ssx3_process_callback_slot *p=&s->slots[selected];
  p->interval=interval;p->callback=callback;p->context=context;
  p->deadline=atomic_load_explicit(&s->tick,memory_order_relaxed)+delay;p->active=0;
 }
 --s->registration_depth;return selected<16;
}
void ssx3_process_callbacks_remove(struct ssx3_process_callbacks *s,ssx3_process_callback callback,void *context)
{
 (void)context;
 for(unsigned i=0;i<16;i++) if(s->slots[i].callback==callback) {
  s->slots[i].callback=0;return;
 }
}
uint32_t ssx3_process_callbacks_dispatch(struct ssx3_process_callbacks *s,uint32_t argument)
{
 uint32_t result=0;s->dispatch_tick=atomic_load_explicit(&s->tick,memory_order_relaxed);
 for(unsigned i=0;i<16;i++) {
  struct ssx3_process_callback_slot *p=&s->slots[i];
  uint32_t now=atomic_load_explicit(&s->tick,memory_order_relaxed);
  if(!p->callback || (int32_t)now<(int32_t)p->deadline || p->active) continue;
  p->active=1;result|=p->callback(p->context,argument,now-p->deadline);
  now=atomic_load_explicit(&s->tick,memory_order_relaxed);
  p->deadline=now+p->interval;p->active=0;
 }
 return result;
}
