#include "services/game/game_camera.h"
#include "rendering/renderer/matrix_math.h"
#include "rendering/scene/camera.h"
#include "scene/spatial/view_matrix_stack.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>

void ssx3_native_game_camera_construct(struct ssx3_native_game_camera *camera,const float reference_vector[4])
{
 for(unsigned i=0;i<4;i++)camera->position[i]=0.0f;
 camera->orientation[0]=0.0f;camera->orientation[1]=1.0f;
 camera->orientation[2]=0.0f;camera->orientation[3]=1.0f;
 memcpy(camera->reference_vector,reference_vector,sizeof camera->reference_vector);
}

void ssx3_native_game_camera_update_view(struct ssx3_native_game_camera *camera,const float basis[16])
{
 memcpy(camera->view,basis,sizeof camera->view);
 float rotation[16];
 ssx3_native_matrix_quaternion(rotation,camera->orientation);
 ssx3_native_matrix_multiply(camera->view,rotation);
 /* 5ACC0 negates/stores Z, Y, then X before the packed translation call.
  * The original stack-pointer change during PUSH does not change that
  * XYZ vector: its fourth coordinate is the source constant one. */
 float translation[4];
 translation[2]=ssx3_native_original_negate_f32(camera->position[2]);
 translation[1]=ssx3_native_original_negate_f32(camera->position[1]);
 translation[0]=ssx3_native_original_negate_f32(camera->position[0]);
 translation[3]=1.0f;
 ssx3_native_matrix_append_translation(camera->view,translation);
}

void ssx3_native_game_camera_configure(struct ssx3_native_game_camera *camera,float field_of_view,float near_depth,float far_depth,const float reference_vector[4],const float basis[16])
{
 camera->target_projection[0]=field_of_view;camera->projection[0]=field_of_view;
 camera->target_projection[1]=near_depth;camera->projection[1]=near_depth;
 for(unsigned i=0;i<4;i++)camera->position[i]=0.0f;
 camera->target_projection[2]=far_depth;camera->projection[2]=far_depth;
 camera->orientation[0]=0.0f;camera->orientation[1]=1.0f;
 camera->orientation[2]=0.0f;camera->orientation[3]=1.0f;
 memcpy(camera->reference_vector,reference_vector,sizeof camera->reference_vector);
 ssx3_native_game_camera_update_view(camera,basis);
}

int ssx3_native_game_camera_apply(const struct ssx3_native_game_camera *camera,struct ssx3_renderer *renderer,struct ssx3_native_view_matrix_stack *view)
{
 if(!ssx3_renderer_set_perspective(renderer,camera->projection[0],camera->projection[1],camera->projection[2]))return 0;
 return ssx3_renderer_view_stack_set(renderer,view,camera->view);
}
