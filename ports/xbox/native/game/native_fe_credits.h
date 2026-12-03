#ifndef SSX3_NATIVE_FE_CREDITS_H
#define SSX3_NATIVE_FE_CREDITS_H
struct ssx3_fe_credits;
struct ssx3_native_first_state;
struct ssx3_ui_context;
int ssx3_fe_credits_construct(struct ssx3_fe_credits **,struct ssx3_native_first_state *,int *);
int ssx3_fe_credits_close(struct ssx3_fe_credits **,int *);
struct ssx3_ui_context *ssx3_fe_credits_ui(struct ssx3_fe_credits *);
/* Shared actual 8BCB0 speed operation; no input sample is synthesized. */
void ssx3_fe_credits_adjust_speed(struct ssx3_fe_credits *,int direction);
#endif
