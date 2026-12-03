#ifndef SSX3_NATIVE_PLAYER_PLACEMENT_SHAPE_H
#define SSX3_NATIVE_PLAYER_PLACEMENT_SHAPE_H
/* 1F0CF0 is the actual swept placement query. Its collision callbacks and
 * world traversal are not yet admitted by this constructor alone. */
struct ssx3_player_placement_shape {
 float start[4],delta[4],original_start[4],original_delta[4];
 float minimum[4],maximum[4],center[4],radius;
 int kind;
 unsigned char flag14,flag15;
};
int ssx3_player_placement_shape_init(struct ssx3_player_placement_shape *,const float start[4],const float end[4],float radius,int kind);
/* 1F1210, real plane/triangle callback. A plane candidate writes fraction,
 * point and normal before the triangle test, including its negative result. */
int ssx3_player_placement_triangle(const struct ssx3_player_placement_shape *,const float a[4],const float b[4],const float c[4],const float normal[4],float point[4],float out_normal[4],float *fraction);
/* 1F1330 uses the real process zero vector before delegating to 1F1210. */
int ssx3_player_placement_triangle_two_sided(const struct ssx3_player_placement_shape *,const float a[4],const float b[4],const float c[4],const float normal[4],const float zero[4],float point[4],float out_normal[4],float *fraction);
/* Segment/box callbacks from 1F0FC0 and 1F13C0. */
int ssx3_player_placement_overlaps_box(const struct ssx3_player_placement_shape *,const float[3],const float[3]);
int ssx3_player_placement_box(const struct ssx3_player_placement_shape *,const float[3],const float[3],float point[2][4],float normal[2][4],float fraction[2]);

/* 1F17B0 refines an admitted fine-cell triangle candidate. */
void ssx3_player_placement_refine(const struct ssx3_player_placement_shape *,const float coefficients[4][4][4],float *u,float *v,float point[4],float normal[4]);
#endif
