#ifndef SSX3_NATIVE_RUNTIME_CANCEL_H
#define SSX3_NATIVE_RUNTIME_CANCEL_H
#include "audio/process/sound_cancel_outcome.h"
#include <errno.h>
struct ssx3_runtime_cancel {unsigned active,cursor,index;struct ssx3_sound_cancel_outcome outcome;};
static inline void ssx3_runtime_cancel_begin(struct ssx3_runtime_cancel *c,int operation_error)
{if(!c->active){c->active=1;c->outcome=(struct ssx3_sound_cancel_outcome){.operation_error=operation_error};}}
static inline void ssx3_runtime_cancel_join(struct ssx3_runtime_cancel *c,const struct ssx3_sound_cancel_outcome *child)
{if(child->operation_error&&!c->outcome.operation_error)c->outcome.operation_error=child->operation_error;
 if(child->cleanup_error&&!c->outcome.cleanup_error)c->outcome.cleanup_error=child->cleanup_error;}
static inline void ssx3_runtime_cancel_cleanup(struct ssx3_runtime_cancel *c,int error)
{if(error&&!c->outcome.cleanup_error)c->outcome.cleanup_error=error;}
static inline int ssx3_runtime_cancel_pending(const struct ssx3_runtime_cancel *c,struct ssx3_sound_cancel_outcome *out,int error)
{*out=c->outcome;return error?error:EBUSY;}
static inline int ssx3_runtime_cancel_wait_child(const struct ssx3_runtime_cancel *c,struct ssx3_sound_cancel_outcome *out,int error,const struct ssx3_sound_cancel_outcome *child)
{int e=ssx3_runtime_cancel_pending(c,out,error);out->pending=child->pending&&!out->operation_error&&!out->cleanup_error;return e;}
static inline int ssx3_runtime_cancel_complete(struct ssx3_runtime_cancel *c,struct ssx3_sound_cancel_outcome *out)
{*out=c->outcome;out->completed=1;*c=(struct ssx3_runtime_cancel){0};return out->cleanup_error;}
#endif
