#ifndef SSX3_NATIVE_FE_UI_DELEGATE_H
#define SSX3_NATIVE_FE_UI_DELEGATE_H
#include "frontend/ui/first_state_context.h"
/* The FE input owner owns this delegate and its real transition context.
 * Screens stay owned by the UI engine and are removed by their real owner. */
struct ssx3_fe_transition_context {
 struct ssx3_ui_context base;
 struct ssx3_ui_screen *transition,*whitefade;
};
struct ssx3_fe_ui_delegate {
 struct ssx3_ui_engine_delegate base;
 struct ssx3_fe_transition_context *transition_context;
 /* 7E450 writes masks and7E460 reads them directly, including the inactive
  * player in single-player. Original7EB90 leaves the allocation bytes
  * unspecified. Native construction establishes inactive0 for those bytes
  * before any read; this defines original-uninitialized data, not a controller
  * assignment. Real player confirmation replaces the mask. */
 uint8_t player_controller_masks[4];
 /* Actual+C identity; constructor7EB90 does not initialize this original
  * cell. Only an authenticated native writer admits its later consumer. */
 int32_t return_context_identity;
 unsigned return_context_identity_set;
};
struct ssx3_native_game_audio;
/* 9C5B0(0,0): the caller owns phase across native failure so committed
 * screen and sound effects are not replayed. */
int ssx3_fe_transition_show(struct ssx3_fe_transition_context *,struct ssx3_native_game_audio *,unsigned *phase,int *native_error);
/* 9C5B0(1,0): show the real whitefade screen and enqueue its first action. */
int ssx3_fe_transition_show_whitefade(struct ssx3_fe_transition_context *,unsigned *phase,int *native_error);
void ssx3_fe_transition_context_construct(struct ssx3_fe_transition_context *,struct ssx3_ui_engine *);
/* 9C500 opens transition before whitefade. Each screen remains owned by
 * UIEngine, including any partial screen on a real native failure. */
enum ssx3_ui_engine_status ssx3_fe_transition_open_screens(struct ssx3_fe_transition_context *,
 const float initial[3]);
/* 7EB90 invokes 9C500 directly, then 1AAA30 invokes it again before
 * registering the transition context. The caller publishes the delegate
 * into UIEngine only after this operation returns. */
enum ssx3_ui_engine_status ssx3_fe_ui_delegate_start(struct ssx3_fe_ui_delegate *,struct ssx3_ui_engine *,
 struct ssx3_ui_context_owner *,struct ssx3_fe_transition_context **,const float initial[3]);
/* 80B00 publishes this owned input delegate at UIEngine +0 after 7EB90. */
void ssx3_fe_ui_delegate_publish(struct ssx3_fe_ui_delegate *,struct ssx3_ui_engine *);
int ssx3_fe_ui_delegate_assign_controller(struct ssx3_fe_ui_delegate *,unsigned player,uint8_t mask,int *native_error);
int ssx3_fe_ui_delegate_player_controller(const struct ssx3_fe_ui_delegate *,unsigned player,uint8_t *mask,int *native_error);
void ssx3_fe_ui_delegate_construct(struct ssx3_fe_ui_delegate *,struct ssx3_fe_transition_context *);
#endif
