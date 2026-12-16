#ifndef SSX3_GRID_DRAW_HISTORY_H
#define SSX3_GRID_DRAW_HISTORY_H
#include <stdint.h>
#include <stddef.h>
struct ssx3_grid_draw_time {
 uint64_t owner,epoch,step;
 unsigned rate,delay;
 float alpha;
};
struct ssx3_grid_draw_history;
int ssx3_grid_draw_sample(struct ssx3_grid_draw_history **,const struct ssx3_grid_draw_time *,
 const float (*)[16],size_t,const float (**)[16]);
void ssx3_grid_draw_release(struct ssx3_grid_draw_history **);
#endif
