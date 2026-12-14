#ifndef SSX3_NATIVE_AVALANCHE_SNAPSHOT_H
#define SSX3_NATIVE_AVALANCHE_SNAPSHOT_H
#include <stdint.h>
#include "audio/process/sound_cancel_outcome.h"
#include <stddef.h>
struct ssx3_avalanche_owner;
struct ssx3_danger_manager;
struct ssx3_native_gameplay_state;
struct ssx3_render_world;
struct ssx3_native_sound_context;
/* 138AF0 serializes 16 keys followed by 16 IEEE-754 elapsed cells. */
struct ssx3_avalanche_snapshot { unsigned char bytes[128]; };
struct ssx3_avalanche_restore {
 struct ssx3_avalanche_snapshot image;
 struct ssx3_avalanche_owner *owner;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_render_world *render;
 struct ssx3_native_sound_context *sound;
 struct ssx3_danger_manager *danger;
 size_t cursor,donation_cursor;int error;unsigned phase,loans,cancelling,pending_io;struct ssx3_sound_cancel_outcome cancel;
};
int ssx3_avalanche_snapshot_write(const struct ssx3_avalanche_owner *,struct ssx3_avalanche_snapshot *);
int ssx3_avalanche_restore_begin(struct ssx3_avalanche_restore *,struct ssx3_avalanche_owner *,
 struct ssx3_native_gameplay_state *,struct ssx3_render_world *,struct ssx3_native_sound_context *,
 const struct ssx3_avalanche_snapshot *);
int ssx3_avalanche_restore_continue(struct ssx3_avalanche_restore *,int *done);
int ssx3_avalanche_restore_cancel(struct ssx3_avalanche_restore *,int *done);
int ssx3_avalanche_restore_cancel_continue(struct ssx3_avalanche_restore *,struct ssx3_sound_cancel_outcome *);
#endif
