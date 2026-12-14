#ifndef SSX3_NATIVE_FE_SAVE_LOAD_H
#define SSX3_NATIVE_FE_SAVE_LOAD_H
#include <stdint.h>
struct ssx3_fe_save_load;
struct ssx3_native_first_state;
struct ssx3_ui_context;
struct ssx3_ui_object;
/*90AE0:25saveload owns its actual New Game confirmation and transfers. */
int ssx3_fe_save_load_construct(struct ssx3_fe_save_load **,struct ssx3_native_first_state *,int *);
struct ssx3_ui_context *ssx3_fe_save_load_ui(struct ssx3_fe_save_load *);
/* 90DE0: the admitted controller byte is an explicit native argument. */
int ssx3_fe_save_load_notify(struct ssx3_fe_save_load *,struct ssx3_ui_object *,uint32_t code,uint8_t controller,int *);
int ssx3_fe_save_load_close(struct ssx3_fe_save_load **,int *);
#endif
