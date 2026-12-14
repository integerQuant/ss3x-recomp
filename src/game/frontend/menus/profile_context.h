#ifndef SSX3_NATIVE_FE_PROFILE_CONTEXT_H
#define SSX3_NATIVE_FE_PROFILE_CONTEXT_H
#include <stdint.h>
struct ssx3_fe_profile_context;
struct ssx3_native_first_state;
struct ssx3_ui_context;
/*927F0 receives the signed command high byte and full original command.
 * Its low byte is the actual controller mask. */
int ssx3_fe_profile_context_construct_mode(struct ssx3_fe_profile_context **,struct ssx3_native_first_state *,int32_t mode,uint32_t command,int *);
/* Character-selection's actual mode2 caller. */
int ssx3_fe_profile_context_construct(struct ssx3_fe_profile_context **,struct ssx3_native_first_state *,uint8_t,int *);
struct ssx3_ui_context *ssx3_fe_profile_context_ui(struct ssx3_fe_profile_context *);
int ssx3_fe_profile_context_close(struct ssx3_fe_profile_context **,int *);
/* B47D0's real saved continuation for a Lodge save-before action. */
int ssx3_fe_profile_context_set_continuation(struct ssx3_fe_profile_context *,unsigned,int *);
#endif
