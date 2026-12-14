#include "scripts/runtime/script_observer.h"
#include "scripts/runtime/script_scope.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_embedded.h"
#include "audio/process/sound_cancel_outcome.h"
#include <errno.h>
#include <string.h>
void ssx3_native_script_observer_registry_init(struct ssx3_native_script_observer_registry *r)
{memset(r,0,sizeof *r);for(size_t i=0;i<30;i++){
 r->entries[i].script_id=r->entries[i].active_script_id=-1;r->entries[i].module_slot=SIZE_MAX;
}}
int ssx3_native_script_observer_module_register(struct ssx3_native_script_observer_registry *registry,struct ssx3_native_script_observer_module *module,size_t *slot,int *error)
{
 if(!registry||!module||!slot||!error||(!module->handlers&&module->count))return 0;*error=0;
 if(module->removing){*error=EBUSY;return 0;}
 size_t m=0;while(m<20&&registry->modules[m]&&registry->modules[m]!=module)++m;
 if(m==20){*error=ENOSPC;return 0;}
 if(registry->modules[m]==module&&module->registered==module->count){*error=EBUSY;return 0;}
 if(!registry->modules[m])registry->modules[m]=module;
 module->registry_slot=m;
 *slot=m;
 while(module->registered<module->count){
  struct ssx3_native_script_handler *handler=module->handlers[module->registered];
  if(!handler||!handler->ops||!handler->ops->accept){*error=EINVAL;return 0;}
  for(size_t j=0;j<30;j++)if(registry->entries[j].handler==handler){*error=EBUSY;return 0;}
  size_t i=0;while(i<30&&registry->entries[i].handler)++i;
  if(i==30){*error=ENOSPC;return 0;}
  registry->entries[i].handler=handler;registry->entries[i].module_slot=m;
  handler->registry_slot=i;++module->registered;
 }
 return 1;
}
int ssx3_native_script_observer_module_remove_continue(struct ssx3_native_script_observer_registry *registry,size_t slot,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);if(!registry||slot>=20)return EINVAL;
 struct ssx3_native_script_observer_module *module=registry->modules[slot];if(!module){out->completed=1;return 0;}
 out->operation_error=module->remove_operation_error;out->cleanup_error=module->remove_cleanup_error;
 for(size_t n=0;n<module->registered;n++)if(module->handlers[n]&&module->handlers[n]->view_borrowers)return EBUSY;
 module->removing=1;
 for(size_t n=0;n<module->registered;n++){
  struct ssx3_native_script_handler *handler=module->handlers[n];if(!handler)return EINVAL;size_t i=handler->registry_slot;
  if(i==SIZE_MAX)continue;if(i>=30||registry->entries[i].handler!=handler)return EINVAL;if(handler->view_borrowers)return EBUSY;
  if(registry->entries[i].state){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_native_script_observer_detach_continue(registry,handler,&child);
   if(child.operation_error&&!module->remove_operation_error)module->remove_operation_error=child.operation_error;
   if(child.cleanup_error&&!module->remove_cleanup_error)module->remove_cleanup_error=child.cleanup_error;
   out->operation_error=module->remove_operation_error;out->cleanup_error=module->remove_cleanup_error;if(!child.completed)return e?e:EBUSY;
  }
  registry->entries[i]=(struct ssx3_native_script_observer_entry){.script_id=-1,.active_script_id=-1,.module_slot=SIZE_MAX};handler->registry_slot=SIZE_MAX;
 }
 module->registered=0;module->removing=0;module->registry_slot=SIZE_MAX;registry->modules[slot]=NULL;
 *out=(struct ssx3_sound_cancel_outcome){1,module->remove_operation_error,module->remove_cleanup_error};
 module->remove_operation_error=module->remove_cleanup_error=0;return out->cleanup_error;
}
int ssx3_native_script_observer_module_remove(struct ssx3_native_script_observer_registry *registry,size_t slot,unsigned char *removed,int *error)
{
 if(!removed||!error)return 0;struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_script_observer_module_remove_continue(registry,slot,&out);
 *removed=(unsigned char)out.completed;*error=out.completed&&out.operation_error?out.operation_error:e;return out.completed&&!*error;
}
static int matching_group(const struct ssx3_native_script_observer_registry *r,size_t module,int32_t id)
{
 const struct ssx3_native_script_observer_module *m=r->modules[module];
 for(size_t n=0;n<m->registered;n++){
  size_t i=m->handlers[n]->registry_slot;
  if(i<30&&r->entries[i].handler&&r->entries[i].active_script_id==id)return 1;
 }
 return 0;
}
static int supports_groups(const struct ssx3_native_script_observer_module *module)
{return module->counter_only||(module->ops&&module->ops->enter&&(module->ops->leave||module->ops->leave_continue));}
int ssx3_native_script_observer_attach(struct ssx3_native_script_observer_registry *r,struct ssx3_native_script_handler *h,struct ssx3_native_script_scope *scope,int32_t id,int *error)
{
 if(!r||!h||!scope||!error)return 0;*error=0;size_t i=h->registry_slot;
 if(i>=30||r->entries[i].handler!=h||r->entries[i].state||h->scope||h->view_borrowers||scope->observer){*error=EINVAL;return 0;}
 size_t m=r->entries[i].module_slot;
 if(m>=20||!r->modules[m]||!supports_groups(r->modules[m])){*error=ENOTSUP;return 0;}
 struct ssx3_native_script_observer_module *module=r->modules[m];
 if(module->removing){*error=EBUSY;return 0;}
 /* A native error must retire its real partial join before that module can
  * accept another scope. This is operation admission, not a value observer. */
 for(size_t n=0;n<module->registered;n++){
  struct ssx3_native_script_handler *member=module->handlers[n];
  size_t slot=member->registry_slot;
  if(slot<30&&r->entries[slot].state>1){*error=EBUSY;return 0;}
  /* Other-task preemption is still unconverted. In particular, an early
   * detached handler remains owned by its retiring camera until removal. */
  if(member->view_borrowers&&(!member->scope||member->scope->task!=scope->task)){*error=EBUSY;return 0;}
 }
 if(module->kind==4&&!scope->constructed){*error=EINVAL;return 0;}
 int first=!matching_group(r,m,id);
 /* F4700 establishes the handler's scope before the module virtual call;
  * F4420 publishes the live entry only after that call returns. */
 h->scope=scope;scope->observer=h;scope->observer_registry=r;
 r->entries[i].active_script_id=id;r->entries[i].state=2;
 if(first){
  ++module->active_groups;
  if(!module->counter_only){
   h->join_busy=1;int ok=module->ops->enter(module,scope,id,error);h->join_busy=0;
   if(!ok){if(!*error)*error=EIO;if(!r->entries[i].operation_error)r->entries[i].operation_error=*error;return 0;}
  }
 }
 if(h->ops->joined){
  h->join_busy=1;int ok=h->ops->joined(h,scope,error);h->join_busy=0;
  if(!ok){if(!*error)*error=EIO;if(!r->entries[i].operation_error)r->entries[i].operation_error=*error;return 0;}
 }
 r->entries[i].state=1;return 1;
}
static int observer_detach(struct ssx3_native_script_observer_registry *r,struct ssx3_native_script_handler *h,int retiring,int *error,struct ssx3_sound_cancel_outcome *out)
{
 if(!r||!h||!error)return 0;*error=0;size_t i=h->registry_slot;
 if(i>=30||r->entries[i].handler!=h||!r->entries[i].state||!h->scope){*error=EINVAL;return 0;}
 if(h->join_busy){*error=EBUSY;return 0;}
 if(retiring&&(!h->scope->task||!h->scope->task->retiring)){*error=EINVAL;return 0;}
 size_t m=r->entries[i].module_slot;
 if(m>=20||!r->modules[m]||!supports_groups(r->modules[m])){*error=ENOTSUP;return 0;}
 struct ssx3_native_script_observer_module *module=r->modules[m];
 struct ssx3_native_script_observer_entry *entry=&r->entries[i];
 /* Direct close cannot invalidate a live camera. During whole-task
  * retirement only, the converted composite removes it at last-group leave. */
 if(h->view_borrowers){
  if(!retiring)for(size_t n=0;n<module->registered;n++){
   size_t other=module->handlers[n]->registry_slot;
   if(other<30&&other!=i&&r->entries[other].active_script_id==entry->active_script_id){*error=EBUSY;return 0;}
  }
  /* Only the converted composite leave is known not to frame the camera
   * before removing it. Other borrowed callback domains still refuse. */
  int supported=0;
  if(r->embedded)for(unsigned c=0;c<2;c++){
   struct ssx3_native_script_composite *composite=&r->embedded->composite[c];
   if(module!=&composite->module)continue;
   for(unsigned n=0;n<9;n++)if(h==&composite->subordinate[n].handler)supported=1;
  }
  if(!supported){*error=ENOTSUP;return 0;}
 }
 if(entry->state!=3){
  int32_t id=entry->active_script_id;entry->active_script_id=-1;entry->state=3;
  entry->retiring_script_id=id;entry->ending_group=!matching_group(r,m,id);entry->leave_completed=0;
  if(h->scope->native_error&&!entry->operation_error)entry->operation_error=h->scope->native_error;
  if(entry->ending_group)--module->active_groups;
 }
 if(entry->ending_group&&!module->counter_only&&!entry->leave_completed){struct ssx3_sound_cancel_outcome child={0};
  h->join_busy=1;
  if(module->ops->leave_continue)*error=module->ops->leave_continue(module,h->scope,entry->retiring_script_id,&child);
  else {int ok=module->ops->leave(module,h->scope,entry->retiring_script_id,error);child.completed=ok!=0;if(ok)child.cleanup_error=*error;}
  h->join_busy=0;
  if(child.operation_error&&!entry->operation_error)entry->operation_error=child.operation_error;
  if(child.cleanup_error&&!entry->cleanup_error)entry->cleanup_error=child.cleanup_error;
  if(!child.completed){if(!*error)*error=EBUSY;return 0;}entry->leave_completed=1;
 }
 if(h->view_borrowers&&!retiring){*error=EBUSY;return 0;}
 h->scope->observer=NULL;h->scope->observer_registry=NULL;h->scope=NULL;
 entry->state=0;entry->ending_group=entry->leave_completed=0;entry->retiring_script_id=-1;
 *out=(struct ssx3_sound_cancel_outcome){1,entry->operation_error,entry->cleanup_error};entry->operation_error=entry->cleanup_error=0;
 if(h->ops->left)h->ops->left(h);return 1;
}
static int detach_continue(struct ssx3_native_script_observer_registry *r,struct ssx3_native_script_handler *h,int retiring,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);int e=0,done=observer_detach(r,h,retiring,&e,out);
 if(done)return out->cleanup_error;
 if(r&&h&&h->registry_slot<30&&r->entries[h->registry_slot].handler==h){
  out->operation_error=r->entries[h->registry_slot].operation_error;out->cleanup_error=r->entries[h->registry_slot].cleanup_error;}
 return e?e:EBUSY;
}
int ssx3_native_script_observer_detach_continue(struct ssx3_native_script_observer_registry *r,struct ssx3_native_script_handler *h,struct ssx3_sound_cancel_outcome *out)
{return detach_continue(r,h,0,out);}
int ssx3_native_script_observer_detach_retiring_continue(struct ssx3_native_script_observer_registry *r,struct ssx3_native_script_handler *h,struct ssx3_sound_cancel_outcome *out)
{return detach_continue(r,h,1,out);}
int ssx3_native_script_observer_detach(struct ssx3_native_script_observer_registry *r,struct ssx3_native_script_handler *h,int *error)
{
 if(!error)return 0;struct ssx3_sound_cancel_outcome out={0};int e=detach_continue(r,h,0,&out);
 *error=out.completed&&out.operation_error?out.operation_error:e;return out.completed&&!*error;
}
int ssx3_native_script_observer_detach_retiring(struct ssx3_native_script_observer_registry *r,struct ssx3_native_script_handler *h,int *error)
{
 if(!error)return 0;struct ssx3_sound_cancel_outcome out={0};int e=detach_continue(r,h,1,&out);
 *error=out.completed&&out.operation_error?out.operation_error:e;return out.completed&&!*error;
}
int ssx3_native_script_observer_select(
 struct ssx3_native_script_observer_registry *registry,int32_t script_id,
 struct ssx3_native_script_scope *scope,uint32_t command,
 struct ssx3_native_script_handler **selected,int *error)
{
 if(!registry||!scope||!selected||!error)return 0;*error=0;*selected=NULL;
 /* F9DE0 publishes these real owners before their command selectors can
  * be treated as absent. Preserve the separately owned command5 path. */
 if(command==4&&!registry->embedded){*error=ENOTSUP;return 0;}
 if(registry->embedded){
  if((int32_t)command<=4)for(unsigned i=0;i<2;i++){
   const struct ssx3_native_script_observer_module *m=&registry->embedded->composite[i].module;
   if(m->registered!=m->count||m->registry_slot>=20||registry->modules[m->registry_slot]!=m){*error=ENOTSUP;return 0;}
  }
  if(command==6||command==7){const struct ssx3_native_script_observer_module *m=command==6?&registry->embedded->six.module:&registry->embedded->four_channel.module;
   if(m->registered!=m->count||m->registry_slot>=20||registry->modules[m->registry_slot]!=m){*error=ENOTSUP;return 0;}}
 }
 struct ssx3_native_script_handler *captured[30];size_t count=0;
 for(size_t i=0;i<30;i++){
  const struct ssx3_native_script_observer_entry *entry=&registry->entries[i];
  if(entry->handler&&!entry->state&&!entry->handler->view_borrowers&&(entry->script_id<0||entry->script_id==script_id))
   captured[count++]=entry->handler;
 }
 for(size_t i=0;i<count;i++){
  struct ssx3_native_script_handler *handler=captured[i];
  unsigned char accepted=0;
  if(!handler->ops->accept(handler,scope,command,&accepted,error)){
   if(!*error)*error=EIO;return 0;
  }
  if(accepted){*selected=handler;return 1;}
 }
 return 1;
}
