#ifndef SSX3_IMAGE_FS_H
#define SSX3_IMAGE_FS_H
/* Runtime-owned opaque pointers are valid only until their stable owner slot
 * is consumed by release; copied pointers must not be used afterward. */
#include "media/startup_file.h"
#include <stddef.h>
#include <stdint.h>
#define SSX3_IMAGE_FS_INDEX_VERSION 1u
#define SSX3_IMAGE_FS_INDEX_HEADER_BYTES 104u
#define SSX3_IMAGE_FS_MAX_ENTRIES 250000u
#define SSX3_IMAGE_FS_MAX_INDEX_BYTES (64u * 1024u * 1024u)
typedef struct ssx3_image_fs ssx3_image_fs;
typedef struct ssx3_image_fs_view ssx3_image_fs_view;
typedef enum {
    SSX3_IMAGE_FS_OK = 0, SSX3_IMAGE_FS_INVALID_ARGUMENT,
    SSX3_IMAGE_FS_IDENTITY, SSX3_IMAGE_FS_MALFORMED,
    SSX3_IMAGE_FS_RESOURCES, SSX3_IMAGE_FS_NOT_FOUND,
    SSX3_IMAGE_FS_INVALID_ENTRY, SSX3_IMAGE_FS_RANGE,
    SSX3_IMAGE_FS_NATIVE_ERROR, SSX3_IMAGE_FS_BACKING_STATE, SSX3_IMAGE_FS_BUSY
} ssx3_image_fs_code;
typedef struct { ssx3_image_fs_code code; int native_error; } ssx3_image_fs_outcome;
typedef struct {
    uint32_t version, index_qualified;
    const unsigned char *index;
    size_t index_bytes;
    unsigned char image_sha256[32], manifest_sha256[32];
} ssx3_image_fs_prepared;
typedef struct {
    uint64_t fs_generation, media_generation, image_offset, size;
    uint32_t index, directory, attributes;
} ssx3_image_fs_entry;

/* Private source-backed preparation, no guest namespace, token, seek/metadata,
   regular-file or controller admission. Main alone authenticates the producer
   and private index bytes against the retained Xiso.inventory manifest and its
   full SHA256; literal hashes/qualification fields alone are never proof.
   Wire v1: magic "SSX3IDX1"; little-endian u32 version/count; u64 image_bytes/
   partition_base; image SHA256[32], manifest SHA256[32]; u32 root_sector/root_size
   (104 bytes). Each record: u64 sector/size; u32 attributes/path_bytes followed
   by counted ASCII path, no NUL terminator. Entries must be sorted by ASCII
   casefold, globally unique, safe component names and complete directory-parent
   closure. All fields/extents/names/counts/trailing bytes are checked before
   publication; no native XDVDFS byte parser or untrusted generated table.
   Main must keep index immutable during init; init deep-copies it, then owns a
   distinct generation-bound mounted-media lease. Manager remains alive; its
   destroy returns BUSY until FS retirement. Initial optical root close neither
   revokes nor reopens the mounted-media lease. Valid native spans/output slots
   are caller-owned and disjoint from internals. Caller joins all concurrent
   lookup/read calls before destroy; no asynchronous request escapes this API.
   Init out starts NULL; failure preserves it and manager live counts. */
ssx3_image_fs_outcome ssx3_image_fs_init(ssx3_image_fs **out,
    ssx3_startup_file *manager, const ssx3_image_fs_prepared *);
int ssx3_image_fs_is_runtime(const ssx3_image_fs *);
/* Mount actual directory records, without an external index or digest proof.
   Failure may return an unconsumed media owner in *out; retain and destroy it. */
ssx3_image_fs_outcome ssx3_image_fs_init_runtime(ssx3_image_fs **, ssx3_startup_file *);
/* Returned paths are borrowed until mount destruction; copy them for a catalog.
   Runtime digest fields are uncomputed metadata, never media identity. */
ssx3_image_fs_outcome ssx3_image_fs_runtime_info(const ssx3_image_fs *,uint32_t *,uint64_t *,uint64_t *,uint32_t *,ssx3_startup_file_lease_info *);
ssx3_image_fs_outcome ssx3_image_fs_runtime_entry(const ssx3_image_fs *,uint32_t,const unsigned char **,size_t *,ssx3_image_fs_entry *);
/* Relative canonical slash-separated counted ASCII path only; no empty root,
   device/drive alias, backslash, dot traversal, NUL or implicit truncation.
   Exact case spelling is retained privately; lookup casefold is unambiguous.
   Directory/file results remain distinct. Failure preserves output. */
ssx3_image_fs_outcome ssx3_image_fs_lookup(const ssx3_image_fs *,
    const unsigned char *path, size_t path_bytes, ssx3_image_fs_entry *out);
/* Exact same FS/media generation and entry fields required, files only.
   offset/count must wholly fit the file extent before any IO. Zero count at EOF
   is valid. No partial EOF success. Native failure may modify a buffer prefix;
   transferred is exact and native errno retained; a lost/invalid private lease
   or inconsistent backing range returns BACKING_STATE without guest mapping. Entry/range denial preserves
   buffer and transferred. pread does not alter the mount's shared seek offset. */
ssx3_image_fs_outcome ssx3_image_fs_read_at(ssx3_image_fs *,
    const ssx3_image_fs_entry *, uint64_t offset, void *buffer,
    size_t bytes, size_t *transferred);
/* Quiescent owner consumed/NULL once, including native lease-close failure.
   No forced retirement or implicit guest completion. */
ssx3_image_fs_outcome ssx3_image_fs_destroy(ssx3_image_fs **owner);
/* Stable-slot owned views: a mount view holds FS lifetime, a file view binds
   an exact validated non-directory entry. Each owns a separate genuine media
   duplicate, never a diagnostic FD. FS destroy returns BUSY while any is live.
   Caller keeps the acquire slot alive/unchanged and releases through same slot;
   copied/foreign/stale views fail list membership before dereference. Tombstones
   are bounded to4096 per FS lifetime and freed only on quiescent destruction.
   No cross-destroy pointer use. All use/release of one owner is serialized;
   native buffers/outputs remain complete, caller-owned, disjoint from internals.
   File views permit only strictly in-extent reads; image_file owns EOF/clamping.
   Mount views have no byte read grant. Release consumes NULL once even on actual
   Linux close errno; no retry or invented close success. */
ssx3_image_fs_outcome ssx3_image_fs_acquire_mount(ssx3_image_fs *,
    ssx3_image_fs_view **out);
ssx3_image_fs_outcome ssx3_image_fs_acquire_view(ssx3_image_fs *,
    const ssx3_image_fs_entry *, ssx3_image_fs_view **out);
ssx3_image_fs_outcome ssx3_image_fs_view_read_at(ssx3_image_fs *,
    const ssx3_image_fs_view *, uint64_t offset, void *buffer,
    size_t bytes, size_t *transferred);
ssx3_image_fs_outcome ssx3_image_fs_release_view(ssx3_image_fs *,
    ssx3_image_fs_view **owner);
#endif

