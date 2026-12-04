#ifndef SSX3_NATIVE_GAMEPLAY_MESSAGE_CENTER_H
#define SSX3_NATIVE_GAMEPLAY_MESSAGE_CENTER_H
#include <stdint.h>
struct ssx3_native_gameplay_state;struct ssx3_ui_context;
int ssx3_gameplay_message_center_is_context(const struct ssx3_ui_context *);
int ssx3_gameplay_message_center_retire(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_message_center_family_count(struct ssx3_native_gameplay_state *,uint32_t,int,int32_t *);
int ssx3_gameplay_message_center_family_item(struct ssx3_native_gameplay_state *,uint32_t,int32_t,int,int32_t *);
int ssx3_gameplay_message_center_user_count(struct ssx3_native_gameplay_state *,uint8_t *);
int ssx3_gameplay_pda_open(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_pda_close(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_message_center_maintenance(struct ssx3_native_gameplay_state *,uint32_t);
int ssx3_gameplay_message_center_open(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_message_center_tick(struct ssx3_native_gameplay_state *,int *);
int ssx3_gameplay_message_center_abort(struct ssx3_native_gameplay_state *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_message_center_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
#endif
