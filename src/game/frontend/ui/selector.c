#include "frontend/ui/selector.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/context.h"
#include "frontend/ui/engine.h"
#include "frontend/ui/input.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/text.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* 1AE1E0 stores a separately owned locale result for each entry. */
static int replace_text(struct ssx3_ui_selector_entry *entry,const uint16_t *value,int *error)
{
 size_t count=0;while(value[count]){if(count==(SIZE_MAX/sizeof(uint16_t))-1){*error=EOVERFLOW;return 0;}count++;}
 uint16_t *copy=malloc((count+1)*sizeof *copy);if(!copy){*error=ENOMEM;return 0;}
 memcpy(copy,value,(count+1)*sizeof *copy);free(entry->text);entry->text=copy;return 1;
}
int ssx3_ui_selector_add_locale(struct ssx3_ui_selector *s,uint32_t key,uint32_t value,int *error)
{
 if(!error)return 0;*error=0;if(!s||s->count>=32||!s->object.screen||!s->object.screen->context||
    !s->object.screen->context->engine){*error=EINVAL;return 0;}
 struct ssx3_ui_selector_entry *entry=&s->entries[s->count];
 struct ssx3_ui_locale *locale=s->object.screen->context->engine->locale;
 if(locale){const uint16_t *text=NULL;if(!ssx3_ui_locale_lookup(locale,key,&text,error))return 0;
  if(text&&!replace_text(entry,text,error))return 0;
  if(text){entry->locale_key=key;entry->value=value;}}
 ++s->count;return 1;
}
/* 1AD8D0/1A75F0: the original retains the narrow input and owns a wide
 * signed-byte conversion for presentation. */
int ssx3_ui_selector_add_literal(struct ssx3_ui_selector *s,const char *literal,uint32_t value,int *error)
{
 if(!error)return 0;*error=0;
 if(!s||!literal||s->count>=32){*error=EINVAL;return 0;}
 size_t n=strlen(literal);if(n>(SIZE_MAX/sizeof(uint16_t))-1){*error=EOVERFLOW;return 0;}
 uint16_t *wide=malloc((n+1)*sizeof *wide);if(!wide){*error=ENOMEM;return 0;}
 for(size_t i=0;i<n;i++)wide[i]=(uint16_t)(int16_t)(int8_t)literal[i];wide[n]=0;
 struct ssx3_ui_selector_entry *entry=&s->entries[s->count++];
 entry->locale_key=0;entry->value=value;entry->text=wide;entry->literal=literal;return 1;
}
const char *ssx3_ui_selector_selected_literal(const struct ssx3_ui_selector *s)
{return s&&s->selected<s->count?s->entries[s->selected].literal:NULL;}
/* 1AD9F0 retires owned item text before replacing the selector list. */
void ssx3_ui_selector_clear(struct ssx3_ui_selector *s)
{if(!s)return;for(unsigned i=0;i<s->count;i++){free(s->entries[i].text);memset(&s->entries[i],0,sizeof s->entries[i]);}s->count=0;s->selected=0;}
void ssx3_ui_selector_select(struct ssx3_ui_selector *s,uint8_t index)
{if(s&&index<s->count)s->selected=index;}
int ssx3_ui_selector_choose(struct ssx3_ui_selector *s,uint8_t index,int *error)
{
 if(!error)return 0;*error=0;if(!s||index>=s->count||!s->object.screen||!s->object.screen->context||!s->object.screen->context->ops){*error=EINVAL;return 0;}
 if(index==s->selected)return 1;s->selected=index;struct ssx3_ui_context *context=s->object.screen->context;
 if(!context->ops->menu_notify){*error=ENOTSUP;return 0;}return context->ops->menu_notify(context,&s->object,9,error);
}
int ssx3_ui_selector_refresh(struct ssx3_ui_selector *s,int *error)
{
 if(!error)return 0;*error=0;if(!s||!s->object.screen||!s->object.screen->context||
    !s->object.screen->context->engine){*error=EINVAL;return 0;}
 struct ssx3_ui_locale *locale=s->object.screen->context->engine->locale;if(!locale)return 1;
 for(unsigned i=0;i<s->count;i++)if(s->entries[i].locale_key){const uint16_t *text=NULL;
  if(!ssx3_ui_locale_lookup(locale,s->entries[i].locale_key,&text,error))return 0;
  if(text&&!replace_text(&s->entries[i],text,error))return 0;}
 return 1;
}
static void selector_destroy(struct ssx3_ui_object *object)
{
 struct ssx3_ui_selector *s=(void *)object;
 for(unsigned i=0;i<s->count;i++){free(s->entries[i].text);s->entries[i].text=NULL;}
 s->count=0;ssx3_ui_object_destroy_base(object);
}
static void selector_update(struct ssx3_ui_object *object,uint32_t frame)
{ssx3_ui_object_update(object,frame);}
/* Actual selector Back operation shared with admitted native input. */
int ssx3_ui_selector_back(struct ssx3_ui_selector *s,int *error)
{
 if(!error)return 0;*error=0;
 if(!s||!s->object.screen||!s->object.screen->context||!s->object.screen->context->ops){*error=EINVAL;return 0;}
 struct ssx3_ui_object *object=&s->object;struct ssx3_ui_context *context=object->screen->context;
  if(!context->ops->menu_notify){*error=ENOTSUP;return 0;}
  if(!context->ops->menu_notify(context,object,6,error))return 0;
  uint32_t answer=0x101;
  if(context->ops->selector_query&&!context->ops->selector_query(context,object,4,&answer,error))return 0;
  if((answer&0x100u)&&object->definition){uint16_t id=object->definition->action_numbers[3];
   if(id!=UINT16_MAX&&ssx3_ui_event_enqueue(&object->screen->events,id,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}}
  if(object->screen->context->engine->sound){struct ssx3_ui_sound *sound=object->screen->context->engine->sound;
   if(!sound->play){*error=ENOTSUP;return 0;}
   uint32_t selection=(answer&1u)?object->navigation_action[1]:(answer&0x10u)?object->navigation_action[0]:0u;
   if(!sound->play(sound,selection,error))return 0;}
 return 1;
}
static int selector_input(struct ssx3_ui_object *object,struct ssx3_native_ui_input *input,int *consumed,int *error)
{
 struct ssx3_ui_selector *s=(void *)object;*consumed=0;if(!s->count)return 1;
 struct ssx3_ui_context *context=object->screen?object->screen->context:NULL;
 if(!context||!context->ops){*error=EINVAL;return 0;}
 int first=0,alternate=0;
 if(!ssx3_native_ui_input_action(input,0x74,&first)){*error=EIO;return 0;}
 if(!first||object->flags&1u){if(!ssx3_native_ui_input_action(input,0x73,&alternate)){*error=EIO;return 0;}}
 int direction=(first&&!(object->flags&1u))||(alternate&&(object->flags&1u))?-1:0;
 if(!direction){first=alternate=0;
  if(!ssx3_native_ui_input_action(input,0x75,&first)){*error=EIO;return 0;}
  if(!first||object->flags&1u){if(!ssx3_native_ui_input_action(input,0x72,&alternate)){*error=EIO;return 0;}}
  if((first&&!(object->flags&1u))||(alternate&&(object->flags&1u)))direction=1;
 }
 if(!direction){
  int back=0;if(!ssx3_native_ui_input_action(input,0x7b,&back)){*error=EIO;return 0;}
  if(!back)return 1;
  if(!ssx3_ui_selector_back(s,error))return 0;
  *consumed=1;return 1;
 }
 uint8_t next=s->selected;
 if(direction<0){if(next)--next;else if(object->flags&0x80u)next=s->count-1;}
 else {if((unsigned)next+1u<s->count)++next;else if(object->flags&0x80u)next=0;}
 if(next!=s->selected&&!ssx3_ui_selector_choose(s,next,error))return 0;
 /* The inherited selector +54 callback returns 0x101 for Game Options. */
 uint32_t answer=0x101;
 if(context->ops->selector_query&&!context->ops->selector_query(context,object,
    direction<0?((object->flags&1u)?3u:0u):((object->flags&1u)?2u:1u),&answer,error))return 0;
 if((answer&0x100u)&&object->definition){unsigned action=direction<0?8u:9u;
  uint16_t id=object->definition->action_numbers[action];
  if(id!=UINT16_MAX&&ssx3_ui_event_enqueue(&object->screen->events,id,1)!=SSX3_UI_ACTION_OK){*error=ENOMEM;return 0;}}
 if(object->screen->context->engine->sound){struct ssx3_ui_sound *sound=object->screen->context->engine->sound;
  if(!sound->play){*error=ENOTSUP;return 0;}
  uint32_t selection=(answer&1u)?1u:(answer&0x10u)?object->navigation_action[0]:0u;
  if(!sound->play(sound,selection,error))return 0;}
 *consumed=1;return 1;
}
/* The selector owns the strings; the draw-local native text view borrows the
 * selected one only for this synchronous glyph submission. */
static void selector_draw(struct ssx3_ui_object *object,struct ssx3_renderer *renderer,
 struct ssx3_command_banks *banks,float x,float y)
{
 struct ssx3_ui_selector *s=(void *)object;if(!s->count||s->selected>=s->count)return;
 struct ssx3_ui_engine *engine=object->screen->context->engine;
 if(!engine->text_globals||!s->entries[s->selected].text)return;
 struct ssx3_ui_text text={0};
 ssx3_ui_text_construct(&text,object->screen,object->position,engine->text_globals->default_vector);
 text.object=*object;text.object.flags|=4u;
 text.text_flags=(uint8_t)((s->style&7u)|((s->style&0x20u)?0x10u:0u));
 memcpy(text.explicit_color,s->shadow_color,sizeof text.explicit_color);
 memcpy(text.default_first,s->disabled_color,sizeof text.default_first);
 text.text_buffer=s->entries[s->selected].text;text.line_count=1;
 ssx3_ui_text_bind_node(&text);
 text.object.node_ops->draw(&text.object,renderer,banks,x,y);
}
static const struct ssx3_ui_node_ops selector_ops={.draw=selector_draw,.destroy=selector_destroy,
 .update=selector_update,.input=selector_input};
void ssx3_ui_selector_construct(struct ssx3_ui_selector *s,struct ssx3_ui_screen *screen,const float initial[3])
{
 memset(s,0,sizeof *s);ssx3_ui_object_construct(&s->object,initial);
 s->object.screen=screen;s->object.node_ops=&selector_ops;s->style=4;
 s->disabled_color[0]=0.5f;
}
int ssx3_ui_selector_load(struct ssx3_ui_selector *s,const unsigned char *record,size_t size,
 const struct ssx3_ui_node_definition *definition)
{
 if(!s||!record||size<0x28||!definition)return 0;
 ssx3_ui_object_load_mesh_header(&s->object,definition->identifier,definition->source_flags,definition);
 s->style=(uint8_t)((s->style&~7u)|(record[0x20]&3u)|((record[0x22]&1u)<<2));
 if(s->style&4u)for(unsigned i=0;i<4;i++){
  float f=ssx3_native_original_i32_f32(record[0x24+i]);
  s->shadow_color[i]=ssx3_native_original_div_f32(f,255.0f);
 }
 s->object.flags|=0x80u;return 1;
}
