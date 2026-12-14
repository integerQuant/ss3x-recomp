#ifndef SSX3_NATIVE_CROWD2D_ANIMATION_H
#define SSX3_NATIVE_CROWD2D_ANIMATION_H
#include "frontend/ui_file.h"
#include <stdint.h>
struct ssx3_renderer;
struct ssx3_native_file_channel;
/* 140130/140210: owns the actual archive and the sixteen renderer images.
 * Open may fail after publishing a selector; close retains authority over each
 * such selector and may be retried after a real renderer failure. */
struct ssx3_crowd2d_animation {
 struct ssx3_renderer *renderer;
 struct ssx3_native_file_channel *files;
 struct ssx3_ui_file archive;
 int32_t texture[16];
 int32_t frame,previous_tick,interval;
 unsigned initialized,opened;
};
int ssx3_crowd2d_animation_open(struct ssx3_crowd2d_animation *,struct ssx3_renderer *,struct ssx3_native_file_channel *,int priority,int32_t tick);
int ssx3_crowd2d_animation_tick(struct ssx3_crowd2d_animation *,int32_t tick);
int ssx3_crowd2d_animation_texture(const struct ssx3_crowd2d_animation *,int32_t *);
int ssx3_crowd2d_animation_close(struct ssx3_crowd2d_animation *,int priority);
#endif
