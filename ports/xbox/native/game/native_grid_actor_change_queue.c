#include "native_grid_actor_change_queue.h"
#include "native_grid_object.h"
#include "native_player_focus.h"
#include <errno.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
int ssx3_grid_actor_change_bind_focus(struct ssx3_grid_actor_change_queue *q,struct ssx3_player_focus_list *focus)
{
 if(!q||!focus||q->focus||q->objects||focus->state)return EINVAL;
 q->focus=focus;return 0;
}
static void set_flags(struct ssx3_grid_object *o,uint32_t flags)
{
 o->draw.lighting_subject.flags=flags;
 o->spatial.kind=flags;
}
int ssx3_grid_actor_change_enqueue(struct ssx3_grid_actor_change_queue *q,struct ssx3_grid_object *o)
{
 if(!q||!q->focus||!o)return EINVAL;if(q->focus->snapshot_active)return EBUSY;
 if(q->focus->state>=512)return EOVERFLOW;
 if(q->focus->state==q->capacity){
  size_t n=q->capacity?q->capacity*2:16;
  if(n<q->capacity||n>SIZE_MAX/sizeof *q->objects)return EOVERFLOW;
  void *p=realloc(q->objects,n*sizeof *q->objects);if(!p)return ENOMEM;
  q->objects=p;q->capacity=n;
 }
 if(!ssx3_grid_object_query_retain(o))return EBUSY;
 uint32_t flags=o->draw.lighting_subject.flags|0x100u;
 flags=q->focus->enabled?(flags&~0x200u):(flags|0x200u);
 set_flags(o,flags);q->objects[q->focus->state++]=o;return 0;
}
int ssx3_grid_actor_change_remove_object(struct ssx3_grid_actor_change_queue *q,struct ssx3_grid_object *object)
{
 if(!q||!q->focus||!object)return EINVAL;
 if(q->focus->snapshot_active||q->focus->frame.stage)return EBUSY;
 if(q->focus->state>q->capacity||(q->focus->state&&!q->objects))return ENODATA;
 size_t matches=0;for(size_t i=0;i<q->focus->state;i++){if(!q->objects[i])return ENODATA;if(q->objects[i]==object)++matches;}
 if(object->query_readers<matches)return EINVAL;
 if(!matches)return 0;size_t n=0;
 for(size_t i=0;i<q->focus->state;i++)if(q->objects[i]==object)ssx3_grid_object_query_release(object);else q->objects[n++]=q->objects[i];
 q->focus->state=(uint32_t)n;q->focus->current=-1;return 0;
}
void ssx3_grid_actor_change_remove_category(struct ssx3_grid_actor_change_queue *q,uint32_t category)
{
 if(!q||!q->focus)return;
 size_t n=0;
 for(size_t i=0;i<q->focus->state;i++){
  struct ssx3_grid_object *o=q->objects[i];
  if((o->draw.lighting_subject.handle&255u)==category)ssx3_grid_object_query_release(o);
  else q->objects[n++]=o;
 }
 q->focus->state=n;
}
void ssx3_grid_actor_change_reset(struct ssx3_grid_actor_change_queue *q)
{
 if(!q||!q->focus)return;
 for(size_t i=0;i<q->focus->state;i++){
  struct ssx3_grid_object *o=q->objects[i];
  set_flags(o,o->draw.lighting_subject.flags&~0x100u);
  ssx3_grid_object_query_release(o);
 }
 q->focus->state=0;q->focus->current=-1;q->update_failure=0;
}
void ssx3_grid_actor_change_close(struct ssx3_grid_actor_change_queue *q)
{
 if(!q)return;
 ssx3_grid_actor_change_reset(q);free(q->objects);q->objects=NULL;q->capacity=0;q->focus=NULL;
}
