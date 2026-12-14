#include "frontend/ui_preferences.h"
#include <stdlib.h>
#include <errno.h>
void ssx3_ui_preferences_close(struct ssx3_ui_preferences *p)
{free(p->values);p->values=NULL;p->count=0;}
int ssx3_ui_preferences_open(struct ssx3_ui_preferences *p,int *error)
{
 if(!p||!error)return 0;
 ssx3_ui_preferences_close(p);p->count=86;
 p->values=calloc(p->count,1);if(!p->values){*error=ENOMEM;return 0;}
 return 1;
}
int ssx3_ui_preferences_bind(struct ssx3_ui_preferences *p,int8_t index,uint8_t **slot)
{if(!p||!p->values||!slot||index<0||(size_t)index>=p->count)return 0;*slot=&p->values[(unsigned)index];return 1;}
