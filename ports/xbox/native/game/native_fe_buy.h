#ifndef SSX3_NATIVE_FE_BUY_H
#define SSX3_NATIVE_FE_BUY_H
#include <stdint.h>
struct ssx3_fe_buy;
struct ssx3_native_first_state;
struct ssx3_ui_context;
/* 7CA30/7CA80/7CFF0: the child retains its native parent and an owned
 * copy of the supplied song/trick name until actual modal retirement. */
struct ssx3_fe_buy_content { const char *name; const char *item_key,*question_key; int32_t cost,credit; unsigned remaining; };
int ssx3_fe_buy_open(struct ssx3_fe_buy **,struct ssx3_native_first_state *,struct ssx3_ui_context *,uint8_t player,const struct ssx3_fe_buy_content *,int *error);
int ssx3_fe_buy_close(struct ssx3_fe_buy **,int *error);
struct ssx3_ui_context *ssx3_fe_buy_ui(struct ssx3_fe_buy *);
int ssx3_fe_buy_accepted(const struct ssx3_fe_buy *);
#endif
