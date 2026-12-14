#include "gameplay/course/course_wscript.h"
#include "gameplay/session/owner.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "gameplay/course/course.h"
#include "gameplay/world/world.h"
#include "gameplay/world/game_world_parent.h"
#include "gameplay/world/world_section_map.h"
#include "scripts/world/process.h"
#include "scripts/world/vm.h"
#include "scripts/world/program.h"
#include <errno.h>
#include <stdint.h>

int ssx3_native_gameplay_course_wscript_named(struct ssx3_native_gameplay_state *g,uint32_t name)
{
 if(!g||!g->constructed||!g->course||!g->world||!g->actor_registry||!g->actor_registry->script_loan)return EINVAL;
 struct ssx3_wscript_process *p=g->actor_registry->script_loan;
 if(!p->map_process||p->map_process!=&g->world->maps||p->map_process->parent!=&g->world->parent)return ENODATA;
 int32_t course,section;int e=ssx3_native_gameplay_current_course(g,&course);if(e)return e;
 e=ssx3_player_effect_course_section_for(&g->course->mapping,course,&section);if(e)return e;
 if(section<0||section>=50)return ENOTSUP; /* Source would index outside the map array. */
 struct ssx3_world_section_map_owner *owner=p->map_process->sections.slots[section];
 if(!owner)return 0; /* 166CA0's NULL map is a genuine false result. */
 if(!owner->map)return ENODATA;
 struct ssx3_world_section_map *map=owner->map;
 if(!ssx3_world_section_map_retain(map))return EBUSY;
 struct ssx3_world_map_value empty={0},result={0};
 struct ssx3_world_map_value *entry=ssx3_world_section_map_lookup_integer(map,name,&empty);
 if(!entry)e=EINVAL;
 else if(entry->type==5){
  if(!entry->value.program)e=ENODATA;
  else {const struct ssx3_wscript_program *program=entry->value.program;unsigned function=entry->auxiliary;
   if(!ssx3_wscript_program_retain(program))e=EOVERFLOW;
   else {e=ssx3_wscript_vm_execute(p,program,function,map,&result);ssx3_wscript_program_release(program);}}
 }
 ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
 ssx3_world_section_map_release(&map);return e;
}
