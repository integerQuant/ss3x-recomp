#include "frontend/scenes/particles.h"
#include <stdlib.h>
#include <string.h>

/* The process source is mutable and outlives each shared manager instance.
 * The actual manager takes a separate value snapshot when first opened. */
struct ssx3_menu_particle_manager { struct ssx3_menu_particle_preset preset[20]; };

int ssx3_menu_particle_process_initialize(struct ssx3_menu_particle_shared *shared)
{
 if(!shared)return 0;
 if(shared->process.initialized)return 1;
 struct ssx3_menu_particle_process *process=&shared->process;
 memset(process,0,sizeof *process);
 /* Original image-initialized scalar values and zero-filled process fields. */
#include "scene/particles/defaults.inc"
 process->initialized=1;
 return 1;
}
int ssx3_menu_particle_manager_open(struct ssx3_menu_particle_shared *shared)
{
 if(!shared||shared->manager||shared->manager_closing)return 0;
 if(!ssx3_menu_particle_process_initialize(shared))return 0;
 struct ssx3_menu_particle_manager *manager=malloc(sizeof *manager);
 if(!manager)return 0;
 for(unsigned i=0;i<20;i++) {
  manager->preset[i]=shared->process.preset[i];
 }
 /* Literal stores in the source initializers cannot be changed by process input. */
#include "scene/particles/fixed_fields.inc"
 for(unsigned i=0;i<20;i++)
  manager->preset[i].curve.vectors.motion_divisor=manager->preset[i].curve.scale;
 shared->manager=manager;
 return 1;
}
int ssx3_menu_particle_manager_close(struct ssx3_menu_particle_shared *shared)
{
 if(!shared)return 0;
 free(shared->manager);shared->manager=NULL;return 1;
}
struct ssx3_menu_particle_preset *ssx3_menu_particle_process_preset(
 struct ssx3_menu_particle_shared *shared,unsigned index)
{
 if(!shared||!shared->process.initialized||index>=20)return NULL;
 return &shared->process.preset[index];
}
const struct ssx3_menu_particle_preset *ssx3_menu_particle_manager_preset(
 const struct ssx3_menu_particle_shared *shared,unsigned index)
{
 if(!shared||!shared->manager||index>=20)return NULL;
 return &shared->manager->preset[index];
}
