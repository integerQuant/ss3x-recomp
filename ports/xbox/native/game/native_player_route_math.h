#ifndef SSX3_NATIVE_PLAYER_ROUTE_MATH_H
#define SSX3_NATIVE_PLAYER_ROUTE_MATH_H
struct ssx3_grid_path_node;
void ssx3_player_curve_sample(const float[16],float,float[4]);
void ssx3_player_curve_tangent(const float[16],float,float[4]);
/* 1D9AD0 / 1D9B20 on the actual native path-node coefficients. */
void ssx3_player_route_sample(const struct ssx3_grid_path_node *,float,float[4]);
void ssx3_player_route_tangent(const struct ssx3_grid_path_node *,float,float[4]);
#endif
