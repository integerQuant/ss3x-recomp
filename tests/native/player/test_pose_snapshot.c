#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_pose.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>

int ssx3_test_pose_snapshot(void)
{
 struct ssx3_menu_mesh_scene *scene=NULL;
 struct ssx3_menu_pose_snapshot *first=NULL,*second=NULL,*third=NULL,*empty=NULL;
 int ok=0;
 if(!ssx3_native_numeric_thread_init()||!ssx3_menu_mesh_scene_construct(&scene))goto done;
 scene->pose_count=65;
 scene->pose_current=calloc(scene->pose_count,sizeof *scene->pose_current);
 scene->scaled_pose=calloc(scene->pose_count,sizeof *scene->scaled_pose);
 scene->bone_transforms=calloc(scene->pose_count,sizeof *scene->bone_transforms);
 if(!scene->pose_current||!scene->scaled_pose||!scene->bone_transforms)goto done;
 for(size_t i=0;i<scene->pose_count;i++){scene->bone_transforms[i][0]=(float)i;scene->bone_transforms[i][7]=1.0f;}
 if(!ssx3_menu_scene_update_pose_matrices(scene))goto done;
 first=ssx3_menu_scene_pose_borrow(scene);
 if(!first||first->generation!=1||first->count!=65||first->bones[64][0]!=64.0f)goto done;
 float original=first->current[64][12],original_scaled=first->scaled[64][12];
 scene->bone_transforms[64][0]=87.0f;scene->scale[3]=2.0f;
 if(!ssx3_menu_scene_update_pose_matrices(scene))goto done;
 second=ssx3_menu_scene_pose_borrow(scene);
 if(!second||second->generation!=2||!first->origin||second->origin!=first->origin||scene->previous_pose_snapshot!=first||
    second->bones[64][0]!=87.0f||first->bones[64][0]!=64.0f||
    first->current[64][12]!=original||first->scaled[64][12]!=original_scaled)goto done;
 float second_value=second->current[64][12],second_scaled=second->scaled[64][12];
 if(second_value==original||second_scaled!=second_value*2.0f)goto done;
 scene->bone_transforms[64][0]=93.0f;
 if(!ssx3_menu_scene_update_pose_matrices(scene))goto done;
 third=ssx3_menu_scene_pose_borrow(scene);
 if(!third||third->generation!=3||third->origin!=first->origin||scene->previous_pose_snapshot!=second||third->bones[64][0]!=93.0f||
    second->bones[64][0]!=87.0f||second->current[64][12]!=second_value||second->scaled[64][12]!=second_scaled||
    first->bones[64][0]!=64.0f||first->current[64][12]!=original)goto done;
 ssx3_menu_mesh_scene_close(scene);
 if(scene->pose_snapshot||scene->previous_pose_snapshot||scene->pose_count||
    first->bones[64][0]!=64.0f||second->bones[64][0]!=87.0f||third->bones[64][0]!=93.0f)goto done;
 if(!ssx3_menu_scene_publish_pose(scene))goto done;
 empty=ssx3_menu_scene_pose_borrow(scene);
 if(!empty||empty->count||empty->generation!=1||!empty->origin||empty->origin==first->origin)goto done;
 ssx3_menu_mesh_scene_close(scene);
 if(empty->count||empty->generation!=1)goto done;
 ok=1;
done:
 ssx3_menu_scene_pose_release(&first);ssx3_menu_scene_pose_release(&second);
 ssx3_menu_scene_pose_release(&third);ssx3_menu_scene_pose_release(&empty);
 if(scene){ssx3_menu_mesh_scene_close(scene);free(scene);}
 return ok;
}
