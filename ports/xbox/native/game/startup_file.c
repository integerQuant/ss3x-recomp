#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "startup_file.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#if !defined(__linux__)
#error "startup optical provider currently requires the prepared Linux runtime"
#endif
#define GENERATION_MAX UINT32_C(0xfffff)
enum { CONTROL_LEASE = 1, MEDIA_LEASE = 2 };
struct image_lease {
    struct image_lease *next;
    ssx3_startup_file_lease_info info;
    unsigned kind, live;
    int fd;
    void *owner_slot;
};
struct ssx3_startup_file_control { struct image_lease lease; };
struct ssx3_startup_file_media { struct image_lease lease; };
struct ssx3_startup_file {
    pthread_mutex_t mutex;
    ssx3_startup_file_state state;
    struct image_lease *leases;
    unsigned char image_sha256[32];
    unsigned runtime; struct stat identity;
};
static pthread_mutex_t identity_mutex = PTHREAD_MUTEX_INITIALIZER;
static uint32_t next_generation;
static uint64_t next_manager_generation;
static uint64_t reserve_manager_generation(void) {
    uint64_t value = 0;
    pthread_mutex_lock(&identity_mutex);
    if (next_manager_generation != UINT64_MAX) value = ++next_manager_generation;
    pthread_mutex_unlock(&identity_mutex);
    return value;
}
static const unsigned char selected_sha256[32] = {0x89, 0x80, 0xe5, 0xb1, 0xff, 0x87, 0x37, 0x17, 0xd0, 0xa2, 0x37, 0x36, 0x14, 0x5c, 0xdd, 0x1f, 0xdd, 0x70, 0x7d, 0x09, 0xe4, 0x5c, 0x3f, 0xc6, 0x75, 0x5c, 0xfa, 0xad, 0xed, 0x7b, 0x8f, 0x15};
static ssx3_startup_file_outcome outcome(ssx3_startup_file_code code, int error) {
    return (ssx3_startup_file_outcome){code, error};
}
static int valid_span(const void *pointer, size_t bytes) {
    return pointer && bytes <= UINTPTR_MAX - (uintptr_t)pointer;
}
static int overlaps(const void *a, size_t as, const void *b, size_t bs) {
    return (uintptr_t)a < (uintptr_t)b + bs && (uintptr_t)b < (uintptr_t)a + as;
}
static uint32_t reserve_token(void) {
    uint32_t token = 0;
    pthread_mutex_lock(&identity_mutex);
    if (next_generation < GENERATION_MAX)
        token = SSX3_STARTUP_FILE_TOKEN_TAG | (++next_generation << 8) | 1u;
    pthread_mutex_unlock(&identity_mutex);
    return token;
}
static ssx3_startup_file_outcome file_init(ssx3_startup_file **out,
    const ssx3_startup_file_prepared *prepared, int runtime) {
    if (!valid_span(out, sizeof(*out)) || !valid_span(prepared, sizeof(*prepared)) ||
        overlaps(out, sizeof(*out), prepared, sizeof(*prepared)) || *out)
        return outcome(SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0);
    if (prepared->version != SSX3_STARTUP_FILE_XP18_V1 || !prepared->image_bytes ||
        (!runtime && (prepared->mounted_root_qualified != 1 ||
         prepared->image_bytes != SSX3_STARTUP_FILE_IMAGE_BYTES ||
         memcmp(prepared->image_sha256, selected_sha256, sizeof selected_sha256))))
        return outcome(SSX3_STARTUP_FILE_CONTEXT, 0);
    if (prepared->readonly_image_fd < 0) return outcome(SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0);
    struct stat actual;
    if (fstat(prepared->readonly_image_fd, &actual))
        return outcome(SSX3_STARTUP_FILE_NATIVE_ERROR, errno);
    if (!S_ISREG(actual.st_mode) || actual.st_size < 0 ||
        (uint64_t)actual.st_size != prepared->image_bytes)
        return outcome(SSX3_STARTUP_FILE_CONTEXT, 0);
    int flags = fcntl(prepared->readonly_image_fd, F_GETFL);
    if (flags == -1) return outcome(SSX3_STARTUP_FILE_NATIVE_ERROR, errno);
    if ((flags & O_ACCMODE) != O_RDONLY || (flags & (O_APPEND | O_NONBLOCK | O_PATH | O_DIRECT)))
        return outcome(SSX3_STARTUP_FILE_UNSUPPORTED, 0);
    /* Allocate/init all fallible bookkeeping before acquiring the real lease;
       no post-dup allocation can leak a descriptor on constructor rollback. */
    ssx3_startup_file *manager = calloc(1, sizeof(*manager));
    if (!manager) return outcome(SSX3_STARTUP_FILE_RESOURCES, 0);
    int error = pthread_mutex_init(&manager->mutex, NULL);
    if (error) { free(manager); return outcome(SSX3_STARTUP_FILE_RESOURCES, error); }
    uint64_t generation = reserve_manager_generation();
    if (!generation) {
        pthread_mutex_destroy(&manager->mutex); free(manager);
        return outcome(SSX3_STARTUP_FILE_RESOURCES, 0);
    }
    int fd = fcntl(prepared->readonly_image_fd, F_DUPFD_CLOEXEC, 0);
    if (fd == -1) {
        error = errno; pthread_mutex_destroy(&manager->mutex); free(manager);
        return outcome(SSX3_STARTUP_FILE_NATIVE_ERROR, error);
    }
    manager->runtime = runtime; manager->identity = actual;
    manager->state.mounted_image_fd = fd;
    manager->state.object_image_fd = -1;
    manager->state.image_bytes = (uint64_t)actual.st_size;
    memcpy(manager->image_sha256,prepared->image_sha256,sizeof manager->image_sha256);
    manager->state.manager_generation = generation;
    manager->state.media_generation = generation;
    manager->state.volume_references = 1; /* Own mount/root image lease. */
    *out = manager;
    return outcome(SSX3_STARTUP_FILE_OK, 0);
}
ssx3_startup_file_outcome ssx3_startup_file_init(ssx3_startup_file **out,const ssx3_startup_file_prepared *p){return file_init(out,p,0);}
ssx3_startup_file_outcome ssx3_startup_file_init_runtime(ssx3_startup_file **out,const ssx3_startup_file_prepared *p){return file_init(out,p,1);}
static ssx3_startup_file_outcome file_open(ssx3_startup_file *manager,
    const ssx3_startup_file_request *request, ssx3_startup_file_opened *out, int runtime) {
    if (!manager || !valid_span(request, sizeof(*request)) || !valid_span(out, sizeof(*out)) ||
        overlaps(request, sizeof(*request), out, sizeof(*out)))
        return outcome(SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0);
    if (request->desired_access != UINT32_C(0x80100000) ||
        request->mapped_access != UINT32_C(0x120089) || request->caller_share != 1 ||
        request->options != UINT32_C(0x20) || request->related_file_present || request->remaining_name_bytes)
        return outcome(SSX3_STARTUP_FILE_UNSUPPORTED, 0);
    pthread_mutex_lock(&manager->mutex);
    if (runtime ? manager->state.handle_count != 0 : manager->state.ever_opened) {
        pthread_mutex_unlock(&manager->mutex); return outcome(SSX3_STARTUP_FILE_BAD_STATE, 0);
    }
    /* Lock order manager then identity, never reverse. Reserve before dup so
       exhaustion has no acquired FD to roll back; skipped IDs never recur. */
    uint32_t token = reserve_token();
    if (!token) {
        pthread_mutex_unlock(&manager->mutex); return outcome(SSX3_STARTUP_FILE_RESOURCES, 0);
    }
    int fd = fcntl(manager->state.mounted_image_fd, F_DUPFD_CLOEXEC, 0);
    if (fd == -1) {
        int error = errno; pthread_mutex_unlock(&manager->mutex);
        return outcome(SSX3_STARTUP_FILE_NATIVE_ERROR, error);
    }
    manager->state.object_image_fd = fd;
    manager->state.ever_opened = 1; manager->state.handle = token;
    manager->state.object_generation = token;
    manager->state.handle_count = 1; manager->state.volume_open_count = 1;
    manager->state.volume_references = 2 + manager->state.media_leases; /* Own root plus per-open image lease. */
    manager->state.mapped_access = request->mapped_access;
    manager->state.caller_share = request->caller_share; manager->state.internal_share = 0;
    manager->state.read_flag = 2; manager->state.file_flags = UINT32_C(0x25);
    out->handle = token; /* Only after all required native resource effects. */
    pthread_mutex_unlock(&manager->mutex);
    return outcome(SSX3_STARTUP_FILE_OK, 0);
}
ssx3_startup_file_outcome ssx3_startup_file_open(ssx3_startup_file *m,const ssx3_startup_file_request *r,ssx3_startup_file_opened *out){return file_open(m,r,out,0);}
ssx3_startup_file_outcome ssx3_startup_file_open_runtime(ssx3_startup_file *m,const ssx3_startup_file_request *r,ssx3_startup_file_opened *out){return file_open(m,r,out,1);}
int ssx3_startup_file_claim(ssx3_startup_file *m,uint32_t token){
 if(!m)return -1;
 pthread_mutex_lock(&m->mutex);int owned=token&&m->state.handle_count&&m->state.handle==token;pthread_mutex_unlock(&m->mutex);return owned;
}
ssx3_startup_file_outcome ssx3_startup_file_close(ssx3_startup_file *manager, uint32_t handle) {
    if (!manager) return outcome(SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0);
    pthread_mutex_lock(&manager->mutex);
    if (!manager->state.handle_count || manager->state.handle != handle ||
        (handle & UINT32_C(0xf0000000)) != SSX3_STARTUP_FILE_TOKEN_TAG) {
        pthread_mutex_unlock(&manager->mutex); return outcome(SSX3_STARTUP_FILE_INVALID_HANDLE, 0);
    }
    if (manager->state.control_leases) {
        pthread_mutex_unlock(&manager->mutex); return outcome(SSX3_STARTUP_FILE_BUSY, 0);
    }
    int fd = manager->state.object_image_fd;
    manager->state.object_image_fd = -1; manager->state.handle = 0;
    manager->state.object_generation = 0;
    manager->state.handle_count = 0; manager->state.volume_open_count = 0;
    manager->state.volume_references = 1 + manager->state.media_leases;
    manager->state.mapped_access = 0; manager->state.caller_share = 0;
    manager->state.internal_share = 0; manager->state.read_flag = 0; manager->state.file_flags = 0;
    int error = close(fd) == 0 ? 0 : errno;
    pthread_mutex_unlock(&manager->mutex);
    return outcome(error ? SSX3_STARTUP_FILE_NATIVE_ERROR : SSX3_STARTUP_FILE_OK, error);
}
ssx3_startup_file_outcome ssx3_startup_file_get_state(ssx3_startup_file *manager,
    ssx3_startup_file_state *out) {
    if (!manager || !valid_span(out, sizeof(*out))) return outcome(SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0);
    pthread_mutex_lock(&manager->mutex); *out = manager->state; pthread_mutex_unlock(&manager->mutex);
    return outcome(SSX3_STARTUP_FILE_OK, 0);
}
ssx3_startup_file_outcome ssx3_startup_file_destroy(ssx3_startup_file **owner) {
    if (!valid_span(owner, sizeof(*owner)) || !*owner) return outcome(SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0);
    ssx3_startup_file *manager = *owner;
    pthread_mutex_lock(&manager->mutex);
    if (manager->state.control_leases || manager->state.media_leases) {
        pthread_mutex_unlock(&manager->mutex); return outcome(SSX3_STARTUP_FILE_BUSY, 0);
    }
    if (manager->state.handle_count) {
        pthread_mutex_unlock(&manager->mutex); return outcome(SSX3_STARTUP_FILE_BAD_STATE, 0);
    }
    int error = close(manager->state.mounted_image_fd) == 0 ? 0 : errno;
    manager->state.mounted_image_fd = -1; manager->state.volume_references = 0;
    pthread_mutex_unlock(&manager->mutex); pthread_mutex_destroy(&manager->mutex);
    struct image_lease *lease = manager->leases;
    while (lease) { struct image_lease *next = lease->next; free(lease); lease = next; }
    free(manager); *owner = NULL;
    return outcome(error ? SSX3_STARTUP_FILE_NATIVE_ERROR : SSX3_STARTUP_FILE_OK, error);
}

/* Manager mutex protects active grants, generations, FD use and close.
   A consumed native pointer is invalid; all API users join before destruction. */
static struct image_lease *find_lease(ssx3_startup_file *m, const void *key, unsigned kind) {
    for (struct image_lease *p = m->leases; p; p = p->next)
        if ((const void *)p == key && p->kind == kind && p->live) return p;
    return NULL;
}
static ssx3_startup_file_outcome acquire_lease(ssx3_startup_file *m, uint32_t handle,
    unsigned kind, void *out) {
    if (!m || !valid_span(out, sizeof(void *)))
        return outcome(SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0);
    void *old; memcpy(&old, out, sizeof old);
    if (old) return outcome(SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0);
    pthread_mutex_lock(&m->mutex);
    if (kind == CONTROL_LEASE && (!m->state.handle_count || m->state.handle != handle)) {
        pthread_mutex_unlock(&m->mutex); return outcome(SSX3_STARTUP_FILE_INVALID_HANDLE, 0);
    }
    /* Wrappers have the same first member and no trailing fields. */
    struct image_lease *p = calloc(1, kind == CONTROL_LEASE ?
        sizeof(ssx3_startup_file_control) : sizeof(ssx3_startup_file_media));
    if (!p) { pthread_mutex_unlock(&m->mutex); return outcome(SSX3_STARTUP_FILE_RESOURCES, 0); }
    int source = kind == CONTROL_LEASE ? m->state.object_image_fd : m->state.mounted_image_fd;
    p->fd = fcntl(source, F_DUPFD_CLOEXEC, 0);
    if (p->fd == -1) {
        int error = errno; free(p); pthread_mutex_unlock(&m->mutex);
        return outcome(SSX3_STARTUP_FILE_NATIVE_ERROR, error);
    }
    p->info.manager_generation = m->state.manager_generation;
    p->info.object_generation = kind == CONTROL_LEASE ? m->state.object_generation : 0;
    p->info.media_generation = m->state.media_generation;
    p->info.image_bytes = m->state.image_bytes;
    memcpy(p->info.image_sha256, m->image_sha256, 32);
    p->owner_slot = out;
    p->kind = kind; p->live = 1; p->next = m->leases; m->leases = p;
    ++m->state.volume_references;
    if (kind == CONTROL_LEASE) ++m->state.control_leases; else ++m->state.media_leases;
    memcpy(out, &p, sizeof p);
    pthread_mutex_unlock(&m->mutex); return outcome(SSX3_STARTUP_FILE_OK, 0);
}
static ssx3_startup_file_outcome lease_info(ssx3_startup_file *m,
    const void *key, unsigned kind, ssx3_startup_file_lease_info *out) {
    if (!m || !valid_span(out, sizeof(*out))) return outcome(SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0);
    pthread_mutex_lock(&m->mutex);
    struct image_lease *p = find_lease(m, key, kind);
    if (!p) { pthread_mutex_unlock(&m->mutex); return outcome(SSX3_STARTUP_FILE_INVALID_LEASE, 0); }
    *out = p->info;
    pthread_mutex_unlock(&m->mutex); return outcome(SSX3_STARTUP_FILE_OK, 0);
}
static ssx3_startup_file_outcome release_lease(ssx3_startup_file *m, unsigned kind, void *owner) {
    if (!m || !valid_span(owner, sizeof(void *))) return outcome(SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0);
    void *key; memcpy(&key, owner, sizeof key);
    pthread_mutex_lock(&m->mutex);
    struct image_lease *p = find_lease(m, key, kind);
    if (!p) { pthread_mutex_unlock(&m->mutex); return outcome(SSX3_STARTUP_FILE_INVALID_LEASE, 0); }
    if (p->owner_slot != owner) {
        pthread_mutex_unlock(&m->mutex); return outcome(SSX3_STARTUP_FILE_INVALID_LEASE, 0);
    }
    int fd = p->fd; p->fd = -1; p->live = 0;
    struct image_lease **link=&m->leases;
    while (*link && *link!=p) link=&(*link)->next;
    if (!*link) abort();
    *link=p->next;
    if (kind == CONTROL_LEASE) --m->state.control_leases; else --m->state.media_leases;
    --m->state.volume_references;
    void *empty = NULL; memcpy(owner, &empty, sizeof empty);
    int error = close(fd) == 0 ? 0 : errno;
    free(p);
    pthread_mutex_unlock(&m->mutex);
    return outcome(error ? SSX3_STARTUP_FILE_NATIVE_ERROR : SSX3_STARTUP_FILE_OK, error);
}
ssx3_startup_file_outcome ssx3_startup_file_acquire_control(ssx3_startup_file *m,
    uint32_t handle, ssx3_startup_file_control **out) {
    return acquire_lease(m, handle, CONTROL_LEASE, out);
}
ssx3_startup_file_outcome ssx3_startup_file_control_info(ssx3_startup_file *m,
    const ssx3_startup_file_control *lease, ssx3_startup_file_lease_info *out) {
    return lease_info(m, lease, CONTROL_LEASE, out);
}
ssx3_startup_file_outcome ssx3_startup_file_release_control(ssx3_startup_file *m,
    ssx3_startup_file_control **owner) { return release_lease(m, CONTROL_LEASE, owner); }
ssx3_startup_file_outcome ssx3_startup_file_acquire_media(ssx3_startup_file *m,
    ssx3_startup_file_media **out) { return acquire_lease(m, 0, MEDIA_LEASE, out); }
ssx3_startup_file_outcome ssx3_startup_file_media_info(ssx3_startup_file *m,
    const ssx3_startup_file_media *lease, ssx3_startup_file_lease_info *out) {
    return lease_info(m, lease, MEDIA_LEASE, out);
}
ssx3_startup_file_outcome ssx3_startup_file_release_media(ssx3_startup_file *m,
    ssx3_startup_file_media **owner) { return release_lease(m, MEDIA_LEASE, owner); }
static int same_media(const struct stat *a,const struct stat *b){return a->st_dev==b->st_dev && a->st_ino==b->st_ino && a->st_size==b->st_size && a->st_mtim.tv_sec==b->st_mtim.tv_sec && a->st_mtim.tv_nsec==b->st_mtim.tv_nsec && a->st_ctim.tv_sec==b->st_ctim.tv_sec && a->st_ctim.tv_nsec==b->st_ctim.tv_nsec;}
ssx3_startup_file_outcome ssx3_startup_file_media_read_at(ssx3_startup_file *m,
    const ssx3_startup_file_media *key, uint64_t offset, void *buffer,
    size_t bytes, size_t *transferred) {
    if (!m || !valid_span(transferred, sizeof(*transferred)) ||
        (bytes && !valid_span(buffer, bytes)) ||
        (bytes && overlaps(buffer, bytes, transferred, sizeof(*transferred))))
        return outcome(SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0);
    pthread_mutex_lock(&m->mutex);
    struct image_lease *p = find_lease(m, key, MEDIA_LEASE);
    if (!p) { pthread_mutex_unlock(&m->mutex); return outcome(SSX3_STARTUP_FILE_INVALID_LEASE, 0); }
    if (offset > p->info.image_bytes || bytes > p->info.image_bytes - offset ||
        offset > INT64_MAX || bytes > SSIZE_MAX) {
        pthread_mutex_unlock(&m->mutex); return outcome(SSX3_STARTUP_FILE_RANGE, 0);
    }
    struct stat before,after;
    if(m->runtime && fstat(p->fd,&before)){int e=errno;pthread_mutex_unlock(&m->mutex);return outcome(SSX3_STARTUP_FILE_NATIVE_ERROR,e);}
    if(m->runtime && !same_media(&m->identity,&before)){pthread_mutex_unlock(&m->mutex);return outcome(SSX3_STARTUP_FILE_CONTEXT,0);}
    size_t done = 0; int error = 0;
    while (done < bytes) {
        ssize_t got = pread(p->fd, (unsigned char *)buffer + done, bytes - done, (off_t)(offset + done));
        if (got > 0) done += (size_t)got;
        else if (got < 0 && errno == EINTR) continue;
        else { error = got < 0 ? errno : EIO; break; }
    }
    *transferred = done;
    if(m->runtime && !error && fstat(p->fd,&after))error=errno;
    if(m->runtime && !error && !same_media(&m->identity,&after)){pthread_mutex_unlock(&m->mutex);return outcome(SSX3_STARTUP_FILE_CONTEXT,0);}
    pthread_mutex_unlock(&m->mutex);
    return outcome(error ? SSX3_STARTUP_FILE_NATIVE_ERROR : SSX3_STARTUP_FILE_OK, error);
}

int ssx3_startup_file_is_runtime(const ssx3_startup_file *m){return m && m->runtime;}
