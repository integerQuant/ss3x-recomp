#ifndef SSX3_NATIVE_GRID_CLASS9_MOTION_H
#define SSX3_NATIVE_GRID_CLASS9_MOTION_H
struct ssx3_player_impact;
/* Source 1DFD80 / 1E00B0. This state belongs to the real class-9 owner. */
struct ssx3_grid_class9_motion {
 float amplitude,velocity;
 int left_countdown,right_countdown;
};
void ssx3_grid_class9_impulse(struct ssx3_grid_class9_motion *,float);
void ssx3_grid_class9_notify_motion(struct ssx3_grid_class9_motion *,const struct ssx3_player_impact *);
#endif
