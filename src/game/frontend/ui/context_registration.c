#include "frontend/ui/context_registration.h"

enum ssx3_ui_engine_status ssx3_ui_engine_register_ordinary(
 struct ssx3_ui_engine *engine,struct ssx3_ui_context *context,int active,int transition)
{
 if(!engine||!context||context->engine!=engine||context->registered||context->retirement_owned||context->retirement_executing||context->next||context->previous)
  return SSX3_UI_ENGINE_INVALID;
 struct ssx3_ui_context *current=engine->first_primary_context;
 while(current&&!(current->state_flags&0x20u))current=current->next;
 if(current){
  if(((current->state_flags>>8)&63u)==5u){
   unsigned phase=14u|((unsigned)transition&1u);
   current->state_flags=(uint16_t)((current->state_flags&0xc77fu)|(phase<<7));
  }
 }else{
  context->state_flags=(uint16_t)((context->state_flags&0xc2ffu)|0x200u);active=1;
 }
 context->next=engine->first_primary_context;context->previous=NULL;
 if(context->next)context->next->previous=context;else engine->last_primary_context=context;
 engine->first_primary_context=context;context->primary_registered=1;context->registered=1;
 context->state_flags=(uint16_t)((context->state_flags&~0x20u)|(((unsigned)active&1u)<<5));
 return SSX3_UI_ENGINE_OK;
}

enum ssx3_ui_engine_status ssx3_ui_engine_replace_primary(
 struct ssx3_ui_engine *engine,struct ssx3_ui_context *context)
{
 if(!engine||!context||context->engine!=engine||context->registered||context->retirement_owned||context->retirement_executing||context->next||context->previous)
  return SSX3_UI_ENGINE_INVALID;
 struct ssx3_ui_context *current=engine->first_primary_context;
 if(current&&(current->state_flags&1u)){
  do {
   if(((current->state_flags>>8)&63u)<=5u)
    current->state_flags=(uint16_t)((current->state_flags&0xc7ffu)|0x780u);
   current->state_flags|=0x4000u;current=current->next;
  }while(current&&(current->state_flags&1u));
 }else if(current&&!(current->state_flags&0x20u))current=NULL;
 if(current&&!(current->state_flags&0x40u)&&((current->state_flags>>8)&63u)<=5u){
  current->state_flags=(uint16_t)((current->state_flags&0xc6ffu)|0x680u);
  context->state_flags=(uint16_t)((context->state_flags&0xc1dfu)|0x100u);
 }else context->state_flags=(uint16_t)((context->state_flags&0xc2ffu)|0x220u);
 context->next=engine->first_primary_context;context->previous=NULL;
 if(context->next)context->next->previous=context;else engine->last_primary_context=context;
 engine->first_primary_context=context;context->primary_registered=1;context->registered=1;
 return SSX3_UI_ENGINE_OK;
}

enum ssx3_ui_engine_status ssx3_ui_engine_register_modal(
 struct ssx3_ui_engine *engine,struct ssx3_ui_context *context)
{
 if(!engine||!context||context->engine!=engine||context->registered||context->retirement_owned||context->retirement_executing||
    context->next||context->previous||
    (context->parent&&context->parent->engine!=engine))return SSX3_UI_ENGINE_INVALID;
 struct ssx3_ui_context *parent=context->parent?context->parent:engine->first_primary_context;
 if(parent){
  uint16_t flags=(uint16_t)(parent->state_flags&~0x20u);
  uint16_t advanced=(uint16_t)((flags&~1u)+2u);
  parent->state_flags=(uint16_t)((flags&~6u)|(advanced&6u));
 }
 context->state_flags|=0x21u;
 context->next=engine->first_primary_context;context->previous=NULL;
 if(context->next)context->next->previous=context;else engine->last_primary_context=context;
 engine->first_primary_context=context;context->primary_registered=1;context->registered=1;
 return SSX3_UI_ENGINE_OK;
}

enum ssx3_ui_engine_status ssx3_ui_engine_register_primary(
 struct ssx3_ui_engine *engine,struct ssx3_ui_context *context)
{
 if(!engine||!context||context->engine!=engine||context->registered||context->retirement_owned||context->retirement_executing||
    context->next||context->previous)return SSX3_UI_ENGINE_INVALID;
 /*1A8680 returns the actual head, regardless of its phase.1AAAB0 tests
  * only that head before changing either object's source transition bits. */
 struct ssx3_ui_context *current=engine->first_primary_context;
 if(current&&(current->state_flags&0x20u)&&!(current->state_flags&0x40u)&&
    ((current->state_flags>>8)&0x3fu)<=5u){
  current->state_flags=(uint16_t)((current->state_flags&0xc6ffu)|0x680u);
  context->state_flags=(uint16_t)((context->state_flags&0xc1dfu)|0x100u);
 }else context->state_flags=(uint16_t)((context->state_flags&0xc2ffu)|0x220u);
 /*1A8700 inserts at the real primary head. The native list removes only
  * sentinel representation; traversal order and owned links remain the same. */
 context->next=current;context->previous=NULL;
 if(current)current->previous=context;else engine->last_primary_context=context;
 engine->first_primary_context=context;context->primary_registered=1;context->registered=1;
 return SSX3_UI_ENGINE_OK;
}

/* Source1AA9C0 begins at1A8680's actual primary head, then follows the
 * same next links1AAF80 captures. Nonpositive counts make no changes. */
enum ssx3_ui_engine_status ssx3_ui_engine_request_close_primary(struct ssx3_ui_engine *engine,int32_t count)
{
 if(!engine)return SSX3_UI_ENGINE_INVALID;
 struct ssx3_ui_context *context=engine->first_primary_context;
 for(int32_t i=0;i<count&&context;i++,context=context->next)
  context->state_flags=(uint16_t)((context->state_flags&0xc6ffu)|0x680u);
 return SSX3_UI_ENGINE_OK;
}
