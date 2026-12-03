#ifndef SSX3_NATIVE_SCENE_LOOKUP_H
#define SSX3_NATIVE_SCENE_LOOKUP_H
#include <stdint.h>
struct ssx3_native_scene_lookup;
enum ssx3_native_scene_lookup_status {SSX3_SCENE_LOOKUP_OK,SSX3_SCENE_LOOKUP_INVALID,SSX3_SCENE_LOOKUP_NOMEM,SSX3_SCENE_LOOKUP_FULL};
struct ssx3_native_scene_lookup_key {uint32_t packed,bit;unsigned bucket;};
/* One actual process lookup owner. Reinitializing an embedded scene manager
 * does not reinitialize a previously existing process lookup. */
enum ssx3_native_scene_lookup_status ssx3_native_scene_lookup_create(struct ssx3_native_scene_lookup **);
void ssx3_native_scene_lookup_destroy(struct ssx3_native_scene_lookup **);
/* Admit each actual source identifier/category at the loading boundary.
 * Original negative signed buckets address outside the original bucket array;
 * caller-owned decoded data must establish a valid key before normal use. */
enum ssx3_native_scene_lookup_status ssx3_native_scene_lookup_key_admit(struct ssx3_native_scene_lookup_key *,uint32_t category,uint32_t identifier);
/* Native owner/keys are live and admitted. Absence returns -1. FULL is the
 * source's silent no-free-node decline, not successful insertion. */
int32_t ssx3_native_scene_lookup_asset(struct ssx3_native_scene_lookup *,const struct ssx3_native_scene_lookup_key *);
int32_t ssx3_native_scene_lookup_secondary(struct ssx3_native_scene_lookup *,const struct ssx3_native_scene_lookup_key *);
enum ssx3_native_scene_lookup_status ssx3_native_scene_lookup_set_asset(struct ssx3_native_scene_lookup *,const struct ssx3_native_scene_lookup_key *,int32_t);
enum ssx3_native_scene_lookup_status ssx3_native_scene_lookup_set_secondary(struct ssx3_native_scene_lookup *,const struct ssx3_native_scene_lookup_key *,int32_t);
#endif
