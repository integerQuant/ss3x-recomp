#ifndef SSX3_NATIVE_FE_HELP_H
#define SSX3_NATIVE_FE_HELP_H
struct ssx3_fe_help;
struct ssx3_native_first_state;
struct ssx3_ui_context;
/* 8EC10. The caller retains its slot until actual UI retirement. */
int ssx3_fe_help_construct(struct ssx3_fe_help **,struct ssx3_native_first_state *,int reset_preference,int *native_error);
struct ssx3_ui_context *ssx3_fe_help_context(struct ssx3_fe_help *);
int ssx3_fe_help_close(struct ssx3_fe_help **,int *native_error);
#endif
