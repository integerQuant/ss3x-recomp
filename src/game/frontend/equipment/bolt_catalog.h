#ifndef SSX3_NATIVE_BOLT_CATALOG_H
#define SSX3_NATIVE_BOLT_CATALOG_H
#include "scene/particles/action_update.h"
#include "services/io/file_channel.h"
#include <stddef.h>
#include <stdint.h>
#define SSX3_BOLT_MODES 30u
/* Native fields actually consumed by59560/59290 and model resource callers.
 * String references are resolved once while loading, never guest addresses. */
struct ssx3_bolt_detail {
 int16_t group,parent,sort_key,equipment_points,cost;
 int8_t mode,mesh_variant,type,texture_match,scene_group;
 uint32_t flags;
 const char *names[8];
};
struct ssx3_bolt_auxiliary {
 int8_t mode;
 uint8_t flags;
 int16_t selector,relation,identifier;
 uint32_t payload;
};
struct ssx3_bolt_constraint {
 int16_t trigger,condition,target;
 uint8_t trigger_value,condition_value,target_value;
};
struct ssx3_bolt_span {size_t first,count;};
struct ssx3_bolt_catalog {
 struct ssx3_particle_action_record *records;
 struct ssx3_bolt_detail *details;
 size_t record_count;
 struct ssx3_particle_action_span action_modes[SSX3_BOLT_MODES];
 struct ssx3_bolt_span primary[SSX3_BOLT_MODES];
 struct ssx3_bolt_span auxiliary_modes[3][SSX3_BOLT_MODES];
 struct ssx3_bolt_constraint *constraints;
 struct ssx3_bolt_auxiliary *auxiliary[3];
 size_t auxiliary_count[3];
 char *strings;
 size_t string_bytes;
 /*339478 persists through575E0; only a later successful57410 replaces it. */
 uint32_t identifier_count;
 unsigned loaded,equipment_owners,borrowers;
 /* Real raw read/file owners retained if native loading/close fails. */
 unsigned char *loading_bytes;
 size_t loading_size;
 struct ssx3_native_file *loading_file;
 int loading_priority;
 struct ssx3_native_file_result last_failure;
};
enum ssx3_bolt_result {SSX3_BOLT_OK,SSX3_BOLT_INVALID,SSX3_BOLT_NOMEM,SSX3_BOLT_FILE,SSX3_BOLT_BUSY};
/*57410/57AE0/57B20/57B90/57C00 packed boundary; catalog must be fresh.
 * Decodes the fields for the connected native equipment/particle consumers.
 * Other56-byte record fields need typed consumers before broader adoption. */
enum ssx3_bolt_result ssx3_bolt_catalog_decode(struct ssx3_bolt_catalog *,const void *,size_t);
/*57C80's real loaded-owner gate. The caller owns the catalog exclusively at
 * this operation; any earlier borrowers must have retired before close. */
enum ssx3_bolt_result ssx3_bolt_catalog_load(struct ssx3_bolt_catalog *,struct ssx3_native_file_channel *,const int *live_priority);
/* Real decoded-memory teardown after loading/file ownership has retired. */
/* Replace decoded arrays after all equipment bindings have been staged. */
enum ssx3_bolt_result ssx3_bolt_catalog_exchange(struct ssx3_bolt_catalog *,struct ssx3_bolt_catalog *);
enum ssx3_bolt_result ssx3_bolt_catalog_close_decoded(struct ssx3_bolt_catalog *);
enum ssx3_bolt_result ssx3_bolt_catalog_close(struct ssx3_bolt_catalog *,struct ssx3_native_file_channel *);
#endif
