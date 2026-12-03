#ifndef SSX3_NATIVE_GAME_VIEW_POSE_H
#define SSX3_NATIVE_GAME_VIEW_POSE_H
struct ssx3_game_view_position;
struct ssx3_game_view_calculation;
struct ssx3_native_game_camera;
struct ssx3_render_world;
struct ssx3_game_view_pose {float yaw,pitch,previous_pitch;};
/*202800's matrix-to-quaternion conversion, shared by5CF10 and641D0. */
void ssx3_game_view_matrix_orientation(float quaternion[4],const float matrix[16]);
/*63C40/641D0 without66AC0's separate head alignment/smoothing. */
int ssx3_game_view_commit_raw_pose(struct ssx3_game_view_pose *,struct ssx3_game_view_calculation *,struct ssx3_native_game_camera *,const struct ssx3_render_world *);
/* 66C30 for a class whose virtual +18 disables alignment: 63C40,
 * 642A0 and 641D0 in their original order. */
int ssx3_game_view_commit_unaligned_pose(struct ssx3_game_view_pose *,struct ssx3_game_view_position *,struct ssx3_native_game_camera *,const struct ssx3_render_world *);
/* 63C40/66AC0/641D0 with live process tuning in the original argument order. */
int ssx3_game_view_commit_pose(struct ssx3_game_view_pose *,struct ssx3_game_view_position *,
 struct ssx3_native_game_camera *,const struct ssx3_render_world *,
 float first_angle,float second_angle,float rising_weight,float falling_weight);
#endif
