#ifndef SSX3_NATIVE_GRID_SCRIPT_ACTOR_OPS_H
#define SSX3_NATIVE_GRID_SCRIPT_ACTOR_OPS_H
#include <stdint.h>
struct ssx3_grid_dynamic_object_pool;
struct ssx3_grid_effect_groups;struct ssx3_wscript_105_parameters;
struct ssx3_grid_world;struct ssx3_scene_spatial_owner;struct ssx3_grid_actor_process;
struct ssx3_wscript_process;struct ssx3_render_world;struct ssx3_grid_object;struct ssx3_native_game_process_context;
/* Retained actual World/scene, process registry/change owner and renderer.
 * process is the live E0990/37E18C game process consumed by 1E25B0. */
struct ssx3_grid_script_actor_services {
 struct ssx3_grid_world *world;struct ssx3_scene_spatial_owner *scene;
 struct ssx3_grid_dynamic_object_pool *object_pool; /* GameModule+88 */
 struct ssx3_grid_actor_process *actors;struct ssx3_render_world *render;
 struct ssx3_native_game_process_context *process;
 struct ssx3_wscript_process *script; /* actual 12B5E0 / 1671E0 owner */
 struct ssx3_grid_effect_groups *effect_groups; /* GameModule's 37DD34 owner */
};
struct ssx3_grid_script_class4_parameters {
 int32_t target;float value_1,value_2,value_3,value_4,value_5,value_6;
 int32_t value_7;float value_8,value_9;int32_t value_10;
};
/* 15D700/index 20 after the VM has applied Source's thirteen slot types. */
struct ssx3_grid_script_controller_parameters {
 int32_t target,path,orientation_mode;float speed,roll,initial_distance;
 float offset[4];int32_t enabled,object_count,reserved;
};
/* 15D4D0/native 19, original twelve 32-bit cells. */
struct ssx3_grid_script_path1_parameters {
 int32_t target,path,mode,orientation;float speed,roll,initial,jitter;
 int32_t enabled;float acceleration,duration;int32_t reserved;
};
struct ssx3_world_contact;struct ssx3_player_impact;
struct ssx3_grid_script_roller_parameters {int32_t target;float mass,coefficient,unused;int32_t reserved;};
int ssx3_grid_script_attach_roller(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,const struct ssx3_grid_script_roller_parameters *,const struct ssx3_world_contact *,const struct ssx3_player_impact *);
struct ssx3_grid_script_custom_parameters {int32_t target;float extent,speed;int32_t reserved;};
struct ssx3_grid_script_spline_parameters {int32_t target,path,part,value_3;};
/* 15A510/index 6 and 15E630/index 48 after the real VM has constructed and
 * type-coerced the Source parameter slots. current is actual WScript+294. */
int ssx3_grid_script_create_class4(const struct ssx3_grid_script_actor_services *,
 struct ssx3_grid_object *current,const struct ssx3_grid_script_class4_parameters *);
int ssx3_grid_script_attach_controller(const struct ssx3_grid_script_actor_services *,
 struct ssx3_grid_object *current,const struct ssx3_grid_script_controller_parameters *);
int ssx3_grid_script_attach_path1(const struct ssx3_grid_script_actor_services *,
 struct ssx3_grid_object *current,const struct ssx3_grid_script_path1_parameters *);
int ssx3_grid_script_attach_custom(const struct ssx3_grid_script_actor_services *,
 struct ssx3_grid_object *current,const struct ssx3_grid_script_custom_parameters *);
int ssx3_grid_script_attach_snapshot(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *);
int ssx3_grid_script_attach_spline(const struct ssx3_grid_script_actor_services *,
 struct ssx3_grid_object *current,const struct ssx3_grid_script_spline_parameters *);
int ssx3_grid_script_effect_group_open(const struct ssx3_grid_script_actor_services *,const struct ssx3_wscript_105_parameters *);
int ssx3_grid_script_effect_group_change(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,int32_t,int32_t,int32_t);
#endif
