#include "player/state/focus.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "player/manager/manager.h"
#include "player/state/reset.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "services/process/game_process_context.h"
#include "scripts/world/process.h"
void ssx3_player_focus_list_construct(struct ssx3_player_focus_list *list)
{memset(list,0,sizeof *list);list->current=-1;list->enabled=1;}
static int register_box(struct ssx3_player_focus_list *list,struct ssx3_player_focus_box *box,unsigned published)
{
 if(!list||!box)return EINVAL;if(list->snapshot_active||list->frame.cancel.active)return EBUSY;
 if(list->count>=sizeof list->entries/sizeof list->entries[0])return ENOSPC;
 struct ssx3_player_focus_entry *entry=&list->entries[list->count];
 /* 1AFD0 copies the allocation as opaque bytes before 1F300 writes the
  * actual position. It does not interpret an uninitialized float. */
 memcpy(entry->registered_position,box->position,sizeof entry->registered_position);
 entry->box=box;entry->registered_published=published;box->position_published=published;
 list->current=-1;++list->count;return 0;
}
/* The external registration is the initialized embedded Script +100 box:
 * F52F0 has published all four lanes before F5730 calls 1AFD0. */
int ssx3_player_focus_register(struct ssx3_player_focus_list *list,struct ssx3_player_focus_box *box)
{return register_box(list,box,1);}
int ssx3_player_focus_open(struct ssx3_player_focus_list *list,struct ssx3_player_focus_box **out)
{
 if(!list||!out||*out)return EINVAL;
 if(list->count>=sizeof list->entries/sizeof list->entries[0])return ENOSPC;
 struct ssx3_player_focus_box *box=malloc(sizeof *box);if(!box)return ENOMEM;
 int e=register_box(list,box,0);if(e){free(box);return e;}
 *out=box;return 0;
}
void ssx3_player_focus_update(struct ssx3_player_focus_box *box,const float position[4])
{if(box){memcpy(box->position,position,sizeof box->position);box->position_published=1;}}
int ssx3_player_focus_unregister(struct ssx3_player_focus_list *list,struct ssx3_player_focus_box *box)
{
 if(!list||!box)return EINVAL;if(list->snapshot_active||list->frame.cancel.active)return EBUSY;
 list->current=-1;
 size_t i=0;while(i<list->count&&list->entries[i].box!=box)++i;
 for(size_t j=i+1;j<list->count;j++)list->entries[j-1]=list->entries[j];
 if(i<list->count)--list->count;
 return 0;
}
int ssx3_player_focus_close(struct ssx3_player_focus_list *list,struct ssx3_player_focus_box **owner)
{
 if(!list||!owner)return EINVAL;if(!*owner)return 0;
 int e=ssx3_player_focus_unregister(list,*owner);if(e)return e;
 free(*owner);*owner=NULL;return 0;
}

/* 1B7E0 derives its cadence and tick from the actual enclosing owners. The
 * registry has already retained both World and Manager, and the bound script
 * is the WScript map owner used by the callback dispatcher. */
int ssx3_player_focus_frame(struct ssx3_player_focus_list *list,struct ssx3_player_manager *m,
 const struct ssx3_player_reset_services *s,int *completed)
{
 if(!list||!m||!s||!completed)return EINVAL;*completed=0;if(list->snapshot_active||list->frame.cancel.active)return EBUSY;
 if(!m->constructed||m->focus!=list||s->players!=m||s->module!=m->gameplay||!m->gameplay)return EINVAL;
 struct ssx3_native_gameplay_state *g=m->gameplay;
 if(!g->process||!g->world||!g->actor_registry||!s->scripts)return ENODATA;
 struct ssx3_gameplay_actor_registry *a=g->actor_registry;
 if(a->manager!=m||a->world!=g->world||!a->queue_bound||a->changes.focus!=list||
    !a->registry_bound||a->script_loan!=s->scripts||a->services.script!=s->scripts||
    s->scripts->map_process!=&g->world->maps||g->world->maps.parent!=&g->world->parent||
    g->world->parent.spatial!=&g->world->spatial)return ENODATA;
 int32_t tick;memcpy(&tick,&m->tick,sizeof tick);
 return ssx3_grid_object_set_update(&list->frame,&a->changes,&g->world->spatial,
  &g->world->parent.metadata,s->scripts,g->process->player.focus_reach,tick,completed);
}
int ssx3_player_focus_frame_abort_continue(struct ssx3_player_focus_list *list,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!list)return EINVAL;
 return ssx3_grid_object_set_abort_continue(&list->frame,out);
}
int ssx3_player_focus_frame_abort(struct ssx3_player_focus_list *list)
{
 if(!list)return EINVAL;if(!list->frame.stage&&!list->frame.cancel.active)return 0;
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_focus_frame_abort_continue(list,&out);return out.operation_error?out.operation_error:e;
}
int ssx3_player_focus_list_retire(const struct ssx3_player_focus_list *list)
{
 if(!list)return EINVAL;
 return list->snapshot_active||list->frame.stage||list->frame.cancel.active||list->count||list->state?EBUSY:0;
}
