#ifndef SSX3_NATIVE_FE_BRAGGING_H
#define SSX3_NATIVE_FE_BRAGGING_H
struct ssx3_fe_bragging;
struct ssx3_native_first_state;
struct ssx3_ui_context;
int ssx3_fe_bragging_construct(struct ssx3_fe_bragging **,struct ssx3_native_first_state *,int *native_error);
struct ssx3_ui_context *ssx3_fe_bragging_context(struct ssx3_fe_bragging *);
int ssx3_fe_bragging_close(struct ssx3_fe_bragging **,int *native_error);
#endif
