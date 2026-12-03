#ifndef SSX3_NATIVE_FRONTEND_RULES_UI_H
#define SSX3_NATIVE_FRONTEND_RULES_UI_H
#include <stdint.h>
struct ssx3_ui_screen;
struct ssx3_frontend_rules;
/* 9AA50: apply the real rule-disable state to the existing authored rows. */
int ssx3_frontend_rules_recolor(struct ssx3_ui_screen *,unsigned row_count,const int8_t disabled[14],int *native_error);
int ssx3_frontend_rules_populate(struct ssx3_ui_screen *,const struct ssx3_frontend_rules *,
 const uint8_t *rows,unsigned row_count,unsigned start,const int8_t disabled[14],int *native_error);
int ssx3_frontend_rules_finish_activation(struct ssx3_ui_screen *,unsigned row_count,int *native_error);
#endif
