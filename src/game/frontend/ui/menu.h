#ifndef SSX3_NATIVE_UI_MENU_H
#define SSX3_NATIVE_UI_MENU_H
#include "frontend/ui/group.h"
struct ssx3_ui_screen;
struct ssx3_ui_scrollbar;
/* 1A9AC0: menu owns the same real child list as a UI group, plus the
 * live selection/window state and context-owned notification target. */
struct ssx3_ui_menu {
 struct ssx3_ui_group group;
 unsigned char menu_flags,navigation[4];
 unsigned char selected_index,selection_limit,item_count,window_start;
 struct ssx3_ui_scrollbar *scrollbar;
 struct ssx3_ui_object *selected;
 unsigned char pending_selection;
};
void ssx3_ui_menu_construct(struct ssx3_ui_menu *,struct ssx3_ui_screen *,const float initial[3]);
void ssx3_ui_menu_set_navigation(struct ssx3_ui_menu *,int alternate);
void ssx3_ui_menu_bind_node(struct ssx3_ui_menu *);
void ssx3_ui_menu_load(struct ssx3_ui_menu *,const struct ssx3_ui_node_definition *);
int ssx3_ui_menu_step_selection(struct ssx3_ui_menu *,int forward,unsigned char *result,int *native_error);
int ssx3_ui_menu_find_available(struct ssx3_ui_menu *,unsigned char start,unsigned char *result,int *native_error);
int ssx3_ui_menu_change_selection(struct ssx3_ui_menu *,struct ssx3_ui_object *,int secondary,int *native_error);
int ssx3_ui_menu_apply_step(struct ssx3_ui_menu *,unsigned char previous,int *changed,int *native_error);
int ssx3_ui_menu_select_index(struct ssx3_ui_menu *,unsigned char index,int *native_error);
int ssx3_ui_menu_action(struct ssx3_ui_menu *,unsigned operation,int *native_error);
/* Continue the original query/authored-action/audio sequence after a caller
 * has delivered the selected notification with an explicit typed argument. */
int ssx3_ui_menu_finish_action(struct ssx3_ui_menu *,struct ssx3_ui_object *selected,unsigned operation,int *native_error);
int ssx3_ui_menu_set_active(struct ssx3_ui_menu *,int active,int *native_error);
void ssx3_ui_menu_draw(struct ssx3_ui_menu *,struct ssx3_renderer *,struct ssx3_command_banks *,float,float);
#endif
