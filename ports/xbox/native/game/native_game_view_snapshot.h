#ifndef SSX3_NATIVE_GAME_VIEW_SNAPSHOT_H
#define SSX3_NATIVE_GAME_VIEW_SNAPSHOT_H
#include "native_game_camera.h"
#include <stdint.h>
struct ssx3_native_game_view_layout;
struct ssx3_game_view_snapshot {
 struct ssx3_native_game_camera camera[2];
 float viewport[2][4];
 int32_t controller[2];
 uint32_t count;
};
int ssx3_game_view_snapshot_capture(const struct ssx3_native_game_view_layout *,struct ssx3_game_view_snapshot *);
#endif
