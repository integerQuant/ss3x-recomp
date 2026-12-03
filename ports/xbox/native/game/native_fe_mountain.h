#ifndef SSX3_NATIVE_FE_MOUNTAIN_H
#define SSX3_NATIVE_FE_MOUNTAIN_H
#include <stdint.h>
struct ssx3_fe_mountain;struct ssx3_native_first_state;struct ssx3_ui_context;
int ssx3_fe_mountain_construct(struct ssx3_fe_mountain **,struct ssx3_native_first_state *,uint8_t player,int *);
int ssx3_fe_mountain_ready(const struct ssx3_fe_mountain *);
struct ssx3_ui_context *ssx3_fe_mountain_ui(struct ssx3_fe_mountain *);
int ssx3_fe_mountain_close(struct ssx3_fe_mountain **,int *);
/* Same96D90 dismissal used before ordinary screen dispatch. */
int ssx3_fe_mountain_pass_dismiss(struct ssx3_fe_mountain *,int *);
#endif
