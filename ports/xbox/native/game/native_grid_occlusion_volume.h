#ifndef SSX3_NATIVE_GRID_OCCLUSION_VOLUME_H
#define SSX3_NATIVE_GRID_OCCLUSION_VOLUME_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_renderer;
/* Source kind11, 1A6D5F/DEEC0. Record and manager are owned by the real
 * group and GameModule; removal invalidates its real view selection. */
struct ssx3_grid_occlusion_volume {
 float vertices[5][4],primary[4],edge_planes[4][4],minimum[3],maximum[3];
 struct ssx3_grid_occlusion_volume *next,*previous;
};
struct ssx3_grid_occlusion_candidate {struct ssx3_grid_occlusion_volume *volume;float distance;};
struct ssx3_grid_occlusion_owner {
 struct ssx3_grid_occlusion_volume *first;size_t count,candidate_count,selected_count;
 struct ssx3_grid_occlusion_candidate candidates[32];uint32_t mask;unsigned view_valid;
};
int ssx3_grid_occlusion_open(struct ssx3_grid_occlusion_owner *,struct ssx3_grid_occlusion_volume **,const void *,size_t);
void ssx3_grid_occlusion_close(struct ssx3_grid_occlusion_owner *,struct ssx3_grid_occlusion_volume **);
int ssx3_grid_occlusion_view(struct ssx3_grid_occlusion_owner *,const struct ssx3_renderer *,const float [3],const float [3]);
struct ssx3_game_view;
/* D2940 -> D3700 -> DF360 using the selected live GameView. */
int ssx3_grid_occlusion_view_selected(struct ssx3_grid_occlusion_owner *,const struct ssx3_renderer *,const struct ssx3_game_view *);
int ssx3_grid_occlusion_test(const struct ssx3_grid_occlusion_owner *,const float [4],int *);
#endif
