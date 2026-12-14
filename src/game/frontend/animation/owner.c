#include "frontend/animation/owner.h"
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "services/numeric/renderer_numeric.h"
int ssx3_menu_animation_list_fade(struct ssx3_menu_animation_owner *o,unsigned list,float duration)
{
 if(!o||!o->lists||list>=6)return EINVAL;
 for(struct ssx3_menu_animation_node *n=o->lists[list].head;n;n=n->next){
  struct ssx3_menu_animation_modifier **link=&n->modifiers;
  while(*link){if((*link)->is_filter&&(*link)->key==63u){
    struct ssx3_menu_animation_modifier *old=*link;*link=old->next;free(old);break;}
   link=&(*link)->next;}
 }
 for(struct ssx3_menu_animation_node *n=o->lists[list].head;n;n=n->next){
  if(!ssx3_native_float_equal(n->target_gain,0.0f)||ssx3_native_float_equal(n->transition_remaining,0.0f)||
     ssx3_native_original_compare_f32(n->transition_remaining,duration)==SSX3_NUM_GREATER)n->transition_remaining=duration;
  n->target_gain=0.0f;n->transition_removes=1;
 }
 o->current[list]=0x1b6u;return 0;
}
int ssx3_menu_animation_owner_create(struct ssx3_menu_animation_owner **out,
 struct ssx3_menu_mesh_scene *scene,const float identity[8])
{
 if(!out||*out||!scene||!identity)return 0;
 struct ssx3_menu_animation_owner *owner=calloc(1,sizeof *owner);
 if(!owner)return 0;
 owner->lists=calloc(6,sizeof *owner->lists);
 if(!owner->lists){free(owner);return 0;}
 for(unsigned i=0;i<6;i++)owner->current[i]=0x1b6u;
 memcpy(owner->transform,identity,sizeof owner->transform);
 owner->transform_parameter=0x3f800000u;
 owner->mask[0]=owner->mask[1]=UINT32_MAX;
 owner->range_start=owner->range_end=-1;owner->scene=scene;
 *out=owner;return 1;
}
void ssx3_menu_animation_owner_reset(struct ssx3_menu_animation_owner *animation,const float identity[8])
{
 for(unsigned i=0;i<6;i++){
  struct ssx3_menu_animation_list *list=&animation->lists[i];
  while(list->head){
   struct ssx3_menu_animation_node *node=list->head;list->head=node->next;
   while(node->modifiers){struct ssx3_menu_animation_modifier *m=node->modifiers;node->modifiers=m->next;free(m);}
   free(node);
  }
  list->count=0;animation->current[i]=0x1b6u;
 }
 animation->transform_enabled=0;animation->transform_parameter=0x3f800000u;
 memcpy(animation->transform,identity,8*sizeof(float));
 animation->mask[0]=animation->mask[1]=UINT32_MAX;
}
void ssx3_menu_animation_owner_destroy(struct ssx3_menu_animation_owner **slot)
{
 if(!slot||!*slot)return;
 struct ssx3_menu_animation_owner *owner=*slot;
 for(unsigned i=0;i<6;i++) {
  struct ssx3_menu_animation_list *list=&owner->lists[i];
  while(list->head) {
   struct ssx3_menu_animation_node *node=list->head;list->head=node->next;
   while(node->modifiers) {
    struct ssx3_menu_animation_modifier *m=node->modifiers;
    node->modifiers=m->next;free(m);
   }
   free(node);--list->count;
  }
 }
 free(owner->lists);free(owner);*slot=NULL;
}
