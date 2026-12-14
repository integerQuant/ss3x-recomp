#ifndef SSX3_NATIVE_FE_RIDER_UBER_H
#define SSX3_NATIVE_FE_RIDER_UBER_H
#include <stdint.h>
struct ssx3_fe_rider_uber;
struct ssx3_native_first_state;
struct ssx3_ui_context;
int ssx3_fe_rider_uber_construct(struct ssx3_fe_rider_uber **,struct ssx3_native_first_state *,uint8_t,int *);
int ssx3_fe_rider_uber_close(struct ssx3_fe_rider_uber **,int *);
struct ssx3_ui_context *ssx3_fe_rider_uber_ui(struct ssx3_fe_rider_uber *);
#endif
