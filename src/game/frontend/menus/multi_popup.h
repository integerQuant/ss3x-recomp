#ifndef SSX3_NATIVE_FE_MULTI_POPUP_H
#define SSX3_NATIVE_FE_MULTI_POPUP_H
#include "frontend/ui/first_state_context.h"
struct ssx3_native_first_state;
struct ssx3_fe_multi_popup {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation_owner;
 struct ssx3_native_first_state *frontend;
 struct ssx3_fe_multi_popup **owner_slot;
 struct ssx3_ui_screen *screen;
 unsigned activation_phase;
 int activation_error;
 int8_t selected;
};
int ssx3_fe_multi_popup_open(struct ssx3_fe_multi_popup **,struct ssx3_native_first_state *,struct ssx3_ui_context *,uint8_t controller_mask,int *);
struct ssx3_ui_context *ssx3_fe_multi_popup_context(struct ssx3_fe_multi_popup *);
int ssx3_fe_multi_popup_selected(const struct ssx3_fe_multi_popup *);
int ssx3_fe_multi_popup_close(struct ssx3_fe_multi_popup **,int *);
#endif
