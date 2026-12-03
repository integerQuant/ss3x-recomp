#ifndef SSX3_NATIVE_PLAYER_TRACK_OWNER_H
#define SSX3_NATIVE_PLAYER_TRACK_OWNER_H
#include "native_player_track_data.h"
#include "native_ui_file.h"
/* Decoded paths retain their real serialized backing until Player borrowers
 * have joined. Lifecycle consumers are not yet selected by the title. */
struct ssx3_player_track_owner {
 struct ssx3_player_track_data data;
 struct ssx3_ui_file source;
 unsigned initialized;
};
int ssx3_player_track_owner_take(struct ssx3_player_track_owner *,unsigned char **,size_t);
int ssx3_player_track_owner_load(struct ssx3_player_track_owner *,struct ssx3_native_file_channel *,const char *,int);
int ssx3_player_track_owner_close(struct ssx3_player_track_owner *,struct ssx3_native_file_channel *);
#endif
