#include "native_animation_assets.h"
#include <errno.h>

int ssx3_animation_registry_open(struct ssx3_animation_registry *registry)
{
 if(!registry||registry->gate_open)return EINVAL;
 if(registry->source_owners)return EBUSY;
 for(unsigned i=0;i<255;i++)if(registry->bank[i])return EBUSY;
 pthread_mutexattr_t attr;
 int error=pthread_mutexattr_init(&attr);if(error)return error;
 error=pthread_mutexattr_settype(&attr,PTHREAD_MUTEX_RECURSIVE);
 if(!error)error=pthread_mutex_init(&registry->gate,&attr);
 pthread_mutexattr_destroy(&attr);
 if(!error)registry->gate_open=1;
 return error;
}
int ssx3_animation_registry_enter(const struct ssx3_animation_registry *registry)
{
 if(!registry||!registry->gate_open)return EINVAL;
 return pthread_mutex_lock(&((struct ssx3_animation_registry *)registry)->gate);
}
int ssx3_animation_registry_leave(const struct ssx3_animation_registry *registry)
{
 if(!registry||!registry->gate_open)return EINVAL;
 return pthread_mutex_unlock(&((struct ssx3_animation_registry *)registry)->gate);
}
int ssx3_animation_registry_close(struct ssx3_animation_registry *registry)
{
 int error=ssx3_animation_registry_enter(registry);if(error)return error;
 int busy=registry->source_owners!=0;
 for(unsigned i=0;i<255;i++)if(registry->bank[i])busy=1;
 error=ssx3_animation_registry_leave(registry);
 if(error)return error;if(busy)return EBUSY;
 error=pthread_mutex_destroy(&registry->gate);
 if(!error)registry->gate_open=0;
 return error;
}
