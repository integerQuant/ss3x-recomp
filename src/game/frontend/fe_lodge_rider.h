#ifndef SSX3_NATIVE_FE_LODGE_RIDER_H
#define SSX3_NATIVE_FE_LODGE_RIDER_H
struct ssx3_fe_lodge_rider;struct ssx3_native_first_state;struct ssx3_ui_context;
int ssx3_fe_lodge_rider_construct(struct ssx3_fe_lodge_rider **,struct ssx3_native_first_state *,int *);
struct ssx3_ui_context *ssx3_fe_lodge_rider_ui(struct ssx3_fe_lodge_rider *);
int ssx3_fe_lodge_rider_close(struct ssx3_fe_lodge_rider **,int *);
#endif
