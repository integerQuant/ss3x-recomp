#ifndef SSX3_NATIVE_GAME_VIEW_CURVE_H
#define SSX3_NATIVE_GAME_VIEW_CURVE_H
/* One real 203DF0 polynomial segment. The owning camera curve constructs the
 * coefficients and interval; this type does not fabricate missing keys. */
struct ssx3_game_view_curve_segment {float cubic,quadratic,linear,constant,start;};
float ssx3_game_view_curve_segment_evaluate(const struct ssx3_game_view_curve_segment *,float);
#include <stddef.h>
struct ssx3_game_view_curve_knot {float x,y;struct ssx3_game_view_curve_segment segment;};
struct ssx3_game_view_curve {
 struct ssx3_game_view_curve_knot *knots;
 size_t points,appended,cursor;
 float endpoint,first_slope,last_slope;
 int clamped,ready;
};
/* 2050F0/205150/205170: replacement consumes the old allocation first.
 * points is the real number supplied by the producer (2..256). */
int ssx3_game_view_curve_replace(struct ssx3_game_view_curve *,size_t points,
 int clamped,float first_slope,float last_slope);
/* 2051A0 publishes the actual key. Its final key performs 203E90. */
int ssx3_game_view_curve_append(struct ssx3_game_view_curve *,float x,float y);
/* 204F30; a real invalid segment access or unordered selector is refused. */
int ssx3_game_view_curve_sample(struct ssx3_game_view_curve *,float x,float *out);
void ssx3_game_view_curve_close(struct ssx3_game_view_curve *);
#endif
