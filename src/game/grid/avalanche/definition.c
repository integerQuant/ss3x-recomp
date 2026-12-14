#include "grid/avalanche/owner.h"
#include "grid/objects/object.h"
#include "scene/patches/lighting.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>
/* 138400, reached by Script's 163Dxx -> 157550. Source stores each
 * definition in the process's 256-pointer table, and the real object must
 * outlive its definition and any active instance which can reach it. */
int ssx3_avalanche_register_definition(struct ssx3_avalanche_owner *o,
 uint32_t key,struct ssx3_grid_object *object,float duration,float fade_in,
 float fade_out,int32_t source_flags,int32_t object_class)
{
 if(!o||!o->constructed||!object||object->retired)return EINVAL;
 if(o->restore_active||o->clear_active||o->install)return EBUSY;
 if(o->definition_count>=256)return ENOTSUP; /* Source would write beyond table. */
 struct ssx3_avalanche_definition_root *r=o->definitions;
 while(r&&r->key!=key)r=r->next;
 struct ssx3_avalanche_definition_root *created=NULL;
 if(!r){
  created=calloc(1,sizeof *created);if(!created)return ENOMEM;
  /* Source's 0x210 root contains 32 eight-byte entries followed by 64
   * four-byte entries. */
  created->events=calloc(32,sizeof *created->events);
  created->thresholds=calloc(64,sizeof *created->thresholds);
  if(!created->events||!created->thresholds){free(created->events);free(created->thresholds);free(created);return ENOMEM;}
  created->event_capacity=32;created->threshold_capacity=64;created->key=key;r=created;
 }
 struct ssx3_avalanche_node_definition *n=calloc(1,sizeof *n);
 if(!n){if(created){free(created->events);free(created->thresholds);free(created);}return ENOMEM;}
 if(!ssx3_grid_object_query_retain(object)){free(n);if(created){free(created->events);free(created->thresholds);free(created);}return EBUSY;}
 n->object=object;n->object_loan=1;n->duration=ssx3_native_original_mul_f32(duration,30.0f);
 n->fade_in=ssx3_native_original_mul_f32(fade_in,30.0f);n->fade_out=ssx3_native_original_mul_f32(fade_out,30.0f);n->source_flags=source_flags;
 n->kind=object_class==2?0:object_class==5?2:1;
 float extent[3];
 for(unsigned i=0;i<3;i++){
  float d=ssx3_native_original_sub_f32(object->box.maximum[i],object->box.minimum[i]);
  uint32_t bits;memcpy(&bits,&d,4);bits&=UINT32_C(0x7fffffff);memcpy(&extent[i],&bits,4);
 }
 /* 1384F4/138529 select the smaller absolute extent; unordered takes
  * the second operand, exactly as the original TEST AH,05 / JP. */
 float first=ssx3_native_original_compare_f32(extent[0],extent[1])==SSX3_NUM_LESS?extent[0]:extent[1];
 float shortest=ssx3_native_original_compare_f32(first,extent[2])==SSX3_NUM_LESS?first:extent[2];
 n->radius=ssx3_native_original_mul_f32(shortest,0.2f);
 if(created){r->next=o->definitions;o->definitions=r;}
 n->next=r->nodes;r->nodes=n;o->definition_lookup[o->definition_count]=n;
 object->word94=(object->word94&UINT32_C(0x00ffffff))|((uint32_t)(uint8_t)o->definition_count<<24)|UINT32_C(0x00020000);
 object->draw.transform_flags|=2u;
 ++o->definition_count;o->resource_bound=0;
 return 0;
}

int ssx3_avalanche_object_tint(struct ssx3_avalanche_owner *o,const struct ssx3_grid_object *object,struct ssx3_patch_tint_source *tint)
{
 if(!o||!o->constructed||!object||object->retired||!tint)return EINVAL;
 unsigned index=object->word94>>24;
 if(index>=o->definition_count||!o->definition_lookup[index])return ENODATA;
 struct ssx3_avalanche_node_definition *d=o->definition_lookup[index];
 const struct ssx3_grid_object *ancestor=object;
 while(ancestor&&ancestor!=d->object)ancestor=ancestor->clone_source;
 if(!ancestor)return ENODATA;
 tint->preferred_rgba=d->active_node?d->active_node->sound_color:NULL;
 tint->fallback_rgb=d->samples?d->samples+3:NULL;
 return 0;
}
