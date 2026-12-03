#ifndef SSX3_NATIVE_AUTOLOAD_POPUP_H
#define SSX3_NATIVE_AUTOLOAD_POPUP_H
#include <stdint.h>
/* Original popup labels are empty, borrowed UTF-16, borrowed byte strings,
 * or locale keys. Borrowed text survives subsequent layout refreshes. */
struct ssx3_autoload_popup_label {
 unsigned kind;
 union {const uint16_t *wide;const char *narrow;uint32_t locale_key;} value;
};
struct ssx3_autoload_popup_choice_detail {
 struct ssx3_autoload_popup_label label;
 int32_t selected;
};
struct ssx3_autoload_popup_layout {
 struct ssx3_autoload_popup_label body,title,caption,initial,choices[5],footer;
 struct ssx3_autoload_popup_choice_detail details[5];
 int32_t choice_count,selected,depth_shift,context_value;
 float width,offset[3];
 uint32_t input_limit,background_style;
 uint8_t allow_cancel,notify_parent,right_align_choices,right_align_text;
};
struct ssx3_native_first_state;
struct ssx3_native_gameplay_state;
struct ssx3_autoload_popup;
struct ssx3_autoload_keyboard;
struct ssx3_ui_context;
/* Private concrete popup owner. Publication is deferred until its input and
 * layout operations are connected. */
int ssx3_autoload_popup_construct(struct ssx3_autoload_popup **,struct ssx3_native_first_state *,struct ssx3_ui_context *parent,int *native_error);
int ssx3_autoload_popup_construct_gameplay(struct ssx3_autoload_popup **,struct ssx3_native_gameplay_state *,struct ssx3_ui_context *,int *);
int ssx3_autoload_popup_open_screen(struct ssx3_autoload_popup *,int *native_error);
int ssx3_autoload_popup_bind_nodes(struct ssx3_autoload_popup *,int *native_error);
/* Labels and detail values remain borrowed through every refresh and until
 * actual popup retirement. Failed operations retain committed graph effects. */
int ssx3_autoload_popup_prepare_layout(struct ssx3_autoload_popup *,const struct ssx3_autoload_popup_layout *,int *native_error);
int ssx3_autoload_popup_refresh_layout(struct ssx3_autoload_popup *,const struct ssx3_autoload_popup_layout *,int *native_error);
int ssx3_autoload_popup_set_layout(struct ssx3_autoload_popup *,const struct ssx3_autoload_popup_layout *,int *native_error);
/* Publishes the configured allocation to the real UI primary list. The
 * persistent owner slot stays live until the UI actor destroys it. */
int ssx3_autoload_popup_register(struct ssx3_autoload_popup *,int *native_error);
/* 7DFB0 publishes the source context +18 only when layout is applied. */
int ssx3_autoload_popup_context_value(const struct ssx3_autoload_popup *,int32_t *value);
int ssx3_autoload_popup_abort_gameplay(struct ssx3_autoload_popup **,int *);
int ssx3_autoload_popup_close(struct ssx3_autoload_popup **,int *native_error);
/* Shared 74050 child owner, retained by its actual parent until registration
 * or retirement. Text is borrowed only until the next edit/retirement. */
int ssx3_ui_keyboard_construct_gameplay(struct ssx3_autoload_keyboard **,struct ssx3_native_gameplay_state *,struct ssx3_ui_context *,int *);
int ssx3_ui_keyboard_construct(struct ssx3_autoload_keyboard **,struct ssx3_native_first_state *,struct ssx3_ui_context *,int *native_error);
int ssx3_ui_keyboard_set_text(struct ssx3_autoload_keyboard *,const char *,int *native_error);
int ssx3_ui_keyboard_set_caption_wide(struct ssx3_autoload_keyboard *,const uint16_t *,int *native_error);
int ssx3_ui_keyboard_set_caption(struct ssx3_autoload_keyboard *,const char *,int *native_error);
int ssx3_ui_keyboard_enable_key(struct ssx3_autoload_keyboard *,unsigned,int,unsigned);
int ssx3_ui_keyboard_register(struct ssx3_autoload_keyboard *,int *native_error);
/* Actual75020 selected-key operation shared by the admitted controller caller. */
int ssx3_ui_keyboard_select_current(struct ssx3_autoload_keyboard *,int supplied,int *native_error);
const char *ssx3_ui_keyboard_text(const struct ssx3_autoload_keyboard *);
int ssx3_ui_keyboard_configure_rider_name(struct ssx3_autoload_keyboard *,int *native_error);
int ssx3_ui_keyboard_configure_profile_name(struct ssx3_autoload_keyboard *,uint8_t,int *native_error);
int ssx3_ui_keyboard_confirmed(const struct ssx3_autoload_keyboard *);
struct ssx3_ui_context *ssx3_ui_keyboard_context(struct ssx3_autoload_keyboard *);
int ssx3_ui_keyboard_close(struct ssx3_autoload_keyboard **,int *native_error);
#endif
