#ifndef SSX3_NATIVE_ALT_FRONTEND_DRAW_H
#define SSX3_NATIVE_ALT_FRONTEND_DRAW_H
struct ssx3_alt_frontend_menu;
struct ssx3_renderer;
struct ssx3_command_banks;
/* 70090 establishes the actual orthographic view and calls these in order. */
int ssx3_alt_frontend_draw_trail(struct ssx3_alt_frontend_menu *,struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_alt_frontend_draw_menu(struct ssx3_alt_frontend_menu *,struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
