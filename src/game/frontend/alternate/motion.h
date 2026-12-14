#ifndef SSX3_NATIVE_ALT_FRONTEND_MOTION_H
#define SSX3_NATIVE_ALT_FRONTEND_MOTION_H
#include <stdint.h>
/* 6FF50 owns this source-zeroed particle trail; the actual alternate-FE
 * state calls one update per admitted game update, never per presentation. */
struct ssx3_native_alt_frontend_motion {
 float angle[4];float positions[64][2];uint32_t cursor;
};
void ssx3_native_alt_frontend_motion_update(struct ssx3_native_alt_frontend_motion *);
#endif
