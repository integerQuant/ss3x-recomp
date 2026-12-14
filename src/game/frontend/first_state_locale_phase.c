#include "frontend/first_state_locale_phase.h"
#include <errno.h>
int ssx3_native_first_state_locale_leave_overlay(struct ssx3_native_first_state *state,int *error)
{
 if(!state||!state->process||!state->process->locale||!state->process->files||!error){
  if(error)*error=EINVAL;return 0;
 }
 struct ssx3_ui_locale *locale=state->process->locale;
 if(locale->mode_flags&1u)return 1;
 for(unsigned slot=12;slot<16;slot++)
  if(!ssx3_ui_locale_unload_slot(locale,slot,state->process->files,error))return 0;
 return 1;
}
