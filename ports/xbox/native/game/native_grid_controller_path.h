#ifndef SSX3_NATIVE_GRID_CONTROLLER_PATH_H
#define SSX3_NATIVE_GRID_CONTROLLER_PATH_H
#include <stdint.h>
struct ssx3_grid_path_node;struct ssx3_grid_path;
struct ssx3_grid_controller_path {
 struct ssx3_grid_path *path;struct ssx3_grid_path_node *current;
 int32_t index;float total;
};
/* 1EC700: authored distance-to-parameter cubic, curve point and Source's two tangent outputs, from the kind-8 owner's typed native node. */
int ssx3_grid_controller_path_node_sample(const struct ssx3_grid_path_node *,float distance,
 float point[4],float velocity[4],float acceleration[4]);
/* 1EC910/1EC6B0 and 1EC970 use the live kind-8 path and its cursor. */
int ssx3_grid_controller_path_open(struct ssx3_grid_controller_path *,struct ssx3_grid_path *);
void ssx3_grid_controller_path_close(struct ssx3_grid_controller_path *);
int ssx3_grid_controller_path_sample(struct ssx3_grid_controller_path *,float distance,
 float point[4],float velocity[4],float acceleration[4]);
#endif
