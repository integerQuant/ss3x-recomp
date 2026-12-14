#ifndef SSX3_NATIVE_SCRIPT_OBSERVER_H
#define SSX3_NATIVE_SCRIPT_OBSERVER_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_sound_cancel_outcome;
struct ssx3_native_script_scope;
struct ssx3_native_script_handler;
/* Actual game handler virtual operation; concrete native handlers must own
 * their bodies and stay alive until the Source operation returns. */
struct ssx3_native_script_handler_ops {
 int (*accept)(struct ssx3_native_script_handler *,struct ssx3_native_script_scope *,uint32_t command,unsigned char *accepted,int *native_error);
 int (*update)(struct ssx3_native_script_handler *,struct ssx3_native_script_scope *,float time,uint32_t changed,int *native_error);
 int (*finish)(struct ssx3_native_script_handler *,struct ssx3_native_script_scope *,float time,float elapsed,uint32_t changed,int *native_error);
 /* Concrete F4770/F4800 work following the base observer join/leave. */
 int (*joined)(struct ssx3_native_script_handler *,struct ssx3_native_script_scope *,int *native_error);
 void (*left)(struct ssx3_native_script_handler *);
};
struct ssx3_native_script_handler {const struct ssx3_native_script_handler_ops *ops;size_t registry_slot;struct ssx3_native_script_scope *scope;unsigned join_busy,view_borrowers;};
struct ssx3_native_script_observer_module;
/* Concrete game modules own these typed virtual effects. The registry performs
 * F4930/F4940's counter change once, before the corresponding operation.
 * A failed enter retains the real scope; leave must retire its partial effects.
 * A failed leave retains its continuation and is retried without another
 * counter change. Scope/module storage outlives every such operation. */
struct ssx3_native_script_module_ops {
 int (*enter)(struct ssx3_native_script_observer_module *,struct ssx3_native_script_scope *,int32_t script_id,int *native_error);
 int (*leave)(struct ssx3_native_script_observer_module *,struct ssx3_native_script_scope *,int32_t script_id,int *native_error);
 int (*leave_continue)(struct ssx3_native_script_observer_module *,struct ssx3_native_script_scope *,int32_t,struct ssx3_sound_cancel_outcome *);
};
/* The embedded game modules own their actual handler objects and keep this
 * ordered native pointer array alive until module removal completes. */
struct ssx3_native_script_observer_module {
 struct ssx3_native_script_handler **handlers;
 size_t count,registered;
 size_t registry_slot;
 int32_t kind;
 unsigned removing;int remove_operation_error,remove_cleanup_error;
 unsigned counter_only;
 uint32_t active_groups;
 const struct ssx3_native_script_module_ops *ops;
};
struct ssx3_native_script_observer_entry {
 struct ssx3_native_script_handler *handler;
 int32_t state,script_id,active_script_id;
 size_t module_slot;
 /* Native failure continuation at the actual attachment/retirement boundary;
  * live state remains1, inactive0;2/3 retain incomplete enter/leave owners. */
 int32_t retiring_script_id;
 unsigned ending_group,leave_completed;int operation_error,cleanup_error;
};
struct ssx3_native_script_embedded;
struct ssx3_native_script_observer_registry {
 struct ssx3_native_script_embedded *embedded;
 struct ssx3_native_script_observer_module *modules[20];
 struct ssx3_native_script_observer_entry entries[30];
};
int ssx3_native_script_observer_module_remove_continue(struct ssx3_native_script_observer_registry *,size_t,struct ssx3_sound_cancel_outcome *);
int ssx3_native_script_observer_detach_continue(struct ssx3_native_script_observer_registry *,struct ssx3_native_script_handler *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_script_observer_detach_retiring_continue(struct ssx3_native_script_observer_registry *,struct ssx3_native_script_handler *,struct ssx3_sound_cancel_outcome *);
void ssx3_native_script_observer_registry_init(struct ssx3_native_script_observer_registry *);
/* F4520/F43B0 publishes the module before its handlers, in physical slot
 * order. A failure retains the already-published module and handlers. */
int ssx3_native_script_observer_module_register(struct ssx3_native_script_observer_registry *,struct ssx3_native_script_observer_module *,size_t *module_slot,int *native_error);
/* F4580/F43E0 detaches a live or partially attached scope through its real
 * module operations before clearing the entry. Failure retains the owner. */
int ssx3_native_script_observer_module_remove(struct ssx3_native_script_observer_registry *,size_t module_slot,unsigned char *removed,int *native_error);
int ssx3_native_script_observer_attach(struct ssx3_native_script_observer_registry *,struct ssx3_native_script_handler *,struct ssx3_native_script_scope *,int32_t script_id,int *native_error);
/* F2810-only detach after whole-task retirement admission. */
int ssx3_native_script_observer_detach_retiring(struct ssx3_native_script_observer_registry *,struct ssx3_native_script_handler *,int *native_error);
int ssx3_native_script_observer_detach(struct ssx3_native_script_observer_registry *,struct ssx3_native_script_handler *,int *native_error);
/* F41D0/F3810: capture candidates in slot order before any virtual call,
 * then return the first real handler accepting this scope. Actor admission
 * establishes every captured handler's lifetime through the call. */
/* Success with *selected==NULL is a genuine decline. Missing native target
 * ownership or other admission failures return zero and native_error. */
int ssx3_native_script_observer_select(
 struct ssx3_native_script_observer_registry *,int32_t script_id,
 struct ssx3_native_script_scope *,uint32_t command,
 struct ssx3_native_script_handler **selected,int *native_error);
#endif
