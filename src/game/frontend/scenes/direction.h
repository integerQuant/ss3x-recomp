#ifndef SSX3_NATIVE_MENU_DIRECTION_H
#define SSX3_NATIVE_MENU_DIRECTION_H
/* 1B535B..5491: live camera-relative point and the normalized direction,
 * horizontal magnitude and stored signed elevation. Input arrays are
 * disjoint native owners, and camera is the live first transform. */
void ssx3_menu_direction_prepare(float camera_point[4],float direction[4],
 float *horizontal,float *elevation,const float zero[4],
 const float camera[16],const float point[4]);
/* 5F360 plus 1B5495..54E1: the actual owned unit reference is supplied by
 * the process world; plane is the normalized direction with z cleared. */
float ssx3_menu_direction_heading(const float plane[4],float horizontal,
 const float reference[4]);
/* 5F360 without its caller-specific horizontal/sign branch. */
float ssx3_menu_direction_angle_between(const float left[4],const float right[4]);
#endif
