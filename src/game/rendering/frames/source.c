#include "rendering/frames/source.h"
#include "rendering/renderer/owner.h"
#include "services/process/execution_manager.h"
#include <errno.h>
int ssx3_renderer_is_source(const struct ssx3_renderer *renderer)
{return renderer&&renderer->owner&&pthread_equal(renderer->owner->source_thread,pthread_self());}
int ssx3_renderer_bind_source_execution(struct ssx3_renderer *renderer,struct ssx3_native_execution_manager **slot)
{
 if(!ssx3_renderer_is_source(renderer)||!slot||!*slot)return 0;
 if(renderer->owner->execution_slot&&renderer->owner->execution_slot!=slot)return 0;
 renderer->owner->execution_slot=slot;return 1;
}
int ssx3_renderer_source_call(struct ssx3_renderer *renderer,void (*operation)(void *),void *context,int *error)
{
 if(!renderer||!renderer->owner||!operation||!error)return 0;*error=0;
 if(ssx3_renderer_is_source(renderer)){operation(context);return 1;}
 struct ssx3_native_execution_manager **slot=renderer->owner->execution_slot;
 if(!slot||!*slot){*error=EPERM;return 0;}
 return ssx3_native_execution_manager_call_source(*slot,operation,context,error);
}
