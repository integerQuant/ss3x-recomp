#ifndef SSX3_NATIVE_ANIMATED_VARIANT_POOL_H
#define SSX3_NATIVE_ANIMATED_VARIANT_POOL_H
struct ssx3_renderer;
struct ssx3_animated_points_variant_command;
/* The two source effect paths view the same command-owned data as either two
 * 65-sample tracks or three 43-sample tracks. Reuse preserves all 195 values. */
struct ssx3_native_animated_tracks {
 union {
  float values[195][4];
  float two_tracks[2][65][4];
  float three_tracks[3][43][4];
 };
};
void ssx3_native_animated_variant_clone(struct ssx3_animated_points_variant_command *,
 const struct ssx3_animated_points_variant_command *);
int ssx3_renderer_animated_points_variant_pools_open(struct ssx3_renderer *);
void ssx3_renderer_animated_points_variant_pools_close(struct ssx3_renderer *);
#endif
