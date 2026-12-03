#ifndef SSX3_NATIVE_GAMEPLAY_MAP_MARKERS_H
#define SSX3_NATIVE_GAMEPLAY_MAP_MARKERS_H
#include <stdint.h>
struct ssx3_native_gameplay_state;
struct ssx3_ui_screen;
struct ssx3_ui_sprite;
struct ssx3_ai_paths;
struct ssx3_gameplay_map_markers {
 struct ssx3_ui_screen *screen;
 struct ssx3_ai_paths *paths;
 struct ssx3_ui_sprite *location,*visited[8],*indicator[8];
 float positions[8][3],pulse,delta;
 int32_t course,count;
 unsigned phase,cursor,borrowed;
};
int ssx3_gameplay_map_markers_open(struct ssx3_gameplay_map_markers *,struct ssx3_native_gameplay_state *,struct ssx3_ui_screen *,const float initial[3]);
int ssx3_gameplay_map_markers_nearest(struct ssx3_gameplay_map_markers *,struct ssx3_native_gameplay_state *,int32_t *);
int ssx3_gameplay_map_markers_select(struct ssx3_gameplay_map_markers *,int32_t selected);
int ssx3_gameplay_map_markers_advance(struct ssx3_gameplay_map_markers *);
int ssx3_gameplay_map_markers_close(struct ssx3_gameplay_map_markers *);
#endif
