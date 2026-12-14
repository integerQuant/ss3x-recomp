#ifndef SSX3_NATIVE_FE_TROPHY_H
#define SSX3_NATIVE_FE_TROPHY_H
#include <stdint.h>
struct ssx3_fe_trophy;struct ssx3_native_first_state;struct ssx3_ui_context;
int ssx3_fe_trophy_construct(struct ssx3_fe_trophy **,struct ssx3_native_first_state *,uint8_t player,unsigned peak,unsigned kind,int *);
int ssx3_fe_trophy_ready(const struct ssx3_fe_trophy *);
struct ssx3_ui_context *ssx3_fe_trophy_ui(struct ssx3_fe_trophy *);
int ssx3_fe_trophy_close(struct ssx3_fe_trophy **,int *);
#endif
