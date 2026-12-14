#include "grid/resources/metadata_parent.h"
#include "grid/resources/descriptor.h"
#include "grid/world/world.h"
#include "gameplay/world/world_section_map.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_grid_metadata_retired {struct ssx3_grid_metadata *value;struct ssx3_grid_metadata_retired *next;};
/* A detached metadata body is still the actual owner of material nodes held
 * by live objects. This list owns those bodies, not a copy or audit record. */
static int detach(struct ssx3_grid_metadata_parent *p,struct ssx3_grid_metadata_slot *slot)
{
 if(!slot->value)return 0;
 if(ssx3_grid_metadata_close(slot->value)){free(slot->value);slot->value=NULL;return 0;}
 struct ssx3_grid_metadata_retired *r=malloc(sizeof *r);if(!r)return ENOMEM;
 r->value=slot->value;r->next=p->retired;p->retired=r;slot->value=NULL;return 0;
}
int ssx3_grid_metadata_parent_collect(struct ssx3_grid_metadata_parent *p)
{
 if(!p)return EINVAL;struct ssx3_grid_metadata_retired **link=&p->retired;
 while(*link){struct ssx3_grid_metadata_retired *r=*link;
  if(!ssx3_grid_metadata_close(r->value)){link=&r->next;continue;}
  *link=r->next;free(r->value);free(r);
 }
 return p->retired?EBUSY:0;
}
int ssx3_grid_metadata_parent_resize(struct ssx3_grid_metadata_parent *p,size_t count)
{
 if(!p||!p->world||count>SIZE_MAX/sizeof *p->slots)return EINVAL;
 if(p->slots)for(size_t i=p->count;i>0;i--){int e=detach(p,&p->slots[i-1]);if(e)return e;}
 free(p->slots);p->slots=NULL;p->count=count;
 if(count){p->slots=calloc(count,sizeof *p->slots);if(!p->slots)return ENOMEM;}
 for(size_t i=0;i<count;i++)p->slots[i].request=-1;
 return 0;
}
int ssx3_grid_metadata_parent_open(struct ssx3_grid_metadata_parent *p,struct ssx3_grid_world *world,
 const struct ssx3_grid_descriptor *descriptor,struct ssx3_world_section_maps *maps)
{
 if(!p||p->world||!world||!descriptor)return EINVAL;
 p->world=world;p->descriptor=descriptor;p->maps=maps;
 return ssx3_grid_metadata_parent_resize(p,1);
}
int ssx3_grid_metadata_parent_publish(struct ssx3_grid_metadata_parent *p,unsigned category,const void *data,size_t size)
{
 if(!p||!p->world||!p->descriptor||category>=p->count||!p->slots||(!data&&size))return EINVAL;
 struct ssx3_grid_metadata_slot *slot=&p->slots[category];if(slot->failure)return slot->failure;
 int e=detach(p,slot);if(e)return e;
 slot->state=2;slot->borrowed=1;
 /* A NULL body takes 1A5D20's no-body branch and CAAD0 has nothing to reset. */
 if(!data){slot->state=3;return 0;}
 struct ssx3_grid_metadata *m=calloc(1,sizeof *m);if(!m){slot->failure=ENOMEM;return ENOMEM;}
 slot->value=m;e=ssx3_grid_metadata_open(m,p->world,category,p->descriptor,data,size);
 if(e==ENODATA){free(m);slot->value=NULL;slot->state=3;return 0;}
 if(e){slot->failure=e;return e;}
 e=ssx3_grid_metadata_apply(m,NULL,0);if(e){slot->failure=e;return e;}
 /* 1A5D20 publishes state 3 before CAAD0 resets the actual process map. */
 slot->state=3;if(!p->maps){slot->failure=ENODEV;return ENODEV;}
 e=ssx3_world_section_maps_reset(p->maps,category);if(e)slot->failure=e;return e;
}
int ssx3_grid_metadata_parent_remove(struct ssx3_grid_metadata_parent *p,unsigned category)
{
 if(!p||!p->slots||category>=p->count)return EINVAL;
 struct ssx3_grid_metadata_slot *slot=&p->slots[category];
 int e=detach(p,slot);if(e)return e;
 slot->state=0;slot->failure=0;return 0;
}
int ssx3_grid_metadata_parent_select(const struct ssx3_grid_metadata_parent *p,
 const struct ssx3_grid_object *object,unsigned lane,uint32_t *out)
{
 if(!p||!p->slots||!object||!out||lane>=6)return EINVAL;
 unsigned category=(uint8_t)object->draw.lighting_subject.handle;
 if(category>=p->count)return EINVAL;
 const struct ssx3_grid_metadata_slot *slot=&p->slots[category];
 if(slot->failure)return slot->failure;
 *out=ssx3_grid_metadata_select(slot->value,object,lane);return 0;
}
int ssx3_grid_metadata_parent_close(struct ssx3_grid_metadata_parent *p)
{
 if(!p)return EINVAL;
 if(p->world&&p->world->world&&p->world->metadata_parent==p)return EBUSY;
 if(p->slots)for(size_t i=p->count;i>0;i--){int e=detach(p,&p->slots[i-1]);if(e)return e;}
 free(p->slots);p->slots=NULL;p->count=0;
 int e=ssx3_grid_metadata_parent_collect(p);if(e)return e;
 memset(p,0,sizeof *p);return 0;
}
