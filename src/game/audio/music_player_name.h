#ifndef SSX3_NATIVE_MUSIC_PLAYER_NAME_H
#define SSX3_NATIVE_MUSIC_PLAYER_NAME_H
#include <stdint.h>
#include <stddef.h>
/* 18981B–18991F: the actual 11-character lower-stream label. */
int ssx3_music_player_display_name(uint32_t mask,const char *path,char out[12]);
/* 18971C–18975B: consume the source player's logical allocation and pass
 * its remaining actual caller-owned workspace to 1058D0. */
int ssx3_music_player_workspace(void *workspace,size_t bytes,size_t tracks,
 void **remaining,size_t *remaining_bytes);
#endif
