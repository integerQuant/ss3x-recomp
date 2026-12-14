#include "physics/routes/ai_paths.h"
#include "services/modes/game_mode_selection.h"
#include "services/game/game_services.h"
#include "grid/resources/descriptor.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* DF9C0 matches the actual process catalogue against the loaded XDB section
 * names. The catalogue is separate from the frontend's course-name table. */
int ssx3_player_track_identifiers_construct(struct ssx3_player_track_identifiers *ids,
 struct ssx3_game_services_owner *services,const struct ssx3_grid_descriptor *d,const char *const names[50])
{
 if(!ids||!services||!d||!names||(!d->sections&&d->section_count))return EINVAL;
 if(d->section_count>INT32_MAX)return EOVERFLOW;
 int present=0,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 (void)present;
 for(unsigned i=0;i<50;i++){
  if(!names[i])return EINVAL;
  ids->identifier[i]=-1;
  for(size_t j=0;j<d->section_count;j++)
   if(!strcmp(names[i],d->sections[j].name))ids->identifier[i]=(int32_t)j;
 }
 return 0;
}
/* 12B30 runs the kind-0 provider access before applying the section gate.
 * The actual returned service pointer is deliberately unused by Source. */
int ssx3_ai_paths_select(const struct ssx3_player_track_identifiers *ids,
 struct ssx3_game_services_owner *services,const struct ssx3_game_mode_selection *selection,
 uint32_t selector,int *accepted)
{
 if(!ids||!services||!selection||!accepted)return EINVAL;
 unsigned section=selector&255u,index=selector>>8;size_t i=0;
 while(i<50&&ids->identifier[i]!=(int32_t)section)++i;
 int present=0,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 (void)present;
 if(i>=22){*accepted=0;return 0;}
 if(i>=17&&(selection->category==5||selection->event==11))*accepted=index==1;
 else if(i>=17&&selection->category==6)*accepted=index==2;
 else *accepted=index!=1&&index!=2;
 return 0;
}
/* Partial Player rebind is retained as a real continuation. The old graph
 * remains alive until the last actual borrower has moved to the new graph. */
int ssx3_ai_paths_continue(struct ssx3_ai_paths *a)
{
 if(!a||!a->replacing||!a->process)return EINVAL;if(a->retiring)return EBUSY;
 if(a->manager){
  if(!a->manager->constructed||a->manager->player_count<0||a->manager->player_count>6)return EINVAL;
  while(a->next_player<a->manager->player_count){
   struct ssx3_player *p=a->manager->players[a->next_player];if(!p)return EINVAL;
   int e=ssx3_player_reset_track(p,&a->data,a->process,0);if(e)return e;
   ++a->next_player;
  }
 }
 ssx3_player_track_data_close(&a->previous);free(a->previous_backing);a->previous_backing=NULL;
 a->next_player=0;a->replacing=0;return 0;
}
int ssx3_ai_paths_replace(struct ssx3_ai_paths *a,struct ssx3_player_manager *manager,
 const struct ssx3_player_process *process,unsigned char **bytes,size_t size)
{
 if(!a||!process||!bytes||!*bytes)return EINVAL;
 if(a->replacing||a->retiring)return EBUSY;
 if(a->manager&&a->manager!=manager)return EBUSY;
 if(manager&&(!manager->constructed||manager->player_count<0||manager->player_count>6))return EINVAL;
 if(manager&&manager->ai_paths&&manager->ai_paths!=a)return EBUSY;
 struct ssx3_player_track_data next={0};int e=ssx3_player_track_data_open(&next,*bytes,size);if(e)return e;
 a->previous=a->data;a->previous_backing=a->backing;
 a->data=next;a->backing=*bytes;a->backing_size=size;*bytes=NULL;
 a->initialized=1;a->replacing=1;a->manager=manager;if(manager)manager->ai_paths=a;a->process=process;a->next_player=0;
 return ssx3_ai_paths_continue(a);
}
int ssx3_ai_paths_detach_manager(struct ssx3_ai_paths *a,struct ssx3_player_manager *manager)
{
 if(!a||!manager||a->manager!=manager||manager->ai_paths!=a)return EINVAL;
 if(a->replacing||manager->player_count)return EBUSY;
 manager->ai_paths=NULL;a->manager=NULL;return 0;
}
int ssx3_ai_paths_begin_retire(struct ssx3_ai_paths *a)
{
 if(!a)return EINVAL;if(a->replacing)return EBUSY;
 /* Source EB920 clears the process singleton. Native borrowers still have
  * real pointers into these decoded allocations until their later teardown. */
 a->retiring=1;a->initialized=0;return 0;
}
int ssx3_ai_paths_close(struct ssx3_ai_paths *a)
{
 if(!a)return EINVAL;if(a->replacing||a->world_borrowers)return EBUSY;
 if(a->manager)return EBUSY;
 ssx3_player_track_data_close(&a->data);free(a->backing);memset(a,0,sizeof *a);return 0;
}
