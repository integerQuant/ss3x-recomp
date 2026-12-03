#ifndef SSX3_NATIVE_FE_PEAK_H
#define SSX3_NATIVE_FE_PEAK_H
#include <stdint.h>
struct ssx3_fe_peak;struct ssx3_native_first_state;struct ssx3_ui_context;
int ssx3_fe_peak_construct(struct ssx3_fe_peak **,struct ssx3_native_first_state *,uint8_t player,unsigned peak,int *);
struct ssx3_ui_context *ssx3_fe_peak_ui(struct ssx3_fe_peak *);
int ssx3_fe_peak_close(struct ssx3_fe_peak **,int *);
#endif
