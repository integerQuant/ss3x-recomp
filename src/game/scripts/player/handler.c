#include "scripts/player/player_script.h"
#include "scripts/player/target.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/player/motion.h"
#include <stddef.h>
#include <errno.h>

/* The update and finish methods are the real 1F7C0 and 26480 operations;
 * their concrete Player/audio dependencies are not substituted here. */
extern int ssx3_player_script_event_update(struct ssx3_native_script_handler *,struct ssx3_native_script_scope *,float,uint32_t,int *);
static int finish(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *scope,
 float time,float elapsed,uint32_t changed,int *error)
{
 if(!h||!scope||!error)return 0;
 struct ssx3_player_script *o=(struct ssx3_player_script *)((char *)h - offsetof(struct ssx3_player_script,handler));
 if(o->retiring){*error=EBUSY;return 0;}
 if(!o->motion){*error=ENODATA;return 0;}
 *error=ssx3_player_script_finish(o,scope,time,elapsed,changed,o->motion);return *error==0;
}
static int accept(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *scope,
 uint32_t command,unsigned char *accepted,int *error)
{
 if(!h||!scope||!accepted||!error)return 0;
 struct ssx3_player_script *o=(struct ssx3_player_script *)((char *)h - offsetof(struct ssx3_player_script,handler));
 if(o->retiring){*error=EBUSY;return 0;}
 const int32_t *roles=scope->task&&scope->task->context&&scope->task->context->descriptor?scope->task->context->descriptor->roles:NULL;
 int result=0;*error=ssx3_player_script_accept(o->player,o->characters,o->service_data,o->players,roles,scope,command,&result);
 if(*error)return 0;*accepted=(unsigned char)result;return 1;
}
const struct ssx3_native_script_handler_ops ssx3_player_script_handler_ops={
 .accept=accept,.update=ssx3_player_script_event_update,.finish=finish
};
