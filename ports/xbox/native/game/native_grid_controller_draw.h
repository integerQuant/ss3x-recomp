#ifndef SSX3_NATIVE_GRID_CONTROLLER_DRAW_H
#define SSX3_NATIVE_GRID_CONTROLLER_DRAW_H
struct ssx3_grid_class4_controller;struct ssx3_renderer;
/* 1ECC70 -> 1ECBB0/1B38C0/1B9EB0. Source mutates the current render state. */
int ssx3_grid_controller_draw_path(struct ssx3_grid_class4_controller *,struct ssx3_renderer *);
#endif
