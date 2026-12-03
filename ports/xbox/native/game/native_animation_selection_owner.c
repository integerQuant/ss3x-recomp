#include "native_animation_selection_owner.h"
#include <stdlib.h>
struct choice_default {uint32_t selection,animation,weight,flags;};
/* Decoded title data, native game integers; this private asset stays out of Git. */
static const struct choice_default defaults[0x1d8]={
#include "native_animation_selection_defaults.inc"
};
struct ssx3_animation_selection_owner *ssx3_animation_selection_create(void)
{
 struct ssx3_animation_selection_owner *owner=calloc(1,sizeof *owner);
 if(!owner)return NULL;
 uint32_t previous=0x1b6u;
 for(unsigned i=0;i<0x1d8;i++) {
  const struct choice_default *d=&defaults[i];
  owner->choices[i]=(struct ssx3_menu_animation_choice){d->animation,d->weight,d->flags};
  /* 20C1E0 only updates the start at a category transition. */
  if(d->selection!=previous) {
   previous=d->selection;owner->selections[previous].first=(int16_t)i;
  }
  ++owner->selections[previous].count;
 }
 owner->catalog.selections=owner->selections;owner->catalog.selection_count=0x1b5;
 owner->catalog.choices=owner->choices;owner->catalog.choice_count=0x1d8;
 return owner;
}
void ssx3_animation_selection_destroy(struct ssx3_animation_selection_owner **slot)
{if(slot&&*slot){free(*slot);*slot=NULL;}}
