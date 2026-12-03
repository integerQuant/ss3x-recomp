#ifndef SSX3_NATIVE_SCENE_LIGHT_MOTION_H
#define SSX3_NATIVE_SCENE_LIGHT_MOTION_H
/* Source 1525B9; all four components participate. Each flag is set only for
 * an ordered strict threshold comparison. */
void ssx3_scene_light_motion(const float current[4],const float previous[4],
 int *moved_ten,int *moved_five_hundred);
#endif
