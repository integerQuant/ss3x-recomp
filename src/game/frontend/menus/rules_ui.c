#include "frontend/menus/rules_ui.h"
#include "frontend/menus/rules.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/selector.h"
#include "frontend/ui/text.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/first_state_context.h"
#include <errno.h>
#include <string.h>

int ssx3_frontend_rules_recolor(struct ssx3_ui_screen *screen,unsigned count,const int8_t disabled[14],int *error)
{
 if(!error)return 0;*error=0;if(!screen||!disabled){*error=EINVAL;return 0;}
 if(count>11)count=11;
 for(unsigned i=0;i<count;i++){
  char selector_name[]={i<10?(char)('0'+i):'a','b',0};
  char text_name[]={selector_name[0],'t',0};
  struct ssx3_ui_object *so=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id(selector_name));
  struct ssx3_ui_object *to=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id(text_name));
  if(!so||!to)continue;
  if(!so->definition||so->definition->node_kind!=2||!to->definition||to->definition->node_kind!=7||so->command>14){*error=EINVAL;return 0;}
  struct ssx3_ui_selector *s=(void *)so;struct ssx3_ui_text *t=(void *)to;
  /* Rule zero has its own counter byte at +51, initialized zero by 9B830. */
  int off=so->command&&disabled[so->command-1]>0;
  if(off){static const float grey[4]={0.5f,0.0f,0.0f,0.0f};
   t->text_flags|=0x10u;memcpy(t->default_first,grey,sizeof grey);to->flags|=0x20u;
   s->style|=0x20u;memcpy(s->disabled_color,grey,sizeof grey);so->flags|=0x20u;
  }else {t->text_flags&=(uint8_t)~0x10u;to->flags&=~UINT32_C(0x20);
   s->style&=(uint8_t)~0x20u;so->flags&=~UINT32_C(0x20);}
 }
 return 1;
}
/* 9B410 fills the eleven physical rows from the actual current menu window.
 * It uses 1AD8D0 for literal seconds and 1AE1E0 for locale entries. */
int ssx3_frontend_rules_populate(struct ssx3_ui_screen *screen,const struct ssx3_frontend_rules *rules,
 const uint8_t *rows,unsigned count,unsigned start,const int8_t disabled[14],int *error)
{
 if(!error)return 0;*error=0;if(!screen||!rules||!rows||!disabled||start>count){*error=EINVAL;return 0;}
 for(unsigned i=0;i<11&&start+i<count;i++){
  char selector_name[]={i<10?(char)('0'+i):'a','b',0};char text_name[]={selector_name[0],'t',0};
  struct ssx3_ui_object *so=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id(selector_name));
  struct ssx3_ui_object *to=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id(text_name));
  if(!so||!to)continue;
  unsigned rule=rows[start+i];const char *title=ssx3_frontend_rule_title(rule);
  if(!title||!so->definition||so->definition->node_kind!=2||!to->definition||to->definition->node_kind!=7){*error=EINVAL;return 0;}
  ((struct ssx3_ui_text *)to)->text_key=ssx3_ui_name_id(title);to->flags&=~UINT32_C(4);
  struct ssx3_ui_selector *selector=(void *)so;ssx3_ui_selector_clear(selector);so->command=rule;
  unsigned choices=0;const struct ssx3_frontend_rule_choice *list=ssx3_frontend_rule_choices(rule,&choices);
  for(unsigned j=0;j<choices;j++){
   int ok=list[j].localized?ssx3_ui_selector_add_locale(selector,ssx3_ui_name_id(list[j].text),list[j].value,error):
    ssx3_ui_selector_add_literal(selector,list[j].text,list[j].value,error);
   if(!ok)return 0;
  }
  if(!rule)ssx3_ui_object_set_visible(so,0);
  else {uint32_t current=ssx3_frontend_rules_get(rules,(int32_t)rule);unsigned j=0;
   while(j<selector->count&&selector->entries[j].value!=current)j++;
   if(j>=selector->count){*error=EINVAL;return 0;}ssx3_ui_selector_select(selector,(uint8_t)j);}
 }
 struct ssx3_ui_object *object=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id("Menu"));
 if(!object||!object->definition||object->definition->node_kind!=3){*error=EINVAL;return 0;}
 struct ssx3_ui_menu *menu=(void *)object;if(menu->selected_index>=count){*error=EINVAL;return 0;}
 int first=rows[menu->selected_index]==0;
 if(first){struct ssx3_ui_object *left=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id("arrw_left"));
  struct ssx3_ui_object *right=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id("arrw_right"));
  if(left)ssx3_ui_object_set_visible(left,0);if(right)ssx3_ui_object_set_visible(right,0);}
 const struct ssx3_ui_action *action=ssx3_ui_action_by_id(&screen->actions,ssx3_ui_name_id(first?"normal":"greyedout"));
 if(action&&ssx3_ui_event_enqueue(&screen->events,action->number,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}
 return ssx3_frontend_rules_recolor(screen,count,disabled,error);
}
/* 9B830 clears selector bit zero on every authored physical row and hides
 * text beyond the actual event-specific list. */
int ssx3_frontend_rules_finish_activation(struct ssx3_ui_screen *screen,unsigned count,int *error)
{
 if(!error)return 0;*error=0;if(!screen||count>11){*error=EINVAL;return 0;}
 for(unsigned i=0;i<11;i++){
  char selector_name[]={i<10?(char)('0'+i):'a','b',0};char row_name[]={selector_name[0],0};
  struct ssx3_ui_object *so=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id(selector_name));
  struct ssx3_ui_object *row=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id(row_name));
  if(!so||!row||!so->definition||so->definition->node_kind!=2||!row->definition||row->definition->node_kind!=5){*error=EINVAL;return 0;}
  so->flags&=~UINT32_C(1);if(i>=count){ssx3_ui_object_set_visible(row,0);row->flags|=UINT32_C(0x20);}
 }
 return 1;
}
