#include "native_ui_progress.h"
#include "native_ui_slider.h"
#include "native_ui_selector.h"
#include "native_ui_screen.h"
#include "native_ui_group.h"
#include "native_ui_pair.h"
#include "native_ui_sprite.h"
#include "native_ui_menu.h"
#include "native_ui_scrollbar.h"
#include "native_ui_text.h"
#include "native_ui_text_list.h"
#include "native_ui_context.h"
#include "native_ui_engine.h"
#include "native_renderer_numeric.h"
#include "native_renderer.h"
#include "native_graphics_owner.h"
#include "native_widescreen.h"
#include "native_ui_fonts.h"
#include "native_font_measure.h"
#include <stdlib.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
int ssx3_ui_screen_handle_input(struct ssx3_ui_screen *s,struct ssx3_native_ui_input *input,int *consumed,int *error)
{
 *consumed=0;if(s->root.flags&0x20u)return 1;
 for(struct ssx3_ui_object *o=s->first;o;){
  struct ssx3_ui_object *next=o->next;
  if(!ssx3_ui_node_input(o,input,consumed,error))return 0;
  if(*consumed)return 1;o=next;
 }
 return 1;
}
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
void ssx3_ui_screen_release_lookup(struct ssx3_ui_screen *s)
{if(s){free(s->graph.objects);s->graph.objects=NULL;s->graph.count=0;}}
void ssx3_ui_screen_detach(struct ssx3_ui_screen *s,struct ssx3_ui_object *o)
{
 /* 1A8640 unlinks list membership only; a separate transform parent
  * may remain even when this node has already left its list. */
 if(o->list_group){ssx3_ui_group_remove(o->list_group,o);return;}
 (void)s;struct ssx3_ui_screen *owner=o->list_screen;if(!owner)return;
 if(o->previous)o->previous->next=o->next;else owner->first=o->next;
 if(o->next)o->next->previous=o->previous;else owner->last=o->previous;
 o->next=o->previous=NULL;o->list_screen=NULL;
}
static void append_node(struct ssx3_ui_screen *s,struct ssx3_ui_object *o)
{
 o->previous=s->last;o->next=NULL;o->list_group=NULL;o->list_screen=s;
 if(s->last)s->last->next=o;else s->first=o;s->last=o;
}
int ssx3_ui_screen_append_dynamic(struct ssx3_ui_screen *s,struct ssx3_ui_object *o)
{
 if(!s||!o||!o->node_ops||o->list_screen||o->list_group||o->next||o->previous)return 0;
 o->screen=s;o->parent=&s->root;append_node(s,o);return 1;
}
static void clear_children(struct ssx3_ui_screen *s)
{
 ssx3_ui_screen_release_lookup(s);
 struct ssx3_ui_object *o=s->first;
 while(o){struct ssx3_ui_object *next=o->next;o->node_ops->destroy(o);free(o);o=next;}
 free(s->definitions);s->definitions=NULL;
}
void ssx3_ui_screen_close(struct ssx3_ui_screen *s)
{
 if(!s)return;
 ssx3_ui_screen_release_lookup(s);ssx3_ui_screen_asset_close(&s->asset);
 clear_children(s);ssx3_ui_object_clear_animation(&s->root);
 ssx3_ui_events_close(&s->events);ssx3_ui_actions_close(&s->actions);
 memset(&s->root,0,sizeof s->root);s->graph.animations=NULL;
}
enum ssx3_ui_screen_result ssx3_ui_screen_load_nodes(struct ssx3_ui_screen *s,
 const void *data,size_t size,const float initial_vector[3])
{
 if(!s||s->graph.objects||!data||size<4||!initial_vector)return SSX3_UI_SCREEN_INVALID;
 const unsigned char *p=data;size_t count=u32(p),at=4;
 if(count>(size-4)/12)return SSX3_UI_SCREEN_INVALID;
 for(size_t i=0;i<count;i++){
  if(at>size||size-at<12)return SSX3_UI_SCREEN_INVALID;
  size_t length=u16(p+at+2);unsigned type=(unsigned)u16(p+at)-16u;
  if(length<12||length>size-at||(type==8&&length<0x24)||(type==1&&length<0x2c)||((type==2||type==5||type==7||type==9||type==17)&&length<0x28)||(type==6&&length<0x2c))return SSX3_UI_SCREEN_INVALID;
  if((type==0||type==3)&&(length<0x24||u32(p+at+0x20)>(length-0x24)/4))return SSX3_UI_SCREEN_INVALID;
  if(type==16&&(length<0x2c||p[at+0x22]>(length-0x2c)/4))return SSX3_UI_SCREEN_INVALID;
  at+=length;
 }
 s->graph.objects=count?calloc(count,sizeof *s->graph.objects):NULL;
 s->definitions=count?calloc(count,sizeof *s->definitions):NULL;
 if(count&&(!s->graph.objects||!s->definitions)){clear_children(s);return SSX3_UI_SCREEN_NOMEM;}
 s->graph.count=count;at=4;size_t inserted=0;
 for(size_t i=0;i<count;i++){
  const unsigned char *record=p+at;size_t length=u16(record+2);unsigned type=(unsigned)u16(record)-16u;
  if(type>17||type==4||type==10||type==11||type==12||type==13||type==14||type==15){at+=length;continue;}
  if(type!=0&&type!=1&&type!=2&&type!=3&&type!=5&&type!=6&&type!=7&&type!=8&&type!=9&&type!=16&&type!=17){fprintf(stderr,"UI_NODE_UNSUPPORTED index=%zu type=%u identifier=%u length=%zu\n",i,(unsigned)type,u32(p+at+4),length);return SSX3_UI_SCREEN_UNSUPPORTED;}
  /* Transfer admission is checked before changing any owner. 1A8640
   * unlinks list membership, but cannot remove an owned composite slot. */
  if(type==0||type==3||type==16){
   uint32_t children=type==16?record[0x22]:u32(record+0x20);size_t offset=type==16?0x2c:0x24;
   for(uint32_t j=0;j<children;j++){
    struct ssx3_ui_object *child=ssx3_ui_graph_find(&s->graph,u32(record+offset+4u*j));
    if(child&&child->parent&&!child->list_group&&!child->list_screen)return SSX3_UI_SCREEN_INVALID;
   }
  }
  struct ssx3_ui_node_definition *d=&s->definitions[i];d->identifier=u32(record+4);d->source_flags=u32(record+8);d->node_kind=type;
  for(unsigned j=0;j<10;j++)d->action_numbers[j]=u16(record+0x0c+2u*j);
  struct ssx3_ui_object *object;
  if(type==0){
   uint32_t children=u32(record+0x20);
   struct ssx3_ui_group *group=malloc(sizeof *group);if(!group)return SSX3_UI_SCREEN_NOMEM;
   ssx3_ui_group_construct(group,initial_vector);object=&group->object;object->screen=s;
   for(uint32_t j=0;j<children;j++){
    struct ssx3_ui_object *child=ssx3_ui_graph_find(&s->graph,u32(record+0x24+4u*j));
    if(child){ssx3_ui_screen_detach(s,child);ssx3_ui_group_append(group,child);}
   }
   ssx3_ui_object_load_mesh_header(object,d->identifier,d->source_flags,d);
  }else if(type==1){
   if(!s->context||!s->context->engine||!s->context->engine->textures)return SSX3_UI_SCREEN_INVALID;
   struct ssx3_ui_sprite *sprite=malloc(sizeof *sprite);if(!sprite)return SSX3_UI_SCREEN_NOMEM;
   ssx3_ui_sprite_construct(sprite,initial_vector);object=&sprite->object;object->screen=s;
   ssx3_ui_sprite_load(sprite,record,d,s->context->engine->textures);
  }else if(type==2){
   struct ssx3_ui_selector *selector=malloc(sizeof *selector);if(!selector)return SSX3_UI_SCREEN_NOMEM;
   ssx3_ui_selector_construct(selector,s,initial_vector);object=&selector->object;
   if(!ssx3_ui_selector_load(selector,record,length,d)){free(selector);return SSX3_UI_SCREEN_INVALID;}
  }else if(type==3){
   uint32_t children=u32(record+0x20);
   struct ssx3_ui_menu *menu=malloc(sizeof *menu);if(!menu)return SSX3_UI_SCREEN_NOMEM;
   ssx3_ui_menu_construct(menu,s,initial_vector);ssx3_ui_menu_bind_node(menu);object=&menu->group.object;
   for(uint32_t j=0;j<children;j++){
    struct ssx3_ui_object *child=ssx3_ui_graph_find(&s->graph,u32(record+0x24+4u*j));
    if(child){ssx3_ui_screen_detach(s,child);ssx3_ui_group_append(&menu->group,child);}
   }
   ssx3_ui_menu_load(menu,d);
  }else if(type==5){
   struct ssx3_ui_object *first=ssx3_ui_graph_find(&s->graph,u32(record+0x20));
   struct ssx3_ui_object *second=ssx3_ui_graph_find(&s->graph,u32(record+0x24));
   if(first&&first==second)return SSX3_UI_SCREEN_INVALID;
   if((first&&first->parent&&!first->list_group&&!first->list_screen)||
      (second&&second->parent&&!second->list_group&&!second->list_screen))return SSX3_UI_SCREEN_INVALID;
   struct ssx3_ui_pair *pair=malloc(sizeof *pair);if(!pair)return SSX3_UI_SCREEN_NOMEM;
   ssx3_ui_pair_construct(pair,s,initial_vector);object=&pair->object;
   ssx3_ui_object_load_mesh_header(object,d->identifier,d->source_flags,d);
   if(first){ssx3_ui_screen_detach(s,first);ssx3_ui_pair_adopt(pair,0,first);}
   if(second){second->flags&=~UINT32_C(1);ssx3_ui_screen_detach(s,second);ssx3_ui_pair_adopt(pair,1,second);}
  }else if(type==6){
   struct ssx3_ui_object *track=ssx3_ui_graph_find(&s->graph,u32(record+0x24));
   struct ssx3_ui_object *thumb=ssx3_ui_graph_find(&s->graph,u32(record+0x28));
   if(track&&track==thumb)return SSX3_UI_SCREEN_INVALID;
   if((track&&track->parent&&!track->list_group&&!track->list_screen)||(thumb&&thumb->parent&&!thumb->list_group&&!thumb->list_screen))return SSX3_UI_SCREEN_INVALID;
   struct ssx3_ui_slider *slider=malloc(sizeof *slider);if(!slider)return SSX3_UI_SCREEN_NOMEM;
   ssx3_ui_slider_construct(slider,s,initial_vector);object=&slider->object;ssx3_ui_slider_load(slider,d);
   if(track){ssx3_ui_screen_detach(s,track);ssx3_ui_slider_adopt(slider,0,track);}
   if(thumb){ssx3_ui_screen_detach(s,thumb);ssx3_ui_slider_adopt(slider,1,thumb);}
  }else if(type==9){
   struct ssx3_ui_object *background=ssx3_ui_graph_find(&s->graph,u32(record+0x20));
   struct ssx3_ui_object *fill=ssx3_ui_graph_find(&s->graph,u32(record+0x24));
   if(background&&background==fill)return SSX3_UI_SCREEN_INVALID;
   if((background&&background->parent&&!background->list_group&&!background->list_screen)||
      (fill&&fill->parent&&!fill->list_group&&!fill->list_screen))return SSX3_UI_SCREEN_INVALID;
   struct ssx3_ui_progress *progress=malloc(sizeof *progress);if(!progress)return SSX3_UI_SCREEN_NOMEM;
   ssx3_ui_progress_construct(progress,s,initial_vector);object=&progress->object;
   ssx3_ui_progress_load(progress,d);
   if(background){ssx3_ui_screen_detach(s,background);ssx3_ui_progress_adopt(progress,0,background);}
   if(fill){ssx3_ui_screen_detach(s,fill);ssx3_ui_progress_adopt(progress,1,fill);}
  }else if(type==16){
   if(!s->context||!s->context->engine)return SSX3_UI_SCREEN_INVALID;
   struct ssx3_ui_text_list *list=malloc(sizeof *list);if(!list)return SSX3_UI_SCREEN_NOMEM;
   ssx3_ui_text_list_construct(list,s,initial_vector);object=&list->children.object;
   for(unsigned j=0;j<record[0x22];j++){
    struct ssx3_ui_object *child=ssx3_ui_graph_find(&s->graph,u32(record+0x2c+4u*j));
    if(child){ssx3_ui_screen_detach(s,child);ssx3_ui_group_append(&list->children,child);}
   }
   int error=0;if(!ssx3_ui_text_list_load(list,record,length,d,&error)){
    object->node_ops->destroy(object);free(object);s->context->engine->native_error=error?error:EIO;
    return error==ENOMEM?SSX3_UI_SCREEN_NOMEM:SSX3_UI_SCREEN_INVALID;
   }
  }else if(type==17){
   struct ssx3_ui_object *track=ssx3_ui_graph_find(&s->graph,u32(record+0x20));
   struct ssx3_ui_object *thumb=ssx3_ui_graph_find(&s->graph,u32(record+0x24));
   /* One owner cannot safely destroy a duplicate child twice. */
   if(track&&track==thumb)return SSX3_UI_SCREEN_INVALID;
   /* A non-list child with a parent may already be owned by another
    * composite; 1A8640 cannot transfer that owner's slot. */
   if((track&&track->parent&&!track->list_group&&!track->list_screen)||
      (thumb&&thumb->parent&&!thumb->list_group&&!thumb->list_screen))return SSX3_UI_SCREEN_INVALID;
   struct ssx3_ui_scrollbar *bar=malloc(sizeof *bar);if(!bar)return SSX3_UI_SCREEN_NOMEM;
   ssx3_ui_scrollbar_construct(bar,s,initial_vector);object=&bar->object;
   ssx3_ui_object_load_mesh_header(object,d->identifier,d->source_flags,d);
   if(track){ssx3_ui_screen_detach(s,track);track->parent=object;bar->track=track;}
   if(thumb){ssx3_ui_screen_detach(s,thumb);thumb->parent=object;bar->thumb=thumb;}
  }else if(type==7){
   if(length<0x28||!s->context||!s->context->engine->text_globals)return SSX3_UI_SCREEN_INVALID;
   struct ssx3_ui_text *text=malloc(sizeof *text);if(!text)return SSX3_UI_SCREEN_NOMEM;
   ssx3_ui_text_construct(text,s,initial_vector,s->context->engine->text_globals->default_vector);
   ssx3_ui_text_bind_node(text);object=&text->object;
   if(!ssx3_ui_text_load(text,record,length,d)){object->node_ops->destroy(object);free(text);return SSX3_UI_SCREEN_INVALID;}
  }else{
   struct ssx3_ui_mesh *mesh=malloc(sizeof *mesh);if(!mesh){at+=length;continue;}
   ssx3_ui_mesh_construct(mesh,initial_vector);object=&mesh->object;object->screen=s;
   ssx3_ui_object_load_mesh_header(object,d->identifier,d->source_flags,d);
   if(!ssx3_ui_mesh_load(mesh,record,length,initial_vector)||!ssx3_ui_mesh_admit(mesh)){
    mesh->object.node_ops->destroy(object);free(mesh);return SSX3_UI_SCREEN_INVALID;}
  }
  s->graph.objects[inserted++]=object;append_node(s,object);at+=length;
 }
 /* 1AA5F0 calls +44 only after every node/child transfer is complete,
  * including nodes now owned by composites. A failure retains this graph. */
 for(size_t i=0;i<s->graph.count;i++){
  struct ssx3_ui_object *object=s->graph.objects[i];
  if(object&&s->context&&s->context->ops&&s->context->ops->configure_node){
   int error=0;
   if(!s->context->ops->configure_node(s->context,object,&error)){
    if(s->context->engine&&!s->context->engine->native_error)
     s->context->engine->native_error=error?error:EIO;
    fprintf(stderr,"UI_NODE_CONFIG_FAILURE index=%zu identifier=%u type=%u error=%d\n",i,object->identifier,object->definition?object->definition->node_kind:0,error);
    return error==ENOMEM?SSX3_UI_SCREEN_NOMEM:SSX3_UI_SCREEN_UNSUPPORTED;
   }
  }
 }
 return SSX3_UI_SCREEN_OK;
}
void ssx3_ui_screen_update(struct ssx3_ui_screen *s,uint32_t frame)
{
 for(struct ssx3_ui_object *o=s->first;o;o=o->next)ssx3_ui_node_update(o,frame);
 ssx3_ui_object_update(&s->root,frame);
}
static void wide_bounds(const struct ssx3_ui_object *o,float parent,unsigned depth,float *left,float *right,int *found)
{
 if(!o||depth>=32||!(o->flags&0x40u))return;
 float x=parent+o->position[0];unsigned kind=o->definition?o->definition->node_kind:UINT32_MAX;
 if(kind==0||kind==3||kind==16||ssx3_ui_group_is(o)){
  const struct ssx3_ui_group *g=(const struct ssx3_ui_group *)o;
  for(const struct ssx3_ui_object *c=g->first;c;c=c->next)wide_bounds(c,x,depth+1,left,right,found);
  return;
 }
 if(kind==5){const struct ssx3_ui_pair *p=(const struct ssx3_ui_pair *)o;wide_bounds(p->first,x,depth+1,left,right,found);wide_bounds(p->second,x,depth+1,left,right,found);return;}
 if(kind==6){const struct ssx3_ui_slider *p=(const struct ssx3_ui_slider *)o;wide_bounds(p->track,x,depth+1,left,right,found);wide_bounds(p->thumb,x,depth+1,left,right,found);return;}
 if(kind==9){const struct ssx3_ui_progress *p=(const struct ssx3_ui_progress *)o;wide_bounds(p->background,x,depth+1,left,right,found);wide_bounds(p->fill,x,depth+1,left,right,found);return;}
 if(kind==17){const struct ssx3_ui_scrollbar *p=(const struct ssx3_ui_scrollbar *)o;wide_bounds(p->track,x,depth+1,left,right,found);wide_bounds(p->thumb,x,depth+1,left,right,found);return;}
 float a=x,b=x;
 if(kind==1){float positions[4][4];
  if(ssx3_ui_sprite_positions((const struct ssx3_ui_sprite *)o,parent,0,positions)){
   a=b=positions[0][0];for(unsigned i=1;i<4;i++){if(positions[i][0]<a)a=positions[i][0];if(positions[i][0]>b)b=positions[i][0];}}
 }else if(ssx3_ui_text_is(o)){
  const struct ssx3_ui_text *t=(const struct ssx3_ui_text *)o;
  struct ssx3_ui_engine *engine=o->screen&&o->screen->context?o->screen->context->engine:NULL;
  struct ssx3_native_font_resource *font=engine&&engine->fonts?engine->fonts->entries[t->text_flags&3u].font:NULL;
  if(font&&engine->text_globals&&t->text_buffer){struct ssx3_native_font_instance style=font->style;
   ssx3_ui_text_prepare_font(t,&style,style.base_scale_x,style.base_scale_y,engine->text_globals);
   float width=0.0f;
   for(int32_t i=0;i<t->line_count;i++){const uint16_t *line=i?t->line_starts[i]:t->text_buffer;float bounds[4];
    ssx3_native_font_measure16(&style,o->scale[0],o->scale[1],line,bounds,0);if(bounds[2]>width)width=bounds[2];}
   unsigned anchor=(o->flags>>13)&0x3fu;if(!(anchor&8u))a=x-((anchor&0x20u)?width:width*0.5f);b=a+width;
  }
 }else if(kind==8){const struct ssx3_ui_mesh *m=(const struct ssx3_ui_mesh *)o;
  if(m->source_positions&&m->vertex_count){a=b=x+m->source_positions[0][0]*o->scale[0];
   for(size_t i=1;i<m->vertex_count;i++){float v=x+m->source_positions[i][0]*o->scale[0];if(v<a)a=v;if(v>b)b=v;}}
 }else if(o->node_ops&&o->node_ops->extent){float size[3]={0};o->node_ops->extent(o,size);b=x+size[0];
 }
 if(b<a){float q=a;a=b;b=q;}
 if(!*found){*left=a;*right=b;*found=1;}else{if(a<*left)*left=a;if(b>*right)*right=b;}
}
void ssx3_ui_screen_draw(struct ssx3_ui_screen *s,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,float parent_x,float parent_y)
{
 float margin=0.0f;
 if(!s->centered_composition&&r->graphics&&r->graphics->color_target==r->default_color_target)
  margin=ssx3_widescreen_margin(r->graphics->default_width,r->graphics->default_height);
 if(margin>0.0f&&r->camera&&r->camera->projection==0.0f&&r->camera->vector[2]>0.0f)
  margin*=r->camera->vector[2]/640.0f;
 for(struct ssx3_ui_object *o=s->first;o;o=o->next){
  if(o->flags&0x40u){
   float y=ssx3_native_original_add_f32(parent_y,s->root.position[1]);
   float x=ssx3_native_original_add_f32(parent_x,s->root.position[0]);
   if(margin>0.0f){float left=0,right=0;int found=0;wide_bounds(o,x,0,&left,&right,&found);
    if(found){
     unsigned kind=o->definition?o->definition->node_kind:UINT32_MAX;
     if((kind==1||ssx3_ui_text_is(o))&&right-left<320.0f){
      int changed;do{changed=0;for(struct ssx3_ui_object *peer=s->first;peer;peer=peer->next){
      unsigned peer_kind=peer->definition?peer->definition->node_kind:UINT32_MAX;
      if(peer==o||!(peer->flags&0x40u)||(peer_kind!=1&&!ssx3_ui_text_is(peer)))continue;
      float dy=peer->position[1]-o->position[1];if(dy< -16.0f||dy>16.0f)continue;
      float a=0,b=0;int valid=0;wide_bounds(peer,x,0,&a,&b,&valid);
      if(valid&&b-a<320.0f&&a<=right+24.0f&&b>=left-24.0f){if(a<left){left=a;changed=1;}if(b>right){right=b;changed=1;}}
      }}while(changed);
     }
     float factor=right-left>=640.0f?0.0f:((left+right)*0.5f-320.0f)/160.0f;if(factor< -1.0f)factor=-1.0f;if(factor>1.0f)factor=1.0f;x+=margin*factor;}}
   o->node_ops->draw(o,r,banks,x,y);
   if(ssx3_renderer_has_error(r))return;
  }
 }
}
enum ssx3_ui_action_status ssx3_ui_screen_tick(struct ssx3_ui_screen *s)
{
 for(struct ssx3_ui_event *e=s->events.first;e;){
  struct ssx3_ui_event *next=e->next;
  if(e->previous!=e->current){
   uint16_t before=e->current;size_t cursor=0;enum ssx3_ui_action_status status=ssx3_ui_action_tick(&s->actions,&s->graph,&s->events,s,e,&cursor);
   if(status!=SSX3_UI_ACTION_OK){const struct ssx3_ui_action *a=ssx3_ui_action_by_number(&s->actions,before);
    fprintf(stderr,"UI_ACTION_FAILURE status=%d action=%u previous=%u current=%u cursor=%zu id=%u commands=%zu context=%d native=%d\n",(int)status,(unsigned)before,(unsigned)e->previous,(unsigned)e->current,cursor,a?a->id:0,a?a->count:0,s->context?s->context->identity:0,s->context&&s->context->engine?s->context->engine->native_error:0);return status;}
   if(!(e->flags&1u))ssx3_ui_event_remove(&s->events,e);
  }
  e=next;
 }
 struct ssx3_ui_event *selected=s->events.first;
 for(struct ssx3_ui_event *e=s->events.first;e;e=e->next)if(e->flags&2u){selected=e;break;}
 ssx3_ui_screen_update(s,selected?selected->current:UINT16_MAX);return SSX3_UI_ACTION_OK;
}
int ssx3_ui_screen_set_active(struct ssx3_ui_screen *s,int active,int *error)
{
 for(struct ssx3_ui_object *o=s->first;o;){
  struct ssx3_ui_object *next=o->next;
  if(!ssx3_ui_node_set_active(o,active,error))return 0;
  o=next;
 }
 s->root.flags=(s->root.flags&~UINT32_C(0x10))|(active?UINT32_C(0x10):0);return 1;
}
