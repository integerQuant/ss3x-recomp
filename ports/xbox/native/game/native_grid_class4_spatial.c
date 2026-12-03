#include "native_grid_class4_owner.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_class4_controller.h"
#include "native_grid_object.h"
#include "native_scene_light_region.h"
#include <errno.h>
#include <xmmintrin.h>
int ssx3_grid_class4_controller_update_pose(struct ssx3_grid_class4_controller *);
/* 1DCE40, then type-2 +5C 1E82C0: Source's separate actor spatial
 * traversal follows the actual controller transform and moves each tree item. */
int ssx3_grid_controller_spatial(struct ssx3_grid_actor *actor,struct ssx3_grid_class4_controller *c,const float root[16])
{
 if(!actor||!actor->object||!c||!root)return EINVAL;
 if(!c->records||!c->objects||!c->object_count||!c->scene)return ENODATA;
 int e;
 struct ssx3_scene_spatial_box old=c->records[0].box;
 __m128 radius=_mm_set_ps(0,c->extent,c->extent,c->extent),origin=_mm_loadu_ps(root+12);
 _mm_storeu_ps(c->records[0].box.minimum,_mm_sub_ps(origin,radius));
 _mm_storeu_ps(c->records[0].box.maximum,_mm_add_ps(origin,radius));
 int removed=0;++c->scene->revision;
 if(!ssx3_scene_spatial_move(c->scene->roots,&actor->object->spatial,0,&old,&c->records[0].box,&removed)){
  if(removed){actor->object->registered=0;c->original_object_detached=1;}else c->records[0].box=old;return EIO;
 }
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&c->pose_dirty){e=ssx3_grid_class4_controller_update_pose(c);if(e)return e;}
 for(size_t i=1;i<c->object_count;i++){
  struct ssx3_grid_object *o=c->objects[i];if(!o||!o->registered)return ENODATA;
  old=c->records[i].box;origin=_mm_loadu_ps(o->draw.lighting_subject.transform+12);
  _mm_storeu_ps(c->records[i].box.minimum,_mm_sub_ps(origin,radius));
  _mm_storeu_ps(c->records[i].box.maximum,_mm_add_ps(origin,radius));
  removed=0;++c->scene->revision;
  if(!ssx3_scene_spatial_move(c->scene->roots,&o->spatial,0,&old,&c->records[i].box,&removed)){
   if(removed)o->registered=0;else c->records[i].box=old;return EIO;
  }
  for(unsigned j=0;j<3;j++){o->box.minimum[j]=c->records[i].box.minimum[j];o->box.maximum[j]=c->records[i].box.maximum[j];}
 }
 return 0;
}
int ssx3_grid_class4_update_spatial(struct ssx3_grid_class4_actor *a)
{
 if(!a||!a->object)return EINVAL;
 struct ssx3_grid_class4_controller *c=a->attachments?a->attachments->controller:NULL;if(!c)return 0;
 float root[16];int e=ssx3_grid_class4_part_transform(a,-1,root);if(e)return e;
 return ssx3_grid_controller_spatial(&a->actor,c,root);
}
