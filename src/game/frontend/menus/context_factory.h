#ifndef SSX3_NATIVE_FE_CONTEXT_FACTORY_H
#define SSX3_NATIVE_FE_CONTEXT_FACTORY_H
#include <stdint.h>
struct ssx3_native_first_state;
struct ssx3_ui_context;
int ssx3_fe_delegate_return_from_lodge(struct ssx3_native_first_state *,unsigned *,int *);
int ssx3_fe_delegate_start_game(struct ssx3_native_first_state *,int *native_error);
/* Actual FE delegate7EC40/+0C and7FB00/+10. The real frontend allocation
 * owner retains partial contexts; out borrows the actual object until the
 * caller transfers list ownership through original registration. No context
 * is registered here. A supported original decline returns success/NULL. */
int ssx3_fe_delegate_create_next(struct ssx3_native_first_state *,struct ssx3_ui_context *,uint32_t,struct ssx3_ui_context **out,int *native_error);
int ssx3_fe_delegate_create_back(struct ssx3_native_first_state *,struct ssx3_ui_context *,uint32_t,struct ssx3_ui_context **out,int *native_error);
#endif
