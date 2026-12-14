#include "scripts/runtime/script_scope.h"
#include "scripts/runtime/script_observer.h"
#include "scripts/runtime/script_program_asset.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>
/* This observer records the actual native ABI. It does not model or admit
 * Player decisions/effects. Registry, scope, dispatch and teardown are real. */
struct probe {
 struct ssx3_native_script_handler handler;
 unsigned updates,finishes;
 float time,elapsed;
 uint32_t changed;
 int fail_finish;
};
static int accept(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *s,
 uint32_t command,unsigned char *accepted,int *error)
{(void)h;(void)s;*accepted=command==6;*error=0;return 1;}
static int update(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *s,
 float time,uint32_t changed,int *error)
{
 (void)s;struct probe *p=(struct probe *)h;
 ++p->updates;p->time=time;p->changed=changed;*error=0;return 1;
}
static int finish(struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *s,
 float time,float elapsed,uint32_t changed,int *error)
{
 (void)s;struct probe *p=(struct probe *)h;
 ++p->finishes;p->time=time;p->elapsed=elapsed;p->changed=changed;
 *error=p->fail_finish?EIO:0;return !p->fail_finish;
}
static const struct ssx3_native_script_handler_ops ops={accept,update,finish};
int ssx3_test_script_scope(void)
{
 struct ssx3_native_script_arena arena={0};
 struct ssx3_native_script_scope scope={0};
 struct ssx3_native_script_observer_registry registry;
 struct probe probe={.handler={.ops=&ops,.registry_slot=SIZE_MAX}};
 struct ssx3_native_script_handler *handlers[]={&probe.handler};
 struct ssx3_native_script_observer_module module={.handlers=handlers,.count=1,
  .registry_slot=SIZE_MAX,.kind=3,.counter_only=1};
 struct ssx3_script_program_command command={.observer_key=6};
 int error=0,result=0;size_t slot=SIZE_MAX;unsigned char animated=0,removed=0;
 ssx3_native_script_observer_registry_init(&registry);
 if(!ssx3_native_script_arena_open(&arena,&error))return error?error:EIO;
 if(!ssx3_native_script_scope_open_program(&scope,&arena,&command,0,&error)){result=error?error:EIO;goto out;}
 if(!ssx3_native_script_observer_module_register(&registry,&module,&slot,&error)){result=error?error:EIO;goto out;}
 struct ssx3_native_script_handler *selected=NULL;
 if(!ssx3_native_script_observer_select(&registry,0,&scope,6,&selected,&error)||
    selected!=&probe.handler||!ssx3_native_script_observer_attach(&registry,selected,&scope,0,&error)){
  result=error?error:EIO;goto out;
 }
 /* Explicit initial mask is input to F1CA0, not a fabricated Player event. */
 scope.changed=32;
 if(!ssx3_native_script_scope_flush(&scope,&animated,&error)||probe.updates!=1||
    probe.finishes!=1||probe.time!=0.0f||probe.elapsed!=0.0f||probe.changed!=32||scope.changed){result=EIO;goto out;}
 uint32_t changed=0;
 if(!ssx3_native_script_scope_update_values(&scope,2.5f,0.125f,&animated,&changed,&error)||
    probe.updates!=1||probe.finishes!=2||probe.time!=2.5f||probe.elapsed!=0.125f||probe.changed){result=EIO;goto out;}
 probe.fail_finish=1;
 if(ssx3_native_script_scope_update_values(&scope,3.0f,0.25f,&animated,&changed,&error)||error!=EIO){result=EIO;goto out;}
 unsigned calls=probe.finishes;
 probe.fail_finish=0;
 if(ssx3_native_script_scope_update_values(&scope,3.0f,0.25f,&animated,&changed,&error)||
    error!=EIO||probe.finishes!=calls){result=EIO;goto out;}
 if(ssx3_native_script_scope_flush(&scope,&animated,&error)||error!=EIO||probe.finishes!=calls)result=EIO;
out:
 if(scope.arena&&!ssx3_native_script_scope_close_curves(&scope,&error))return error?error:EIO;
 if(slot!=SIZE_MAX&&(!ssx3_native_script_observer_module_remove(&registry,slot,&removed,&error)||!removed))return error?error:EIO;
 if(!ssx3_native_script_arena_close(&arena))return EBUSY;
 if(module.active_groups||probe.handler.scope)return EIO;
 return result;
}
