#include "native_menu_physics_pose.h"
#include "native_menu_scene_pose.h"
#include "native_menu_mesh_scene.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
static int physics_pose_commit(struct ssx3_menu_mesh_scene *scene,struct ssx3_native_physics_stamp *time)
{
 struct ssx3_menu_physics_pose candidate={0};int e=ssx3_menu_scene_physics_prepare(scene,time,&candidate);
 if(!e)e=ssx3_menu_scene_physics_admit(scene,&candidate);
 if(!e)ssx3_menu_scene_physics_commit(scene,&candidate);
 if(candidate.pose){ssx3_menu_physics_pose_release(&candidate);return 0;}return !e;
}
int ssx3_test_menu_physics_pose(void)
{
 struct ssx3_menu_mesh_scene *scene=NULL;struct ssx3_menu_physics_pose old={0},current={0},stale={0},next={0};
 struct ssx3_menu_pose_snapshot *sample=NULL;int ok=0;
 if(!ssx3_native_numeric_thread_init()||!ssx3_menu_mesh_scene_construct(&scene))goto done;
 scene->pose_count=1;scene->pose_current=calloc(1,sizeof *scene->pose_current);scene->scaled_pose=calloc(1,sizeof *scene->scaled_pose);
 scene->bone_transforms=calloc(1,sizeof *scene->bone_transforms);scene->weight_count=2;
 scene->weights=calloc(2,sizeof *scene->weights);scene->weight_initialized=calloc(2,1);
 if(!scene->pose_current||!scene->scaled_pose||!scene->bone_transforms||!scene->weights||!scene->weight_initialized)goto done;
 scene->ready=1;scene->scale[0]=1;scene->scale[1]=1;scene->scale[2]=1;scene->scale[3]=2;
 scene->bone_transforms[0][7]=1.0f;scene->weight_initialized[0]=1;scene->weights[0]=0.2f;
 struct ssx3_native_physics_stamp time={.owner=1,.epoch=1,.step=1,.rate=60,.legacy_tick=7};
 if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 if(ssx3_menu_scene_physics_pair(scene,&old,&current)!=EAGAIN)goto done;
 scene->scale[3]=3.0f;if(ssx3_menu_scene_physics_prepare(scene,&time,&stale)!=ESTALE)goto done;scene->scale[3]=2.0f;
 scene->weights[0]=0.4f;if(!ssx3_menu_scene_publish_weights(scene))goto done;
 if(ssx3_menu_scene_physics_prepare(scene,&time,&stale)!=ENODATA)goto done;
 scene->bone_transforms[0][0]=10.0f;scene->bone_transforms[0][6]=1.0f;scene->bone_transforms[0][7]=0.0f;
 scene->weights[0]=0.8f;scene->weight_initialized[1]=1;scene->weights[1]=0.5f;
 time.step=2;if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 if(ssx3_menu_scene_physics_pair(scene,&old,&current))goto done;
 if(ssx3_menu_physics_sample(&old,&current,0.0f,&sample)||sample->kind!=SSX3_MENU_POSE_SAMPLED||sample->generation||
  memcmp(sample->current,old.pose->current,16*sizeof(float))||memcmp(sample->bones,old.pose->bones,8*sizeof(float))||sample->weights[0]!=0.2f||sample->weight_initialized[1])goto done;
 ssx3_menu_scene_pose_release(&sample);
 if(ssx3_menu_physics_sample(&old,&current,1.0f,&sample)||memcmp(sample->scaled,current.pose->scaled,16*sizeof(float))||sample->weights[1]!=0.5f)goto done;
 ssx3_menu_scene_pose_release(&sample);
 if(ssx3_menu_physics_sample(&old,&current,0.5f,&sample)||sample->weight_initialized[1]||!sample->weight_initialized[0]||
  fabsf(sample->bones[0][0]-5.0f)>0.00001f||fabsf(sample->bones[0][6]-0.70710678f)>0.0001f||
  fabsf(sample->bones[0][7]-0.70710678f)>0.0001f||fabsf(sample->weights[0]-0.5f)>0.00001f||
  fabsf(sample->scaled[0][12]-10.0f)>0.0001f)goto done;
 ssx3_menu_scene_pose_release(&sample);
 if(ssx3_menu_physics_sample(&old,&current,NAN,&sample)!=EINVAL||sample)goto done;
 time.step=3;if(ssx3_menu_scene_physics_prepare(scene,&time,&stale))goto done;
 if(ssx3_menu_scene_physics_cut(scene)||ssx3_menu_scene_physics_admit(scene,&stale)!=ESTALE)goto done;
 ssx3_menu_physics_pose_release(&stale);
 if(ssx3_menu_scene_physics_pair(scene,&stale,&next)!=EAGAIN)goto done;
 scene->bone_transforms[0][6]=0;scene->bone_transforms[0][7]=1;
 if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 time.step=4;scene->bone_transforms[0][7]=-1;
 if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 if(ssx3_menu_scene_physics_pair(scene,&stale,&next)||ssx3_menu_physics_sample(&stale,&next,0.5f,&sample))goto done;
 if(fabsf(sample->bones[0][7]-1.0f)>0.0001f||fabsf(sample->bones[0][6])>0.0001f)goto done;
 ssx3_menu_scene_pose_release(&sample);ssx3_menu_physics_pose_release(&stale);ssx3_menu_physics_pose_release(&next);
 time.epoch=2;time.step=1;time.rate=90;if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 if(ssx3_menu_scene_physics_pair(scene,&stale,&next)!=EAGAIN)goto done;
 if(ssx3_menu_scene_physics_prepare(scene,&time,&stale)||ssx3_menu_scene_physics_admit(scene,&stale)!=ESTALE)goto done;
 ssx3_menu_scene_physics_commit(scene,&stale);if(!stale.pose||scene->physics_history.current.time.step!=1)goto done;
 ssx3_menu_physics_pose_release(&stale);
 time.epoch=1;time.step=100;if(ssx3_menu_scene_physics_prepare(scene,&time,&stale)||ssx3_menu_scene_physics_admit(scene,&stale)!=ESTALE)goto done;
 ssx3_menu_physics_pose_release(&stale);
 time.epoch=2;time.step=2;scene->bone_transforms[0][0]=20.0f;
 if(!ssx3_menu_scene_update_pose_matrices(scene)||!physics_pose_commit(scene,&time))goto done;
 if(ssx3_menu_scene_physics_pair(scene,&stale,&next)||ssx3_menu_physics_sample(&stale,&next,0.5f,&sample)||fabsf(sample->bones[0][0]-15.0f)>0.0001f)goto done;
 ssx3_menu_scene_pose_release(&sample);ssx3_menu_physics_pose_release(&stale);ssx3_menu_physics_pose_release(&next);
 time.step=1;if(ssx3_menu_scene_physics_prepare(scene,&time,&stale)||ssx3_menu_scene_physics_admit(scene,&stale)!=ESTALE)goto done;
 ssx3_menu_physics_pose_release(&stale);
 ssx3_menu_mesh_scene_close(scene);
 if(old.pose->bones[0][0]!=0.0f||current.pose->bones[0][0]!=10.0f||
    ssx3_menu_physics_sample(&old,&current,0.5f,&sample)||fabsf(sample->bones[0][0]-5.0f)>0.0001f)goto done;
 ssx3_menu_scene_pose_release(&sample);
 scene->pose_count=1;scene->pose_current=calloc(1,sizeof *scene->pose_current);scene->scaled_pose=calloc(1,sizeof *scene->scaled_pose);
 scene->bone_transforms=calloc(1,sizeof *scene->bone_transforms);scene->weight_count=2;
 scene->weights=calloc(2,sizeof *scene->weights);scene->weight_initialized=calloc(2,1);
 if(!scene->pose_current||!scene->scaled_pose||!scene->bone_transforms||!scene->weights||!scene->weight_initialized)goto done;
 scene->ready=1;scene->bone_transforms[0][7]=1.0f;time.epoch=1;time.step=2;
 if(!ssx3_menu_scene_update_pose_matrices(scene)||ssx3_menu_scene_physics_prepare(scene,&time,&stale))goto done;
 if(ssx3_menu_physics_sample(&old,&stale,0.5f,&sample)!=EINVAL||sample)goto done;
 ok=1;
done:
 ssx3_menu_scene_pose_release(&sample);ssx3_menu_physics_pose_release(&old);ssx3_menu_physics_pose_release(&current);
 ssx3_menu_physics_pose_release(&stale);ssx3_menu_physics_pose_release(&next);
 if(scene){ssx3_menu_mesh_scene_close(scene);free(scene);}return ok;
}
