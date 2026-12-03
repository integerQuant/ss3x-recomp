#ifndef SSX3_NATIVE_SCENE_SETTING_WORLD_H
#define SSX3_NATIVE_SCENE_SETTING_WORLD_H
#include "native_scene_light_base.h"
#include "native_scene_setting_asset.h"
struct ssx3_scene_setting_world_layer {
 uint16_t kind;
 int32_t entry_count;
 size_t channel_capacity;
 /* The scene loader owns the actual decoded channel pointer array. */
 struct ssx3_scene_setting_asset *const *channels;
};
struct ssx3_scene_setting_world;
/* Actual17011F/16FD80 live setting-query list. Ownership is established at
 * construction/retirement; ordinary query reads address their native fields. */
struct ssx3_scene_setting_link {
 struct ssx3_scene_setting_link *next,**previous;
 struct ssx3_scene_setting_world *world;
 float *elapsed;
};
struct ssx3_scene_setting_world {
 struct ssx3_scene_setting_world_layer *layers;
 size_t layer_count;
 /* The native setter admits the selected live layer against real ownership. */
 uint32_t current_layer;
 struct ssx3_scene_light_palette *palette;
 struct ssx3_scene_setting_name default_name,configured_name;
 int32_t default_palette_index;
 int use_configured_name;
 struct ssx3_scene_setting_link *queries;
};
int ssx3_scene_setting_world_bind_query(struct ssx3_scene_setting_world *,
 struct ssx3_scene_setting_link *,float *elapsed);
void ssx3_scene_setting_world_unbind_query(struct ssx3_scene_setting_link *);
/* 16FD40 is an actual Player reset effect on every live setting query. */
void ssx3_scene_setting_world_invalidate_queries(struct ssx3_scene_setting_world *);
/* 152480 base refresh joins the real 170190 owner and palette; NULL reports
 * an actual unadmitted/missing palette value. */
const struct ssx3_quadratic_lighting *ssx3_scene_setting_world_base(
 struct ssx3_scene_setting_world *,struct ssx3_scene_setting_query *,float x,float y);
#endif
