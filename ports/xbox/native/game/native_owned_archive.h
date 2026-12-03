#ifndef SSX3_NATIVE_OWNED_ARCHIVE_H
#define SSX3_NATIVE_OWNED_ARCHIVE_H
#include <stddef.h>

struct ssx3_native_owned_archive;
struct ssx3_scene_backing;
struct ssx3_native_archive_node;
struct ssx3_native_archive_member {
 const char *name;
 const struct ssx3_native_archive_node *node;
};
/* All references are genuine pointers into this native index or its retained
 * immutable input allocation. A leaf has collection==0. Members preserve
 * original directory order; names are not rewritten or made unique.
 * collection describes an encoded directory, independently of F3D40's
 * actual publication/root flag, which is also set for a leaf root. */
struct ssx3_native_archive_node {
 const unsigned char *bytes;
 size_t size;
 const struct ssx3_native_archive_member *members;
 size_t count;
 unsigned collection;
};
/* F3D40/F3C50, using the actual 176E70/176EE0/177010 formats. Take one
 * malloc-compatible immutable input allocation only on success. On failure
 * *input remains owned by the caller and *out remains NULL. Recognized
 * malformed collections fail at this load boundary. No provider is mounted
 * and no game resource is published by decoding. */
int ssx3_native_owned_archive_open(struct ssx3_native_owned_archive **out,
 unsigned char **input,size_t bytes);
/* The caller-buffer branch retains the actual native allocation rather
 * than taking/freeing its bytes or creating a copy. The caller owns a live
 * reference during admission and excludes all writes/reuse from decode
 * through the last archive reader's release. File writes must already be
 * joined. Offset and actual bytes are admitted once against that allocation. */
int ssx3_native_owned_archive_open_backing(struct ssx3_native_owned_archive **out,
 struct ssx3_scene_backing *,size_t offset,size_t bytes);
const struct ssx3_native_archive_node *ssx3_native_owned_archive_root(
 const struct ssx3_native_owned_archive *);
/* Each task/animation/resource reader retains the owner at the actual
 * ownership transfer, then reads nodes directly. A retained reference is
 * required before retaining another reference. The actor must unpublish its
 * real resource entries before releasing its publication's reference. */
int ssx3_native_owned_archive_retain(struct ssx3_native_owned_archive *);
void ssx3_native_owned_archive_release(struct ssx3_native_owned_archive **);
#endif
