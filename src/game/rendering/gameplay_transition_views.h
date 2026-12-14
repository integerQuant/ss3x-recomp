#ifndef SSX3_NATIVE_GAMEPLAY_TRANSITION_VIEWS_H
#define SSX3_NATIVE_GAMEPLAY_TRANSITION_VIEWS_H
struct ssx3_native_gameplay_state;
/* D32F0..D341B: actual current-view, viewport, camera and bucket3 body.
 * The caller remains responsible for the distinct D343A onward epilogue. */
int ssx3_native_gameplay_draw_transition_views(struct ssx3_native_gameplay_state *);
#endif
