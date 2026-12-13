#ifndef SSX3_NATIVE_GRID_CLASS4_ACTIVATION_H
#define SSX3_NATIVE_GRID_CLASS4_ACTIVATION_H
struct ssx3_grid_class4_actor;struct ssx3_grid_object;
struct ssx3_grid_actor;struct ssx3_grid_class4_controller;
int ssx3_grid_type2_motion_admit(const struct ssx3_grid_actor *,const struct ssx3_grid_class4_controller *);
/* 1DCF80 then 1DCFA0/1DCFD0: handled is true only when the actual attached
 * controller has Source type 2 and its real operation was executed. */
int ssx3_grid_class4_object_enter(struct ssx3_grid_class4_actor *,struct ssx3_grid_object *,int *handled);
int ssx3_grid_class4_object_leave(struct ssx3_grid_class4_actor *,struct ssx3_grid_object *,int *handled);
int ssx3_grid_class4_close(struct ssx3_grid_class4_actor **);
#endif
