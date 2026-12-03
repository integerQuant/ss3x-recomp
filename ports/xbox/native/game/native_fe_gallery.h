#ifndef SSX3_NATIVE_FE_GALLERY_H
#define SSX3_NATIVE_FE_GALLERY_H
#include <stdint.h>
struct ssx3_fe_gallery;struct ssx3_fe_reward_preview;struct ssx3_native_first_state;struct ssx3_ui_context;
int ssx3_fe_gallery_construct(struct ssx3_fe_gallery **,struct ssx3_native_first_state *,uint8_t player,unsigned kind,int purchase,int *);
struct ssx3_ui_context *ssx3_fe_gallery_ui(struct ssx3_fe_gallery *);
int ssx3_fe_gallery_ready(const struct ssx3_fe_gallery *);
struct ssx3_fe_reward_preview *ssx3_fe_gallery_preview(struct ssx3_fe_gallery *);
/* Typed operations shared with the actual input caller; no input state is synthesized. */
int ssx3_fe_gallery_choose_current(struct ssx3_fe_gallery *,int *);
int ssx3_fe_gallery_back(struct ssx3_fe_gallery *,int *);
int ssx3_fe_gallery_close(struct ssx3_fe_gallery **,int *);
#endif
