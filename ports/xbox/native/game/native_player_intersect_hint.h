#ifndef SSX3_NATIVE_PLAYER_INTERSECT_HINT_H
#define SSX3_NATIVE_PLAYER_INTERSECT_HINT_H
#include <stdint.h>
struct ssx3_renderer_grid_patch;
/* Player-owned hints. The patch is borrowed from the live world; the world
 * must outlive any collision operation that reads the hint. */
struct ssx3_player_intersect_hint {
 struct ssx3_renderer_grid_patch *patch;
 uint16_t row,column;
 uint8_t valid;
 int32_t detail;
 /* Native weak link: patch retirement invalidates the cached Source hint. */
 struct ssx3_player_intersect_hint *weak_next,**weak_previous;
};
struct ssx3_player_intersect_hints {
 struct ssx3_player_intersect_hint *line,*wall;
};
void ssx3_player_intersect_hint_clear(struct ssx3_player_intersect_hint *);
void ssx3_player_intersect_hint_set(struct ssx3_player_intersect_hint *,struct ssx3_renderer_grid_patch *,uint16_t,uint16_t,uint8_t,int32_t);
int ssx3_player_intersect_hints_construct(struct ssx3_player_intersect_hints *);
void ssx3_player_intersect_hints_reset(struct ssx3_player_intersect_hints *);
void ssx3_player_intersect_hints_close(struct ssx3_player_intersect_hints *);
#endif
