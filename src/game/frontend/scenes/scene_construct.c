#include "frontend/scenes/mesh_scene.h"
#include <stdlib.h>
/* 209530: source allocates the scene before binding it to the particle owner.
 * Decoded groups and GPU resources are installed by the actual later loader. */
int ssx3_menu_mesh_scene_construct(struct ssx3_menu_mesh_scene **out)
{
 if(!out||*out)return 0;
 struct ssx3_menu_mesh_scene *scene=calloc(1,sizeof *scene);
 if(!scene)return 0;
 for(unsigned i=0;i<4;i++)scene->scale[i]=1.0f;
 *out=scene;return 1;
}

int ssx3_menu_mesh_scene_initialize_groups_capacity(struct ssx3_menu_mesh_scene *scene,size_t capacity,size_t variants)
{
 if(!scene||scene->groups||scene->group_count||scene->group_capacity||!capacity||!variants||capacity>SIZE_MAX/sizeof *scene->groups)return 0;
 scene->groups=calloc(capacity,sizeof *scene->groups);
 if(!scene->groups)return 0;
 scene->group_capacity=capacity;scene->group_initial_weight_capacity=variants;
 scene->variant_count=variants;
 return 1;
}
int ssx3_menu_mesh_scene_initialize_groups(struct ssx3_menu_mesh_scene *scene)
{return ssx3_menu_mesh_scene_initialize_groups_capacity(scene,100,15);}
