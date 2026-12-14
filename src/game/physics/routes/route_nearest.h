#ifndef SSX3_NATIVE_PLAYER_ROUTE_NEAREST_H
#define SSX3_NATIVE_PLAYER_ROUTE_NEAREST_H
#include "physics/ground/ground_contact.h"
struct ssx3_grid_path_node;
/*1ED5E0 on a real node retained by its World/nearby owner. A negative
 * geometric decline preserves output and best; no new lifetime is invented. */
int ssx3_player_route_nearest(const struct ssx3_grid_path_node *,const float low[4],const float high[4],
 const float center[4],const float refinement[4],const float half[4],const float zero[4],float *best,int *found,
 struct ssx3_player_ground_contact *);
/*Shared original cubic search, also used by the distinct rail algorithms. */
int ssx3_player_curve_nearest(const float coefficients[16],const float center[4],const float refinement[4],
 const float half[4],float *best,int *found,struct ssx3_player_ground_contact *,int *changed);
#endif
