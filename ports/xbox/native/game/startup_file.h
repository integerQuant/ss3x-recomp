#ifndef SSX3_STARTUP_FILE_H
#define SSX3_STARTUP_FILE_H
#include <stdint.h>
#include <stddef.h>
#define SSX3_STARTUP_FILE_XP18_V1 UINT32_C(1)
#define SSX3_STARTUP_FILE_IMAGE_BYTES UINT64_C(2102525952)
#define SSX3_STARTUP_FILE_TOKEN_TAG UINT32_C(0xc0000000)
#ifdef _WIN32
typedef struct ssx3_media_reader *ssx3_media_handle;
#else
typedef int ssx3_media_handle;
#endif
typedef struct ssx3_startup_file ssx3_startup_file;
typedef struct ssx3_startup_file_control ssx3_startup_file_control;
typedef struct ssx3_startup_file_media ssx3_startup_file_media;
typedef struct {
    uint64_t manager_generation, object_generation, media_generation, image_bytes;
    unsigned char image_sha256[32];
} ssx3_startup_file_lease_info;
/* Private native outcomes, never generic guest NTSTATUS/error mappings. */
typedef enum {
    SSX3_STARTUP_FILE_OK = 0,
    SSX3_STARTUP_FILE_INVALID_ARGUMENT,
    SSX3_STARTUP_FILE_UNSUPPORTED,
    SSX3_STARTUP_FILE_CONTEXT,
    SSX3_STARTUP_FILE_INVALID_HANDLE,
    SSX3_STARTUP_FILE_BAD_STATE,
    SSX3_STARTUP_FILE_RESOURCES,
    SSX3_STARTUP_FILE_NATIVE_ERROR,
    SSX3_STARTUP_FILE_BUSY,
    SSX3_STARTUP_FILE_INVALID_LEASE,
    SSX3_STARTUP_FILE_RANGE
} ssx3_startup_file_code;
typedef struct { ssx3_startup_file_code code; int native_error; } ssx3_startup_file_outcome;
typedef struct {
    uint32_t version, mounted_root_qualified;
    ssx3_media_handle readonly_image_fd;
    uint64_t image_bytes;
    unsigned char image_sha256[32];
} ssx3_startup_file_prepared;
typedef struct {
    uint32_t desired_access, mapped_access, caller_share, options;
    uint32_t related_file_present, remaining_name_bytes;
} ssx3_startup_file_request;
typedef struct { uint32_t handle; } ssx3_startup_file_opened;
typedef struct {
    uint32_t ever_opened, handle, handle_count, volume_open_count, volume_references;
    uint32_t mapped_access, caller_share, internal_share, read_flag, file_flags;
    uint64_t image_bytes;
    uint64_t manager_generation, object_generation, media_generation;
    uint32_t control_leases, media_leases;
    /* Non-owning diagnostics only: no close/seek/flag changes/native I/O. A
       descriptor number may recur after close; never retain as a capability. */
    ssx3_media_handle mounted_image_fd, object_image_fd;
} ssx3_startup_file_state;

/* Bounded genuine mounted read-only optical-volume domain for the separately
   qualified XP18 initial "\Device\CdRom0" root open. NOT a regular-file,
   directory, namespace, sector/controller or guest-ABI provider. Main validates
   the complete FD SHA256/size against the selected XISO and qualifies existing
   mounted-root/profile/owner/closed APC-wait context before making this trusted
   native capability. Merely filling hash/qualification fields is not proof.
   Caller must not forge it. FD is an immutable read-only image container;
   complete bytes stay immutable while mounted/object leases exist. Caller keeps
   prepared FD alive/unchanged through init; after init our own mount duplicate
   survives caller close. No image read/hash or physical mounting occurs here.
   Main alone qualifies guest frame/OA12/STRING8/count14/capacity15/inputs/output
   spans/prefix/order and publishes original handle4, Information4, Status4.
   Only successful native open after real object acquisition supports status0,
   Information1; all private failures require explicit adapter denial, not guessed
   guest NTSTATUS or invented zero outputs. No captured pointer/handle/refcount
   or FileObject72/kernel/APC/IRP/event bytes are exposed or copied.

   Native structs/output slots must be complete, valid, caller-owned and
   disjoint from manager internals. Numeric wrap/alias checks are not a guest
   writable-span grant. Bindings/manager remain alive during calls. Operations
   serialize using an owned mutex; caller serializes quiescent destruction
   against all API use. No borrowed object FD grants, async, waiting,
   forced destruction, reopen, cancellation or DeviceControl API exists. */
/* out starts NULL; failure preserves it and prepared caller FD. On success we
   own a real CLOEXEC duplicate as mounted image/root reference (native count1). */
ssx3_startup_file_outcome ssx3_startup_file_init(ssx3_startup_file **out,
    const ssx3_startup_file_prepared *);
/* Exact mapped120089/caller80100000/share1/options20, RelatedNULL/Remaining0.
   One successful open per manager: internalShare0/readFlag2/fileFlags25 are
   metadata-only root-volume source projections. Reserve a unique nonwrapping optical token, acquire a second real image FD
   duplicate before publication, then owned FCB ref/open
   counters/object relation. No original initial count is assumed. Output is
   touched only on success; all failure paths leave manager/resources unchanged
   (private global token IDs may be reserved/skipped, never reused). */
ssx3_startup_file_outcome ssx3_startup_file_open(ssx3_startup_file *,
    const ssx3_startup_file_request *,ssx3_startup_file_opened *);
/* A retained control lease returns BUSY unchanged. Exact live token only; revoke object and decrement owned counts, then perform
   actual object-lease close once. Mount/root lease survives. Native close error
   returns NATIVE_ERROR/actual errno, never fabricated success; token remains
   revoked. Prepared Linux closes on EINTR: no retry or rollback of that close. */
ssx3_startup_file_outcome ssx3_startup_file_close(ssx3_startup_file *,uint32_t handle);
ssx3_startup_file_outcome ssx3_startup_file_get_state(ssx3_startup_file *,ssx3_startup_file_state *);
/* Retained leases return BUSY unchanged; a live object returns BAD_STATE unchanged. After quiescence/no open object,
   close real mounted lease once, consume manager and NULL caller slot even on
   native close error (reported actual errno); never retry that consumed owner. */
ssx3_startup_file_outcome ssx3_startup_file_destroy(ssx3_startup_file **);
/* Native dormant ownership preparation only: no guest DeviceControl, sector,
   namespace or ordinary-file grant. Acquire requires an exact live optical
   token, allocates a real CLOEXEC duplicate, and binds manager/object/media
   generations. Output starts NULL and failures leave it and live counts intact.
   C3 holds control through queue/sense/result consumption and retirement. No
   raw FD or byte-read operation is available on a control lease.
   Acquire binds authority to the exact stable output-slot address. Caller keeps
   that slot alive/unchanged until release and serializes use/release; ownership
   cannot move or be copied. Release must use that exact slot.
   Operations validate active membership before dereferencing a presented lease.
   Consumed lease pointers are invalid, and no API users may retain them after
   release or manager destruction. Successful release consumes/NULLs owner once,
   also on native close error; Linux close is never retried. Destroy cannot
   consume retained leases. */
ssx3_startup_file_outcome ssx3_startup_file_acquire_control(ssx3_startup_file *,
    uint32_t handle, ssx3_startup_file_control **out);
ssx3_startup_file_outcome ssx3_startup_file_control_info(ssx3_startup_file *,
    const ssx3_startup_file_control *, ssx3_startup_file_lease_info *);
ssx3_startup_file_outcome ssx3_startup_file_release_control(ssx3_startup_file *,
    ssx3_startup_file_control **owner);
/* Separate private mounted-media ownership for image_fs. It survives closing
   the once-open optical object. No object/guest token adopts this capability.
   read uses pread on the owned FD, validates the whole immutable image range
   before IO, and never changes shared seek position. On short/error reads the
   buffer may contain a prefix, returned byte count is exact, and success is not
   fabricated. Main authenticates immutable backing; this is not a hash check. */
ssx3_startup_file_outcome ssx3_startup_file_acquire_media(ssx3_startup_file *,
    ssx3_startup_file_media **out);
ssx3_startup_file_outcome ssx3_startup_file_media_info(ssx3_startup_file *,
    const ssx3_startup_file_media *, ssx3_startup_file_lease_info *);
ssx3_startup_file_outcome ssx3_startup_file_media_read_at(ssx3_startup_file *,
    const ssx3_startup_file_media *, uint64_t offset, void *buffer,
    size_t bytes, size_t *transferred);
ssx3_startup_file_outcome ssx3_startup_file_release_media(ssx3_startup_file *,
    ssx3_startup_file_media **owner);
int ssx3_startup_file_is_runtime(const ssx3_startup_file *);
ssx3_startup_file_outcome ssx3_startup_file_init_runtime(ssx3_startup_file **,const ssx3_startup_file_prepared *);
ssx3_startup_file_outcome ssx3_startup_file_open_runtime(ssx3_startup_file *,const ssx3_startup_file_request *,ssx3_startup_file_opened *);
int ssx3_startup_file_claim(ssx3_startup_file *,uint32_t);
#endif
