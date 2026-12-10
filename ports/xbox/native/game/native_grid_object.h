#ifndef SSX3_NATIVE_GRID_OBJECT_H
#define SSX3_NATIVE_GRID_OBJECT_H
#include "native_patch_producer.h"
#include "native_patch_model_submit.h"
#include "native_patch_model_asset.h"
#include "native_scene_light_region.h"
#include "native_grid_backend.h"
#include <string.h>
/* The backend belongs to the process; a metadata owner may later replace
 * an object's real surface reference during 1A5D20. */
struct ssx3_grid_record12;struct ssx3_grid_actor;
struct ssx3_grid_property_entry;
/* One Source twelve-byte part row, decoded without discarding its middle
 * float: 2ACE0 reads and clamps that coefficient before its response. */
struct ssx3_grid_material_part {float factor,response;uint32_t flags;};
struct ssx3_grid_material_state {
 uint32_t kind,flags,selection;
 struct ssx3_grid_record12 *definition;
 /* Metadata admits each actual model's part span before publication. */
 struct ssx3_grid_material_part *parts;size_t part_count,object_references;
};
static inline int16_t ssx3_grid_material_surface(const struct ssx3_grid_material_part *p)
{uint16_t word=(uint16_t)(p->flags>>16);int16_t value;memcpy(&value,&word,sizeof value);return value;}
struct ssx3_grid_object {
 struct ssx3_scene_spatial_item spatial;
 struct ssx3_scene_spatial_box box;
 struct ssx3_patch_source_object draw;
 struct ssx3_patch_model_asset *model;
 const struct ssx3_grid_object *clone_source;
 const struct ssx3_grid_backend_context *backend;
 struct ssx3_grid_material_state *material;
 float center_radius[4];
 uint32_t type,key,word94,word9c;
 struct ssx3_grid_property_entry *property; /* Source +90, published by 11C380. */
 size_t property_readers,query_readers;unsigned retired;
 unsigned registered,removal_started;
 struct ssx3_grid_actor *actor; /*Source+88, owned by its bound actor. */
};
/* 1A6860/1A6A5C: bytes are one admitted kind-3 record; the actual resolved
 * model and backend context must outlive this object and its native readers. */
int ssx3_grid_object_open(struct ssx3_grid_object *,const void *,size_t,
 struct ssx3_patch_model_asset *,const struct ssx3_grid_backend_context *,
 struct ssx3_patch_tile_registry *,struct ssx3_scene_spatial_owner *);
/* 1A5E58–83 transfers a live material-state pointer to this object. */
int ssx3_grid_object_set_material(struct ssx3_grid_object *,struct ssx3_grid_material_state *);
/* The real metadata owner cannot release this material while an object refers
 * to it; it may retire only after those object transfers have been undone. */
int ssx3_grid_material_state_close(struct ssx3_grid_material_state *);
/* 1B3880 forwards this same object, its own transform and model bindings,
 * with source blend 1.0, to the real patch-model producer. The caller owns
 * any extra matrices and UV offset through the synchronous submission. */
int ssx3_grid_object_draw(struct ssx3_grid_object *,struct ssx3_renderer *,
 struct ssx3_patch_source_world *,const float (*)[16],size_t,const float *,uint32_t,
 const struct ssx3_patch_tint_source *);
/* Actual kind-13 entries retain detached objects until their query loans end. */
int ssx3_grid_object_property_retain(struct ssx3_grid_object *);
void ssx3_grid_object_property_release(struct ssx3_grid_object *);
/* Real retained Player query results also pin model/material backing. */
int ssx3_grid_object_query_retain(struct ssx3_grid_object *);
void ssx3_grid_object_query_release(struct ssx3_grid_object *);
/* Retire actual slot ownership; a property or cached query can retain the
 * detached allocation until its own real reference is consumed. */
int ssx3_grid_object_retire(struct ssx3_grid_object **,struct ssx3_scene_spatial_owner *);
int ssx3_grid_object_close(struct ssx3_grid_object *,struct ssx3_scene_spatial_owner *);
#endif
