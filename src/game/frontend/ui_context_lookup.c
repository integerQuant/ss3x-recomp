#include "frontend/ui_context_lookup.h"
#include "frontend/ui_engine.h"
struct ssx3_ui_context *ssx3_ui_context_find_identity(const struct ssx3_ui_engine *engine,int32_t identity)
{
 for(struct ssx3_ui_context *context=engine->first_primary_context;context;context=context->next)
  if(context->identity==identity)return context;
 for(struct ssx3_ui_context *context=engine->first_context;context;context=context->next)
  if(context->identity==identity)return context;
 return NULL;
}
