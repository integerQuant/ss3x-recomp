#ifndef SSX3_NATIVE_FE_LODGE_H
#define SSX3_NATIVE_FE_LODGE_H
struct ssx3_fe_lodge;struct ssx3_native_first_state;struct ssx3_ui_context;
int ssx3_fe_lodge_construct(struct ssx3_fe_lodge **,struct ssx3_native_first_state *,int *);
struct ssx3_ui_context *ssx3_fe_lodge_ui(struct ssx3_fe_lodge *);
int ssx3_fe_lodge_close(struct ssx3_fe_lodge **,int *);
#endif
