#ifndef SSX3_NATIVE_SCRIPT_HANDLER_SIX_H
#define SSX3_NATIVE_SCRIPT_HANDLER_SIX_H
#include "scripts/runtime/script_observer.h"
/* F6330 owns one handler; its F6370 selection accepts command 6. */
struct ssx3_native_script_handler_six {
 struct ssx3_native_script_handler handler;
 struct ssx3_native_script_handler *members[1];
 struct ssx3_native_script_observer_module module;
};
void ssx3_native_script_handler_six_construct(struct ssx3_native_script_handler_six *);
/* F6380 performs F72C0's two live value getters on local zero; the real
 * observer attachment has already admitted the scope and its first value. */
int ssx3_native_script_handler_six_update(struct ssx3_native_script_handler_six *,struct ssx3_native_script_scope *,int *native_error);
#endif
