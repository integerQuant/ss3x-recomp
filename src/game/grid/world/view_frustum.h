#ifndef SSX3_NATIVE_GRID_VIEW_FRUSTUM_H
#define SSX3_NATIVE_GRID_VIEW_FRUSTUM_H
struct ssx3_renderer;struct ssx3_game_view;
/* D2940: real renderer +AC projection and actual selected view depths. */
int ssx3_grid_view_frustum_bounds(const struct ssx3_renderer *,const struct ssx3_game_view *,float minimum[4],float maximum[4]);
int ssx3_grid_frustum_bounds(const float [16],const float [16],const float [3],float [4],float [4]);
#endif
