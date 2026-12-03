#ifndef SSX3_NATIVE_HUD_MUSIC_DRAW_H
#define SSX3_NATIVE_HUD_MUSIC_DRAW_H
struct ssx3_hud_notice;
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_hud_layout;
int ssx3_hud_music_draw(struct ssx3_hud_notice *,struct ssx3_renderer *,
 struct ssx3_command_banks *,const struct ssx3_hud_layout *,unsigned);
#endif
