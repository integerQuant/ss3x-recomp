#include "scripts/runtime/script_handler_six.h"
#include "scripts/runtime/script_scope.h"
#include <string.h>
static int accept(struct ssx3_native_script_handler *handler,struct ssx3_native_script_scope *scope,uint32_t command,unsigned char *accepted,int *error)
{(void)handler;(void)scope;*accepted=(unsigned char)(command==6);*error=0;return 1;}
static int update(struct ssx3_native_script_handler *handler,struct ssx3_native_script_scope *scope,float time,uint32_t changed,int *error)
{(void)time;(void)changed;return ssx3_native_script_handler_six_update((struct ssx3_native_script_handler_six *)handler,scope,error);}
/* The selected virtual +C is the original 1FB20 RET. */
static int finish(struct ssx3_native_script_handler *handler,struct ssx3_native_script_scope *scope,float time,float elapsed,uint32_t changed,int *error)
{(void)handler;(void)scope;(void)time;(void)elapsed;(void)changed;*error=0;return 1;}
static const struct ssx3_native_script_handler_ops operations={.accept=accept,.update=update,.finish=finish};
void ssx3_native_script_handler_six_construct(struct ssx3_native_script_handler_six *owner)
{
 memset(owner,0,sizeof *owner);owner->handler.ops=&operations;owner->handler.registry_slot=SIZE_MAX;
 owner->members[0]=&owner->handler;owner->module.handlers=owner->members;owner->module.count=1;owner->module.registry_slot=SIZE_MAX;owner->module.kind=4;owner->module.counter_only=1;
}
int ssx3_native_script_handler_six_update(struct ssx3_native_script_handler_six *owner,struct ssx3_native_script_scope *scope,int *error)
{
 if(!owner||!scope||!error)return 0;
 struct ssx3_native_script_value_view value;
 ssx3_native_script_scope_first_value(scope,&value);*error=0;return 1;
}
