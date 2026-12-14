#ifndef SSX3_NATIVE_ALT_FRONTEND_MENU_H
#define SSX3_NATIVE_ALT_FRONTEND_MENU_H
#include "frontend/alt_frontend_assets.h"
#include "frontend/alt_frontend_catalog.h"
#include "frontend/alt_frontend_motion.h"
struct ssx3_native_first_state_process;
struct ssx3_native_startup_state_context;
/* Private owner for 6FF50/70450 and its actual process borrows. */
struct ssx3_alt_frontend_menu {
 struct ssx3_native_first_state_process *process;
 struct ssx3_native_startup_state_context *startup;
 struct ssx3_alt_frontend_assets assets;
 struct ssx3_alt_frontend_catalog_file catalog_file;
 struct ssx3_alt_frontend_catalog catalog;
 struct ssx3_native_alt_frontend_motion motion;
 int32_t selected_row,selected_setting,category_by_session[3],character,control_map,playlist,background;
 uint32_t shared_word; /* Authored DebugMenu +8824 cache. */
 uint32_t *service_word; /* Process-owned backing, bound once. */
 unsigned phase,source_phase;
 int error;
};
/* These are private construction/retirement operations, not a published
 * loading state until input, draw, and actual caller transfers are joined. */
int ssx3_alt_frontend_menu_construct(struct ssx3_alt_frontend_menu *,struct ssx3_native_first_state_process *,struct ssx3_native_startup_state_context *);
int ssx3_alt_frontend_menu_input(struct ssx3_alt_frontend_menu *);
int ssx3_alt_frontend_menu_close(struct ssx3_alt_frontend_menu *);
#endif
