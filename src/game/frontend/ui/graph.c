#include "frontend/ui/graph.h"
#include <stdlib.h>
struct ssx3_ui_object *ssx3_ui_graph_find(const struct ssx3_ui_graph *g,uint32_t id)
{
 for(size_t i=0;i<g->count;i++)if(g->objects[i]&&g->objects[i]->identifier==id)return g->objects[i];
 return NULL;
}
enum ssx3_ui_bind_result ssx3_ui_graph_bind_animation(struct ssx3_ui_graph *g,
 uint32_t object_id,uint32_t animation_id,uint8_t mode,uint16_t start)
{
 if(!g||!g->animations)return SSX3_UI_BIND_INVALID;
 struct ssx3_ui_object *o=ssx3_ui_graph_find(g,object_id);if(!o)return SSX3_UI_BIND_NOT_FOUND;
 const struct ssx3_ui_animation_definition *d=NULL;
 for(size_t i=0;i<g->animations->count;i++)if(g->animations->definitions[i].id==animation_id){d=&g->animations->definitions[i];break;}
 if(!d)return SSX3_UI_BIND_NOT_FOUND;
 if(o->property_target.ops->admit&&!o->property_target.ops->admit(&o->property_target,d))return SSX3_UI_BIND_INVALID;
 struct ssx3_ui_animation *a=malloc(sizeof *a);if(!a)return SSX3_UI_BIND_NOMEM;
 *a=(struct ssx3_ui_animation){.definition=d,.previous_frame=-1,.start_frame=UINT16_MAX};
 ssx3_ui_object_set_animation(o,a,mode,start);return SSX3_UI_BIND_OK;
}
