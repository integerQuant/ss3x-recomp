#ifndef SSX3_NATIVE_FE_LODGE_ATTRIBUTES_H
#define SSX3_NATIVE_FE_LODGE_ATTRIBUTES_H
struct ssx3_fe_lodge_attributes;struct ssx3_native_first_state;struct ssx3_ui_context;
int ssx3_fe_lodge_attributes_construct(struct ssx3_fe_lodge_attributes **,struct ssx3_native_first_state *,int *);
struct ssx3_ui_context *ssx3_fe_lodge_attributes_ui(struct ssx3_fe_lodge_attributes *);
int ssx3_fe_lodge_attributes_close(struct ssx3_fe_lodge_attributes **,int *);
/* The same B5A00 operation used after admitted controller input. */
int ssx3_fe_lodge_attributes_adjust(struct ssx3_fe_lodge_attributes *,int direction,int *accepted,int *);
#endif
