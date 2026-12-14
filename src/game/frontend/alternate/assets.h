#ifndef SSX3_NATIVE_ALT_FRONTEND_ASSETS_H
#define SSX3_NATIVE_ALT_FRONTEND_ASSETS_H
#include "frontend/ui/fonts.h"
#include "frontend/ui/textures.h"
struct ssx3_native_first_state_process;
/* 71010/6EA00 real debug font, standalone images and BackTID pages. */
struct ssx3_alt_frontend_assets {
 struct ssx3_native_first_state_process *process;
 struct ssx3_ui_fonts fonts;
 struct ssx3_ui_file file;
 struct ssx3_ui_textures backgrounds;
 struct ssx3_texture_load_outcome outcome;
 int32_t dot,menu;
 unsigned started,phase,close_phase;
 int first_error;
};
int ssx3_alt_frontend_assets_load(struct ssx3_alt_frontend_assets *,struct ssx3_native_first_state_process *);
int ssx3_alt_frontend_assets_backgrounds(struct ssx3_alt_frontend_assets *);
int ssx3_alt_frontend_assets_close(struct ssx3_alt_frontend_assets *);
#endif
