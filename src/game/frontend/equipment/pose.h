#ifndef SSX3_NATIVE_EQUIPMENT_POSE_H
#define SSX3_NATIVE_EQUIPMENT_POSE_H
#include <stdint.h>
struct ssx3_menu_actor;
struct ssx3_renderer;
struct ssx3_native_game_camera;
struct ssx3_native_ui_input;
/* Original Equipment context +AA0..AD0; lifetime is the native context. */
struct ssx3_equipment_pose {
 float zoom,side,rotation,spin,primary[4],secondary[4];
 int32_t state;
};
/* Live process values 3396CC..DC, established by their real owner. */
struct ssx3_equipment_pose_inputs {float x_angle,y_angle,eye_z,target_y,target_z;};
int ssx3_equipment_pose_input(struct ssx3_equipment_pose *,struct ssx3_native_ui_input *,int buy_mode,int *consumed,int *error);
void ssx3_equipment_pose_construct(struct ssx3_equipment_pose *);
/* 867C0 applies the real camera even before the actual actor is ready. */
int ssx3_equipment_pose_update(struct ssx3_equipment_pose *,const struct ssx3_equipment_pose_inputs *,
 struct ssx3_menu_actor *,struct ssx3_renderer *,struct ssx3_native_game_camera *,int *error);
#endif
