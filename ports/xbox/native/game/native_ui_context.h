#ifndef SSX3_NATIVE_UI_CONTEXT_H
#define SSX3_NATIVE_UI_CONTEXT_H
#include <stdint.h>
#include <stddef.h>
struct ssx3_ui_screen;
struct ssx3_ui_engine;
struct ssx3_ui_context;
struct ssx3_ui_context_owner {
 int (*destroy_fe)(struct ssx3_ui_context_owner *,struct ssx3_ui_context *);
 int (*destroy_transition)(struct ssx3_ui_context_owner *,struct ssx3_ui_context *);
 int (*destroy_title)(struct ssx3_ui_context_owner *,struct ssx3_ui_context *);
};
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_native_ui_input;
struct ssx3_ui_object;
/* Real native game-context callback corresponding to 1A9990's first call.
 * Its implementation belongs to the concrete FE context owner. */
struct ssx3_ui_menu;
struct ssx3_ui_context_ops {
 int (*pause_allowed)(struct ssx3_ui_context *,int *,int *);
 int (*activate)(struct ssx3_ui_context *,int *native_error);
 int (*transition)(struct ssx3_ui_context *,int requested,int *complete,int *native_error);
 int (*apply_activation)(struct ssx3_ui_context *,int active,int *native_error);
 int (*poll_deactivation)(struct ssx3_ui_context *,int *complete,int *native_error);
 /* Source virtual +28, +10 and +40 at context retirement. */
 void (*deactivate)(struct ssx3_ui_context *,int);
 int (*deactivate_operation)(struct ssx3_ui_context *,int,int *complete,int *native_error);
 int (*close_screens)(struct ssx3_ui_context *,int *native_error);
 int (*parent_notify)(struct ssx3_ui_context *,struct ssx3_ui_context *,uint32_t,int *native_error);
 /* A real native service may retain a modal's retirement notification until
  * its admitted resource operation completes. Pending preserves both owners;
  * native errors remain failures. Used only at event22 retirement. */
 int (*parent_notify_operation)(struct ssx3_ui_context *,struct ssx3_ui_context *,
  uint32_t,int *complete,int *native_error);
 int (*update_input)(struct ssx3_native_ui_input *,struct ssx3_ui_context *);
 int (*defer_menu_action)(struct ssx3_ui_context *,struct ssx3_ui_menu *,struct ssx3_ui_object *,unsigned,int *);
 int (*resume_menu_action)(struct ssx3_ui_context *,int *,int *);
 int (*handle_command)(struct ssx3_ui_context *,struct ssx3_ui_screen *,uint32_t);
 void (*draw)(struct ssx3_ui_context *,struct ssx3_renderer *,struct ssx3_command_banks *);
 int (*menu_query)(struct ssx3_ui_context *,struct ssx3_ui_object *,uint32_t,uint32_t,uint32_t *,int *);
 int (*menu_notify)(struct ssx3_ui_context *,struct ssx3_ui_object *,uint32_t,int *);
 /* Pair control virtual +50 has two original arguments, unlike the
  * extended menu query. Native errors are separate from returned flags. */
 int (*pair_query)(struct ssx3_ui_context *,struct ssx3_ui_object *,uint32_t,uint32_t *,int *);
 /* Selector virtual +54 is independent of the pair +50 query. */
 int (*selector_query)(struct ssx3_ui_context *,struct ssx3_ui_object *,uint32_t,uint32_t *,int *);
 /* 1AA5F0: concrete +44 callback after the entire screen graph exists. */
 int (*configure_node)(struct ssx3_ui_context *,struct ssx3_ui_object *,int *native_error);
 /* Source +1C: called on the admitted controller before screen input.
  * NULL is the inherited 76CB0 false-return leaf. */
 int (*pre_screen_input)(struct ssx3_native_ui_input *,struct ssx3_ui_context *,int *consumed,int *native_error);
 /* 1A82F9: invoked once after the admitted controller screen dispatch. */
 int (*post_screen_input)(struct ssx3_native_ui_input *,struct ssx3_ui_context *,int *native_error);
 /* Source virtual+5C takes two integers. Concrete contexts install their
  * actual event method; a missing method cannot stand in for HUD delivery. */
 int (*context_event)(struct ssx3_ui_context *,uint32_t,uint32_t,int32_t *game_result,int *native_error);
 int (*context_text_event)(struct ssx3_ui_context *,uint32_t,const uint16_t *,size_t,int32_t *,int *);
 int (*activate_operation)(struct ssx3_ui_context *,int *complete,int *native_error);
};
/* The actual game UI actor owns this context and keeps it live until its
 * screens are destroyed; callbacks may mutate screen ownership. */
struct ssx3_ui_context {
 struct ssx3_ui_context *next,*previous;
 struct ssx3_ui_context *parent;
 struct ssx3_ui_context_owner *allocation_owner;
 int (*destroy_allocation)(struct ssx3_ui_context_owner *,struct ssx3_ui_context *);
 struct ssx3_ui_screen *first_screen,*last_screen;
 int registered,primary_registered;
 const struct ssx3_ui_context_ops *ops;
 struct ssx3_ui_engine *engine;
 /* Concrete context identity used by the live UI lookup. */
 int32_t identity;
 uint16_t state_flags;
 uint8_t retirement_phase,retirement_deactivate_pending,input_pending,input_controller,activation_pending;
 uint8_t retirement_notify_pending,retirement_parented,retirement_found;
 struct ssx3_ui_context *retirement_next,*retiring_next;
 unsigned retirement_owned,retirement_executing;
 uint8_t current_controller,controller_mask,pause_allowed_49;
 /* Original +44: distinct signed live equipment/profile category. */
 int8_t equipment_category;
};
struct ssx3_ui_engine_delegate;
struct ssx3_ui_engine_delegate_ops {
 /* False reports a real native operation failure to the caller. */
 int (*handle_command)(struct ssx3_ui_engine_delegate *,struct ssx3_ui_screen *,uint32_t);
};
struct ssx3_ui_engine_delegate {const struct ssx3_ui_engine_delegate_ops *ops;};
/* 1A83E0: tick the context's live screens in source list order. A native
 * action error is returned without manufacturing completion. */
int ssx3_ui_context_tick_screens(struct ssx3_ui_context *);
/* 1A8310 for the two FE context types, whose +34 method is 735A0. */
float ssx3_fe_menu_margin(const struct ssx3_renderer *);
int ssx3_fe_menu_row_bounds(struct ssx3_ui_object *,unsigned,const struct ssx3_renderer *,float [4]);
void ssx3_fe_ui_context_draw_screens(struct ssx3_ui_context *,struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_ui_context_text_event(struct ssx3_ui_context *,uint32_t,const uint16_t *,size_t);
struct ssx3_ui_object *ssx3_ui_context_find(const struct ssx3_ui_context *,uint32_t);
#endif
