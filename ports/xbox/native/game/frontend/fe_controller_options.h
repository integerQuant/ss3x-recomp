#ifndef SSX3_NATIVE_FE_CONTROLLER_OPTIONS_H
#define SSX3_NATIVE_FE_CONTROLLER_OPTIONS_H
struct ssx3_fe_controller_options;struct ssx3_native_first_state;struct ssx3_ui_context;
int ssx3_fe_controller_options_construct(struct ssx3_fe_controller_options **,struct ssx3_native_first_state *,int *error);
struct ssx3_ui_context *ssx3_fe_controller_options_ui(struct ssx3_fe_controller_options *);
int ssx3_fe_controller_options_close(struct ssx3_fe_controller_options **,int *error);
#endif
