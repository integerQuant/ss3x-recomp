#ifndef SSX3_NATIVE_SCRIPT_ARCHIVE_PUBLICATION_H
#define SSX3_NATIVE_SCRIPT_ARCHIVE_PUBLICATION_H
#include "player/animation/assets.h"
#include "services/io/owned_archive.h"
#include "scripts/sound/script_sound_resources.h"
#include "scripts/runtime/script_program_resource.h"
#include <stdint.h>
struct ssx3_script_archive_publication;
struct ssx3_script_archive_record;
/* F3B00's one process-owned 256-record pool is shared by every root and
 * leaf. F87E0 supplies its actual constructor capacity. The real owning
 * actor serializes publication/removal and pool lifetime. */
struct ssx3_script_archive_record_pool {
 struct ssx3_script_archive_record *storage,*free;
 size_t capacity,used;
 int retire_error;
};
int ssx3_script_archive_record_pool_open(struct ssx3_script_archive_record_pool *,size_t capacity,int *native_error);
/* F3C10 scans real storage order and tears down remaining root records. */
int ssx3_script_archive_record_pool_clear_roots(struct ssx3_script_archive_record_pool *,int *native_error);
int ssx3_script_archive_record_pool_close(struct ssx3_script_archive_record_pool *,int *native_error);
/* F3D40/F3C50 and F7760: the out slot, root_name, animations, source_key and
 * pool and sound resources are borrowed through close. source_key is the live F87E0 owner value, read
 * for each actual leaf. A returned owner retains the backing through real
 * unpublication; partially installed entries remain owned on failure. */
int ssx3_script_archive_publication_open(struct ssx3_script_archive_publication **,
 struct ssx3_native_owned_archive *,const char *root_name,
 struct ssx3_animation_assets *,const int32_t *source_key,
 struct ssx3_script_sound_resources *,struct ssx3_native_startup_script_index *,struct ssx3_script_archive_record_pool *,int *native_error);
int ssx3_script_archive_publication_continue(struct ssx3_script_archive_publication *,int *native_error);
/* F3B80 removes each published leaf before releasing its retained backing. */
int ssx3_script_archive_publication_close_continue(struct ssx3_script_archive_publication **,int *);
int ssx3_script_archive_publication_close_error(const struct ssx3_script_archive_publication *);
int ssx3_script_archive_publication_close(struct ssx3_script_archive_publication **,int *native_error);
#endif
