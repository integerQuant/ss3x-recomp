#ifndef SSX3_NATIVE_WSCRIPT_PROGRAM_H
#define SSX3_NATIVE_WSCRIPT_PROGRAM_H
#include <stddef.h>
#include <stdint.h>
/* Typed LUN resource: Source 16AAA0 reads the instruction words and
 * 16-byte function rows; serialized offsets never survive admission. */
struct ssx3_wscript_program_entry;
struct ssx3_wscript_function {uint32_t instruction,register_count,local_count;};
struct ssx3_wscript_program {uint32_t *instructions;size_t instruction_count;struct ssx3_wscript_function *functions;size_t function_count;size_t references;struct ssx3_wscript_program_entry *catalog_owner;};
int ssx3_wscript_program_open(struct ssx3_wscript_program *,const void *,size_t);
const void *ssx3_wscript_program_source_identity(const struct ssx3_wscript_program *);
int ssx3_wscript_program_retain(const struct ssx3_wscript_program *);
void ssx3_wscript_program_release(const struct ssx3_wscript_program *);
void ssx3_wscript_program_close(struct ssx3_wscript_program *);
/* Native typed resources retain their actual metadata source identity. This
 * is owned by the WScript process and retired after all interpreter frames. */
struct ssx3_wscript_program_entry;
struct ssx3_wscript_program_catalog {struct ssx3_wscript_program_entry *entries;};
struct ssx3_wscript_mission_program_ref;
struct ssx3_grid_metadata;struct ssx3_grid_metadata_parent;
int ssx3_wscript_program_catalog_get(struct ssx3_wscript_program_catalog *,const struct ssx3_wscript_mission_program_ref *,const struct ssx3_wscript_program **);
/* Retire only entries owned by this actual metadata body. Active VM frames
 * and stored function values retain their program until their real release. */
int ssx3_wscript_program_catalog_evict_metadata(struct ssx3_wscript_program_catalog *,struct ssx3_grid_metadata *);
int ssx3_wscript_program_catalog_busy(const struct ssx3_wscript_program_catalog *);
void ssx3_wscript_program_catalog_close(struct ssx3_wscript_program_catalog *);
struct ssx3_wscript_program_file_source {uint32_t world_identity,category,offset,active;};
int ssx3_wscript_program_export(const struct ssx3_wscript_program *,const struct ssx3_wscript_program_catalog *,const struct ssx3_grid_metadata_parent *,struct ssx3_wscript_program_file_source *,void **,size_t *);
int ssx3_wscript_program_catalog_import(struct ssx3_wscript_program_catalog *,const struct ssx3_wscript_program_file_source *,const void *,size_t,const void *,struct ssx3_grid_metadata *,const struct ssx3_wscript_program **);
void ssx3_wscript_program_catalog_release_import(struct ssx3_wscript_program_catalog *,const void *);
void ssx3_wscript_program_import_release(const struct ssx3_wscript_program *,const void *);
int ssx3_wscript_program_import_identity(const struct ssx3_wscript_program *,const struct ssx3_wscript_program *,const void *);
int ssx3_wscript_program_import_admit(const struct ssx3_wscript_program *,const void *);
int ssx3_wscript_program_import_publish(const struct ssx3_wscript_program *,const void *);
#endif
