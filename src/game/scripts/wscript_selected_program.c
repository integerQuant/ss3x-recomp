#include "scripts/wscript_process.h"
#include "scripts/wscript_missions.h"
#include "scripts/wscript_vm.h"
#include "gameplay/world/game_world_parent.h"
#include "grid/grid_metadata_parent.h"
#include <errno.h>
/* 166BB0 and 167640/167730 retain the actual selected metadata LUN and
 * execute it in the section map, or the active mission's real map. */
int ssx3_wscript_execute_selected(struct ssx3_wscript_process *p,uint32_t selector)
{
 if(!p||!p->map_process||!p->map_process->parent)return EINVAL;
 struct ssx3_wscript_mission_program_ref ref={0};
 const struct ssx3_wscript_program *program=NULL;
 int e=ssx3_wscript_mission_program_resolve(p->map_process->parent,selector,&ref);
 if(!e&&!ref.data)e=ENODATA;
 if(!e)e=ssx3_wscript_program_catalog_get(&p->programs,&ref,&program);
 struct ssx3_world_section_map *map=NULL,*temporary=NULL;
 if(!e&&(p->mission_child_current||p->mission_current)){
  struct ssx3_wscript_mission_node *node=p->mission_child_current?p->mission_child_current->parent:p->mission_current;
  if(!node)e=ENODATA;
  else {map=node->runtime_values;if(!map){e=ssx3_world_section_map_open(&temporary,8);map=temporary;}}
 } else if(!e){
  unsigned section=selector&255u;
  if(section>=50||!p->map_process->sections.slots[section])e=ENODATA;
  else {map=p->map_process->sections.slots[section]->map;if(!map)e=ENODATA;}
 }
 if(!e){struct ssx3_world_map_value result={0};e=ssx3_wscript_vm_execute(p,program,0,map,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}
 ssx3_world_section_map_release(&temporary);ssx3_wscript_mission_program_release(&ref);return e;
}

/* 167030: the object init caller selects lane 1 with Source +294 bound. */
int ssx3_wscript_execute_object_lane1(struct ssx3_wscript_process *p,struct ssx3_grid_object *object)
{
 if(!p||!p->map_process||!p->map_process->parent||!object)return EINVAL;
 if(p->current_object)return EBUSY;
 p->current_object=object;uint32_t selector;int e=ssx3_grid_metadata_parent_select(&p->map_process->parent->metadata,object,1,&selector);
 if(!e&&selector!=UINT32_MAX)e=ssx3_wscript_execute_selected(p,selector);
 p->current_object=NULL;return e;
}
