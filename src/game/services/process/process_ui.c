#include "services/process/process_ui.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include <errno.h>
#include <stdlib.h>
int ssx3_native_process_fonts_start(struct ssx3_native_first_state_process *p,int *error)
{
 if(!p||!error||!p->renderer||!p->files||!p->file_priority){if(error)*error=EINVAL;return 0;}
 if(p->fonts){*error=EBUSY;return 0;}
 {
  struct ssx3_ui_fonts *fonts=malloc(sizeof *fonts);
  if(!fonts){*error=ENOMEM;return 0;}
  ssx3_ui_fonts_construct(fonts);p->fonts=fonts;
 }
 return ssx3_ui_fonts_load(p->fonts,p->renderer,p->files,p->file_priority,error);
}
int ssx3_native_process_locale_prepare(struct ssx3_native_first_state_process *p,int *error)
{
 if(!p||!error||!p->files||!p->file_priority){if(error)*error=EINVAL;return 0;}
 if(!p->locale){
  struct ssx3_ui_locale *locale=malloc(sizeof *locale);
  if(!locale){*error=ENOMEM;return 0;}
  ssx3_ui_locale_construct(locale);p->locale=locale;
 }
 *error=0;return 1;
}
int ssx3_native_process_locale_start(struct ssx3_native_first_state_process *p,uint8_t language,int *error)
{
 if(!ssx3_native_process_locale_prepare(p,error))return 0;
 return ssx3_ui_locale_process_start(p->locale,language,p->files,p->file_priority,error);
}
int ssx3_native_process_fonts_close(struct ssx3_native_first_state_process *p,int *error)
{
 if(!p||!error)return 0;if(!p->fonts)return 1;
 if(p->process_context&&p->process_context->gameplay&&p->process_context->gameplay->ui){*error=EBUSY;return 0;}
 if(!ssx3_ui_fonts_close(p->fonts,p->renderer,p->files,error))return 0;
 free(p->fonts);p->fonts=NULL;return 1;
}
int ssx3_native_process_locale_close(struct ssx3_native_first_state_process *p,int *error)
{
 if(!p||!error)return 0;if(!p->locale)return 1;
 if(p->process_context&&p->process_context->gameplay&&p->process_context->gameplay->ui){*error=EBUSY;return 0;}
 if(!ssx3_ui_locale_close(p->locale,p->files,error))return 0;
 free(p->locale);p->locale=NULL;return 1;
}
