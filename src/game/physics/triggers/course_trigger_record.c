#include "physics/triggers/course_trigger_record.h"
#include "physics/triggers/course_trigger_shape.h"
#include <errno.h>
#include <stdlib.h>
static void destroy(void *owner){free(owner);}
int ssx3_course_trigger_record_open(struct ssx3_course_trigger_record **slot,const struct ssx3_course_trigger_record_data *data,struct ssx3_scene_spatial_owner *scene)
{
 if(!slot||!data||!scene)return EINVAL;if(*slot)return EBUSY;
 struct ssx3_course_trigger_record *r=calloc(1,sizeof *r);if(!r)return ENOMEM;
 r->data=*data;r->item.kind=4;r->item.lifetime=&r->life;
 r->life=(struct ssx3_scene_spatial_lifetime){1,destroy,r};*slot=r;
 if(data->flags&2){
  int e=ssx3_course_trigger_shape_bounds(data,&r->bounds);if(e)return e;
  if(!ssx3_scene_spatial_insert(scene->roots,&r->item,2,&r->bounds))return EIO;
  r->inserted=1;++scene->revision;
 }
 return 0;
}
int ssx3_course_trigger_record_publish(struct ssx3_course_trigger_record *r,struct ssx3_scene_spatial_owner *scene)
{
 if(!r||!scene)return EINVAL;if(r->inserted)return 0;
 int e=ssx3_course_trigger_shape_bounds(&r->data,&r->bounds);if(e)return e;
 if(!ssx3_scene_spatial_insert(scene->roots,&r->item,2,&r->bounds))return EIO;
 r->inserted=1;r->removal_started=0;++scene->revision;return 0;
}
int ssx3_course_trigger_record_unpublish(struct ssx3_course_trigger_record *r,struct ssx3_scene_spatial_owner *scene)
{
 if(!r||!scene)return EINVAL;
 if(r->inserted){if(!r->removal_started){++scene->revision;r->removal_started=1;}
  if(!ssx3_scene_spatial_remove(scene->roots,&r->item,2,&r->bounds))return EIO;r->inserted=0;}
 return 0;
}
int ssx3_course_trigger_record_close(struct ssx3_course_trigger_record **slot,struct ssx3_scene_spatial_owner *scene)
{
 if(!slot||!scene)return EINVAL;struct ssx3_course_trigger_record *r=*slot;if(!r)return 0;
 int e=ssx3_course_trigger_record_unpublish(r,scene);if(e)return e;
 *slot=NULL;ssx3_scene_spatial_lifetime_release(&r->life);return 0;
}
