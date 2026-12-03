#ifndef SSX3_NATIVE_FE_BRAG_PLAYER_H
#define SSX3_NATIVE_FE_BRAG_PLAYER_H
#include <stdint.h>
struct ssx3_ui_menu;
struct ssx3_ui_selector;
struct ssx3_ui_object;
/* 9A030: genuine borrows from one screen; screen owner outlives the player. */
struct ssx3_fe_brag_player {
 struct ssx3_ui_menu *menu;
 struct ssx3_ui_object *info;
 struct ssx3_ui_selector *selectors[8];
 uint8_t ready;
 uint32_t row_mask;
};
void ssx3_fe_brag_player_set_ready(struct ssx3_fe_brag_player *,uint8_t);
int ssx3_fe_brag_player_find(const struct ssx3_fe_brag_player *,const struct ssx3_ui_object *);
void ssx3_fe_brag_player_refresh(struct ssx3_fe_brag_player *);
#endif
