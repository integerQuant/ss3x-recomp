#include "frontend/riders/character_camera.h"
#include "services/game/game_camera.h"
#include "rendering/renderer/matrix_math.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include "rendering/renderer/owner.h"
#include <string.h>

/* For 884C0's (0,200,0) eye and (0,0,0) target, 63C40's
 * horizontal norm is 200 and pitch is -atan(0). The target-minus-eye
 * direction has negative Y, selecting 63D1E's 2pi-minus-angle branch. */
static int camera_start(struct ssx3_native_game_camera *camera,const struct ssx3_render_world *world,const float eye[4])
{
 if(!camera||!world)return 0;
 static const float y_axis[3]={0.0f,1.0f,0.0f};
 static const float z_axis[3]={0.0f,0.0f,1.0f};
 /* 8AB10 targets (0,0,80) from (0,660,80), so its vertical
  * direction is also zero, as in character selection. */
 float pitch=ssx3_native_original_negate_f32(ssx3_action_atan(0.0f));
 float yaw=ssx3_native_original_sub_f32(0x1.921fb6p+2f,ssx3_action_atan2(1.0f,0.0f));
 float matrix[16];memcpy(matrix,world->identity_matrix,sizeof matrix);
 ssx3_native_matrix_append_translation(matrix,eye);
 if(!ssx3_native_matrix_rotate_axis(matrix,y_axis,ssx3_native_original_negate_f32(pitch),world->homogeneous_origin)||
    !ssx3_native_matrix_rotate_axis(matrix,z_axis,ssx3_native_original_negate_f32(yaw),world->homogeneous_origin))return 0;
 /* 202240's positive-trace branch is reached for this admitted view. */
 double trace=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(matrix[5]),matrix[0]);
 trace=ssx3_native_pc24_add_memory_extended(trace,matrix[10]);
 float sum=ssx3_native_pc24_store_extended(trace);
 float root=ssx3_native_original_sqrt_f32(ssx3_native_original_add_f32(sum,1.0f));
 float scale=ssx3_native_original_div_f32(0.5f,root);
 float q[4];
 q[3]=ssx3_native_original_mul_f32(root,0.5f);
 q[0]=ssx3_native_original_sub_mul_f32(matrix[6],matrix[9],scale);
 q[1]=ssx3_native_original_sub_mul_f32(matrix[8],matrix[2],scale);
 q[2]=ssx3_native_original_sub_mul_f32(matrix[1],matrix[4],scale);
 memcpy(camera->position,matrix+12,4*sizeof(float));
 for(unsigned i=0;i<3;i++)camera->orientation[i]=ssx3_native_original_negate_f32(q[i]);
 camera->orientation[3]=q[3];
 ssx3_native_game_camera_update_view(camera,world->game_camera_basis);
 /* 5B0D0 publishes the view-forward reference after its final translation. */
 for(unsigned i=0;i<3;i++)camera->reference_vector[i]=camera->view[2+i*4];
 camera->reference_vector[3]=0.0f;
 return 1;
}

int ssx3_fe_character_camera_start(struct ssx3_native_game_camera *camera,const struct ssx3_render_world *world)
{static const float eye[4]={0,200,0,1};return camera_start(camera,world,eye);}
int ssx3_fe_uber_camera_start(struct ssx3_native_game_camera *camera,const struct ssx3_render_world *world)
{static const float eye[4]={0,660,80,1};return camera_start(camera,world,eye);}
