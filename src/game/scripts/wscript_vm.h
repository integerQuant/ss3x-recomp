#ifndef SSX3_NATIVE_WSCRIPT_VM_H
#define SSX3_NATIVE_WSCRIPT_VM_H
#include "gameplay/world/world_section_map.h"
#include "scripts/wscript_program.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_wscript_process;
struct ssx3_wscript_vm_argument {uint32_t slot;struct ssx3_world_map_value value;};
/* 16AFB0 actual WScript native function table. The dispatch owner must execute
 * the real indexed game operation and populate the Source return value. */
int ssx3_wscript_invoke_native(struct ssx3_wscript_process *,unsigned,const struct ssx3_wscript_vm_argument *,size_t,struct ssx3_world_map_value *);
int ssx3_wscript_vm_execute(struct ssx3_wscript_process *,const struct ssx3_wscript_program *,unsigned,struct ssx3_world_section_map *,struct ssx3_world_map_value *);
int ssx3_wscript_vm_resume(struct ssx3_wscript_process *);
void ssx3_wscript_vm_abort(struct ssx3_wscript_process *);
#endif
