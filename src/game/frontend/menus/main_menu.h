#ifndef SSX3_NATIVE_FE_MAIN_MENU_H
#define SSX3_NATIVE_FE_MAIN_MENU_H
#include "frontend/ui/first_state_context.h"
struct ssx3_native_first_state;
/* Private cFEStateMainMenu owner. Its full event/transition operations must
 * be connected before this constructor is admitted to the actual factory. */
struct ssx3_fe_main_menu {
 struct ssx3_fe_ui_context context;
 struct ssx3_ui_context_owner allocation_owner;
 struct ssx3_native_first_state *frontend;
 struct ssx3_ui_screen *screen;
 struct ssx3_ui_object *pending_choice;
 struct ssx3_ui_object *video_settings_row;
 struct ssx3_ui_object *video_settings_description;
 struct ssx3_ui_context *video_settings_context;
 struct ssx3_fe_multi_popup *mode_popup;
 int32_t selecting_controller;
 uint8_t accepted,secret_count,connected_count;
 unsigned activate_phase,desktop_armed;
 int activate_error;
};
/* Complete typed vtable; constructor admission remains off until the caller
 * graph is accepted. Merely obtaining this table never installs it. */
const struct ssx3_ui_context_ops *ssx3_fe_main_menu_operations(void);
int ssx3_fe_main_menu_construct(struct ssx3_fe_main_menu **,struct ssx3_native_first_state *,int *native_error);
int ssx3_fe_main_menu_activate(struct ssx3_fe_main_menu *,int *native_error);
int ssx3_fe_main_menu_refresh_controllers(struct ssx3_fe_main_menu *,int *native_error);
int ssx3_fe_main_menu_configure_node(struct ssx3_ui_context *,struct ssx3_ui_object *,int *native_error);
int ssx3_fe_main_menu_notify(struct ssx3_ui_context *,struct ssx3_ui_object *,uint32_t,int *native_error);
int ssx3_fe_main_menu_parent_notify(struct ssx3_ui_context *,struct ssx3_ui_context *,uint32_t,int *native_error);
int ssx3_fe_main_menu_close(struct ssx3_fe_main_menu **,int *native_error);
#endif
