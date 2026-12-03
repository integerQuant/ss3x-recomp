#include "native_grid_class4_owner.h"
#include "native_grid_class4_activation.h"
#include <errno.h>
int ssx3_wscript_object_controller_finish(struct ssx3_wscript_process *,struct ssx3_grid_object *,int *handled);
/* 1D64F0(1): invoke the real lane-4 script if present; otherwise perform
 * the actual actor destruction and Source object-flag restoration. */
int ssx3_grid_class4_finish_controller(struct ssx3_grid_class4_actor *a)
{
 if(!a||!a->script||!a->object)return EINVAL;
 int handled=0;int e=ssx3_wscript_object_controller_finish(a->script,a->object,&handled);if(e||handled)return e;
 struct ssx3_grid_class4_actor *owner=a;return ssx3_grid_class4_close(&owner);
}
