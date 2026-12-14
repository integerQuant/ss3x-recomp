#include "native_ui_context.h"
#include "native_fe_menu_layout.h"
#include "native_ui_screen.h"
#include "native_ui_menu.h"
#include "native_ui_text.h"
#include "native_graphics_owner.h"
#include "native_widescreen.h"

int ssx3_ui_context_tick_screens(struct ssx3_ui_context *context)
{
 struct ssx3_ui_screen *screen=context->first_screen;
 while(screen){
  if(ssx3_ui_screen_tick(screen)!=SSX3_UI_ACTION_OK)return 0;
  /* 1A83E0 reloads the link after the real tick and its callbacks. */
  screen=screen->next_screen;
 }
 return 1;
}

float ssx3_fe_menu_margin(const struct ssx3_renderer *r)
{
 if(!r||!r->graphics||r->graphics->color_target!=r->default_color_target)return 0.0f;
 float margin=ssx3_widescreen_margin(r->graphics->default_width,r->graphics->default_height);
 return margin<=0.0f?0.0f:margin>108.0f?108.0f:margin;
}

struct menu_row {
 struct ssx3_ui_object *object;
 float y,sx,sy,x;
};
static struct menu_row save_row(struct ssx3_ui_object *object)
{
 return (struct menu_row){object,object->position[1],object->scale[0],object->scale[1],object->position[0]};
}
static float row_gap(const struct ssx3_ui_screen *s,float margin)
{
 return margin*(s&&s->asset_id==UINT32_C(0x08065fde)?0.09f:0.06f);
}
static struct menu_row place_row(struct ssx3_ui_object *object,unsigned index,float margin)
{
 struct menu_row saved=save_row(object);
 float scale=1.0f+margin*0.00065f;
 if(margin>0.0f&&object->screen&&object->screen->asset_id==UINT32_C(0x08065fde))
  object->position[0]+=margin*0.064f;
 object->position[1]+=index*row_gap(object->screen,margin);
 object->scale[0]*=scale;object->scale[1]*=scale;
 return saved;
}
static void restore_row(struct menu_row row)
{
 row.object->position[0]=row.x;row.object->position[1]=row.y;
 row.object->scale[0]=row.sx;row.object->scale[1]=row.sy;
}
int ssx3_fe_menu_row_bounds(struct ssx3_ui_object *object,unsigned index,const struct ssx3_renderer *r,float bounds[4])
{
 float margin=ssx3_fe_menu_margin(r);
 struct menu_row row=place_row(object,index,margin);
 int ok=ssx3_ui_text_line_bounds((const struct ssx3_ui_text *)object,bounds);
 restore_row(row);
 if(ok&&margin>0.0f&&object->screen&&object->parent){
  float shift=ssx3_fe_menu_offset(object->screen->asset_id,object->parent->identifier,margin);
  bounds[0]+=shift;bounds[2]+=shift;
 }
 return ok;
}

static void draw_menu(struct ssx3_ui_screen *s,struct ssx3_renderer *r,struct ssx3_command_banks *banks)
{
 float margin=ssx3_fe_menu_margin(r);
 struct ssx3_ui_object *node=margin?ssx3_ui_graph_find(&s->graph,UINT32_C(0x53c55)):NULL;
 struct ssx3_ui_object *bar=node?ssx3_ui_graph_find(&s->graph,UINT32_C(0x6ec)):NULL;
 if(!node||!node->definition||node->definition->node_kind!=3||!bar||!bar->definition||bar->definition->node_kind!=8){
  ssx3_ui_screen_draw(s,r,banks,0.0f,0.0f);return;
 }
 struct ssx3_ui_menu *menu=(struct ssx3_ui_menu *)node;
 struct menu_row rows[8],focus=save_row(bar);
 unsigned count=0;
 for(struct ssx3_ui_object *row=menu->group.first;row;row=row->next){
  if(count==8||!ssx3_ui_text_is(row)){count=0;break;}
  rows[count++].object=row;
 }
 float gap=row_gap(s,margin);
 for(unsigned i=0;i<count;i++){
  rows[i]=place_row(rows[i].object,i,margin);
  if(rows[i].object==menu->selected){
   bar->position[1]+=gap*((float)i-0.36f);
   bar->scale[1]*=1.0f+gap/(s->asset_id==UINT32_C(0x08065fde)?25.0f:20.0f);
   if(s->asset_id==UINT32_C(0x08065fde)){
    struct ssx3_ui_mesh *mesh=(struct ssx3_ui_mesh *)bar;
    if(mesh->source_positions&&mesh->vertex_count==4){
     bar->scale[0]*=1.0f+margin*0.0015f;
     bar->position[0]-=mesh->source_positions[0][0]*(bar->scale[0]-focus.sx);
    }
   }
  }
 }
 ssx3_ui_screen_draw(s,r,banks,0.0f,0.0f);
 restore_row(focus);
 for(unsigned i=0;i<count;i++)restore_row(rows[i]);
}

static struct ssx3_ui_group *prompt_group(struct ssx3_ui_screen *s,uint32_t id)
{
 struct ssx3_ui_object *o=ssx3_ui_graph_find(&s->graph,id);
 if(!ssx3_ui_group_is(o)||!(o->flags&0x40u))return NULL;
 struct ssx3_ui_object *anchor=o;
 if(o->parent&&(o->parent->identifier==0x09cbb693||o->parent->identifier==0x09cb6f33))
  anchor=o->parent;
 if(!(anchor->flags&0x40u)||anchor->position[1]!=370.0f||
    anchor->position[0]<427.0f||anchor->position[0]>430.0f)return NULL;
 return (struct ssx3_ui_group *)o;
}
static unsigned place_prompts(struct ssx3_ui_screen *s,const struct ssx3_renderer *r,struct menu_row saved[8])
{
 if(!r||!r->graphics||r->graphics->color_target!=r->default_color_target||
    s->asset_id==0x05a57e05||s->asset_id==0x061777d3)return 0;
 struct ssx3_ui_group *icons=prompt_group(s,0x06196af3);
 if(!icons)return 0;
 struct ssx3_ui_group *labels=prompt_group(s,0x0069acf4);
 if(!labels)return 0;
 struct ssx3_ui_object *buttons[4]={0},*texts[4]={0};
 for(struct ssx3_ui_object *o=icons->first;o;o=o->next){
  if(!(o->flags&0x40u))continue;
  if(!o->definition||o->definition->node_kind!=1||o->parameters[0]!=20.0f||o->parameters[1]!=20.0f)return 0;
  for(unsigned i=0;i<4;i++){
   float delta=o->position[1]-(10.0f+15.0f*i);
   if(delta>=-2.0f&&delta<=2.0f)buttons[i]=o;
  }
 }
 for(struct ssx3_ui_object *o=labels->first;o;o=o->next){
  if(!(o->flags&0x40u)||!ssx3_ui_text_is(o))continue;
  for(unsigned i=0;i<4;i++){
   float delta=o->position[1]-(15.0f+15.0f*i);
   if(delta>=-2.0f&&delta<=2.0f)texts[i]=o;
  }
 }
 unsigned count=0;
 for(unsigned i=0;i<4;i++)if(buttons[i]&&texts[i]){
  buttons[count]=buttons[i];texts[count++]=texts[i];
 }
 if(!count)return 0;
 float margin=ssx3_fe_menu_margin(r),spread=ssx3_fe_menu_right(margin);
 int main=s->asset_id==0x08065fde;
 unsigned columns=(main||count<2)?count:2;
 float left=main?340.0f+ssx3_fe_menu_split(margin):465.0f+0.36f*margin;
 float right=620.0f+spread;
 if(!main&&count==2&&right-left<190.0f)columns=1;
 float width[4]={0},total=0.0f;
 for(unsigned i=0;i<count;i++){
  float bounds[4];
  float w=ssx3_ui_text_line_bounds((struct ssx3_ui_text *)texts[i],bounds)?
   bounds[2]-bounds[0]:texts[i]->parameters[0];
  if(w>width[i%columns])width[i%columns]=w;
 }
 for(unsigned i=0;i<columns;i++)total+=width[i];
 float gap=main?16.0f:12.0f;
 float available=right-left-gap*(columns-1)-27.0f*columns;
 float fit=total>available?available/total:1.0f;
 float x=left+(available-total*fit)*0.5f;
 float start=x;
 for(unsigned i=0;i<count;i++){
  struct ssx3_ui_object *icon=buttons[i],*text=texts[i];
  saved[2*i]=save_row(icon);saved[2*i+1]=save_row(text);
  unsigned col=i%columns;
  if(!col)x=start;
  float y=count>columns?8.0f+27.0f*(i/columns):29.0f;
  float origin=icons->object.position[0]==430.0f?430.0f:427.0f;
  icon->position[0]=x-origin-spread;icon->position[1]=y;
  icon->scale[0]*=1.1f;icon->scale[1]*=1.1f;
  text->position[0]=x+27.0f-430.0f-spread;text->position[1]=y+3.5f;
  text->scale[0]*=fit;
  x+=27.0f+width[col]*fit+gap;
 }
 return count*2;
}

void ssx3_fe_ui_context_draw_screens(struct ssx3_ui_context *context,
                                     struct ssx3_renderer *renderer,
                                     struct ssx3_command_banks *banks)
{
 struct ssx3_ui_screen *screen=context->first_screen;
 while(screen){
  if(screen->root.flags&0x40u){
   struct menu_row saved[8];
   unsigned count=place_prompts(screen,renderer,saved);
   switch(screen->asset_id){
   case UINT32_C(0x08065fde):
   case UINT32_C(0x0ca31fa2):
   case UINT32_C(0x067aafb3):
    draw_menu(screen,renderer,banks);break;
   default:ssx3_ui_screen_draw(screen,renderer,banks,0.0f,0.0f);break;
   }
   for(unsigned i=0;i<count;i++)restore_row(saved[i]);
  }
  screen=screen->next_screen;
 }
}

#include <errno.h>
/*A19E0 must call the actual context selected by1AAE60. */
int ssx3_rider_notice_hud_event(struct ssx3_ui_context *context,uint32_t event,uint32_t argument)
{
 if(!context||!context->ops)return EINVAL;
 if(!context->ops->context_event)return ENOTSUP;
 int32_t result=0;int error=0;
 if(!context->ops->context_event(context,event,argument,&result,&error))return error?error:EIO;
 return error;
}

int ssx3_ui_context_text_event(struct ssx3_ui_context *context,uint32_t event,
 const uint16_t *text,size_t units)
{
 if(!context||!context->ops)return EINVAL;
 if(!context->ops->context_text_event)return ENOTSUP;
 int32_t result=0;int error=0;
 if(!context->ops->context_text_event(context,event,text,units,&result,&error))return error?error:EIO;
 return error;
}

struct ssx3_ui_object *ssx3_ui_context_find(const struct ssx3_ui_context *context,uint32_t identifier)
{
 if(!context)return NULL;
 for(struct ssx3_ui_screen *screen=context->first_screen;screen;screen=screen->next_screen){
  struct ssx3_ui_object *object=ssx3_ui_graph_find(&screen->graph,identifier);
  if(object)return object;
 }
 return NULL;
}
