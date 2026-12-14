#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_pose.h"
#include "scene/mesh/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>

int ssx3_test_morph_snapshot(void)
{
 struct ssx3_menu_mesh_scene *scene=NULL;
 struct ssx3_menu_pose_snapshot *initial=NULL,*weighted=NULL,*matrix=NULL;
 struct ssx3_native_mesh mesh={0},empty={0};
 struct ssx3_mesh_morph_snapshot *first=NULL,*second=NULL,*sample=NULL;
 struct ssx3_mesh_morph_delta delta={{4,-2,8},0};
 struct ssx3_mesh_morph_target target={1,&delta};
 int ok=0;
 if(!ssx3_native_numeric_thread_init()||!ssx3_menu_mesh_scene_construct(&scene))goto done;
 scene->weight_count=2;scene->weights=malloc(2*sizeof *scene->weights);scene->weight_initialized=calloc(2,1);
 if(!scene->weights||!scene->weight_initialized)goto done;
 mesh.morph.target_count=1;mesh.morph.vertex_count=1;
 if(!ssx3_native_mesh_targets_open(&mesh,scene->weights,&target))goto done;
 scene->weight_initialized[0]=1;
 if(!ssx3_native_mesh_morph_buffers_open(&mesh)||!ssx3_menu_scene_publish_pose(scene))goto done;
 initial=ssx3_menu_scene_pose_borrow(scene);
 if(!initial||initial->kind!=SSX3_MENU_POSE_INITIAL||initial->matrix_generation||initial->weight_count!=2||
    !initial->weight_initialized[0]||initial->weight_initialized[1]||initial->weights[0]!=0.0f)goto done;
 scene->weights[0]=256.0f;
 if(!ssx3_menu_scene_publish_weights(scene))goto done;
 weighted=ssx3_menu_scene_pose_borrow(scene);
 if(!weighted||weighted->kind!=SSX3_MENU_POSE_WEIGHTS||weighted->matrix_generation||weighted->origin!=initial->origin||
    weighted->weights[0]!=256.0f||initial->weights[0]!=0.0f||weighted->weight_initialized[1])goto done;
 ssx3_mesh_morph_update_weights(&mesh.morph,weighted->weights);
 first=ssx3_mesh_morph_snapshot_create(mesh.second_stream[mesh.morph.active]);if(!first)goto done;
 const struct ssx3_native_stream *first_stream=ssx3_mesh_morph_snapshot_stream(first);
 float original[3];if(!first_stream||first_stream->size!=sizeof original)goto done;
 memcpy(original,first_stream->bytes,sizeof original);
 if(original[0]!=4.0f||original[1]!=-2.0f||original[2]!=8.0f)goto done;
 unsigned active=mesh.morph.active;
 unsigned char buffers[24];memcpy(buffers,mesh.owned_morph_backing,sizeof buffers);
 const float half=128.0f;
 if(ssx3_mesh_morph_snapshot_sample(&mesh.morph,&half,0))goto done;
 sample=ssx3_mesh_morph_snapshot_sample(&mesh.morph,&half,1);
 const struct ssx3_native_stream *sampled=ssx3_mesh_morph_snapshot_stream(sample);
 if(!sampled||sampled->size!=sizeof original||mesh.morph.active!=active||mesh.morph.dirty||
    mesh.morph.previous_weights[0]!=256.0f||memcmp(buffers,mesh.owned_morph_backing,sizeof buffers))goto done;
 scene->weights[0]=128.0f;ssx3_mesh_morph_update_weights(&mesh.morph,scene->weights);
 second=ssx3_mesh_morph_snapshot_create(mesh.second_stream[mesh.morph.active]);if(!second)goto done;
 const struct ssx3_native_stream *second_stream=ssx3_mesh_morph_snapshot_stream(second);
 float changed[3];if(!second_stream||second_stream->size!=sizeof changed)goto done;
 memcpy(changed,second_stream->bytes,sizeof changed);
 if(changed[0]!=2.0f||changed[1]!=-1.0f||changed[2]!=4.0f||memcmp(first_stream->bytes,original,sizeof original))goto done;
 if(!ssx3_menu_scene_update_pose_matrices(scene))goto done;
 matrix=ssx3_menu_scene_pose_borrow(scene);
 if(!matrix||matrix->kind!=SSX3_MENU_POSE_MATRICES||matrix->matrix_generation!=1||
    matrix->weights[0]!=128.0f||weighted->weights[0]!=256.0f||matrix->weight_initialized[1])goto done;
 if(!ssx3_native_mesh_targets_open(&empty,NULL,NULL)||!ssx3_native_mesh_morph_buffers_open(&empty))goto done;
 ssx3_mesh_morph_update_weights(&empty.morph,NULL);
 if(empty.morph.active||!empty.second_stream[0]||empty.second_stream[0]->size!=12)goto done;
 ssx3_native_mesh_morph_buffers_close(&mesh);ssx3_native_mesh_targets_close(&mesh);
 ssx3_menu_mesh_scene_close(scene);
 if(memcmp(sampled->bytes,changed,sizeof changed)||memcmp(first_stream->bytes,original,sizeof original)||memcmp(second_stream->bytes,changed,sizeof changed)||
    weighted->weights[0]!=256.0f||matrix->weights[0]!=128.0f)goto done;
 ok=1;
done:
 ssx3_mesh_morph_snapshot_release(&sample);
 ssx3_mesh_morph_snapshot_release(&first);ssx3_mesh_morph_snapshot_release(&second);
 ssx3_menu_scene_pose_release(&initial);ssx3_menu_scene_pose_release(&weighted);ssx3_menu_scene_pose_release(&matrix);
 ssx3_native_mesh_morph_buffers_close(&mesh);ssx3_native_mesh_targets_close(&mesh);
 ssx3_native_mesh_morph_buffers_close(&empty);ssx3_native_mesh_targets_close(&empty);
 if(scene){ssx3_menu_mesh_scene_close(scene);free(scene);}
 return ok;
}
