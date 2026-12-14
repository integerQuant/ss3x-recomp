#ifndef SSX3_NATIVE_MENU_ANGLE_H
#define SSX3_NATIVE_MENU_ANGLE_H
/* 1B547F: the stored quotient is loaded as the atan numerator; the source
 * FPATAN uses unit denominator and has its own binary32 result store. */
float ssx3_menu_direction_atan(float quotient);
#endif
