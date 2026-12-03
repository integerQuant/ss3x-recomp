#ifndef SSX3_NATIVE_GAME_CAMERA_H
#define SSX3_NATIVE_GAME_CAMERA_H
/* The game camera is separate from the renderer's pushed projection cells.
 * Its embedding state owns these arrays. Source actor admission excludes
 * concurrent mutation; process defaults remain live native owner data. */
struct ssx3_native_game_camera {
 float projection[3],target_projection[3];
 float position[4],orientation[4],view[16],reference_vector[4];
};
/* 5AB50 writes only position, orientation and the live process reference_vector. */
void ssx3_native_game_camera_construct(struct ssx3_native_game_camera *,const float default_reference_vector[4]);
/* 5BE90 is called later in 711D0, after actors, scene manager and UIEngine.
 * The original unused fourth stack argument has no native parameter. */
void ssx3_native_game_camera_configure(struct ssx3_native_game_camera *,float field_of_view,float near_depth,float far_depth,const float default_reference_vector[4],const float camera_basis[16]);
/* 5BE80/5ACC0 consumes the actual process view basis initialized at21D990. */
void ssx3_native_game_camera_update_view(struct ssx3_native_game_camera *,const float camera_basis[16]);
struct ssx3_renderer;
struct ssx3_native_view_matrix_stack;
/* Actual805BB–805E6 publishes projection, then the state-owned view. */
int ssx3_native_game_camera_apply(const struct ssx3_native_game_camera *,struct ssx3_renderer *,struct ssx3_native_view_matrix_stack *);
#endif
