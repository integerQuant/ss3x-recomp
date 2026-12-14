#include "media/image_fs.h"
#include "media/package.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#define MAX_PATH_BYTES (128u * 256u - 1u)
#define MAX_DIRECTORY_BYTES (16u * 1024u * 1024u)
struct entry {
    const unsigned char *path;
    size_t path_bytes;
    uint64_t offset, size;
    uint32_t attributes;
};
struct ssx3_image_fs_view {
    struct ssx3_image_fs_view *next;
    ssx3_image_fs_view **owner_slot;
    ssx3_startup_file_media *media;
    ssx3_image_fs_entry entry;
    unsigned live, file;
};
struct ssx3_image_fs {
    pthread_mutex_t mutex;
    unsigned mutex_ready, active_views, view_allocations, runtime;
    ssx3_image_fs_view *views;
    ssx3_startup_file *manager;
    ssx3_startup_file_media *media;
    ssx3_startup_file_lease_info info;
    uint64_t generation, runtime_base;
    uint32_t runtime_root, runtime_root_bytes;
    uint32_t count;
    unsigned char *wire;
    struct entry *entries;
};
static pthread_mutex_t identity_mutex = PTHREAD_MUTEX_INITIALIZER;
static uint64_t next_generation;
static ssx3_image_fs_outcome result(ssx3_image_fs_code code, int error) {
    return (ssx3_image_fs_outcome){code, error};
}
static int span(const void *p, size_t n) { return p && n <= UINTPTR_MAX - (uintptr_t)p; }
static int overlap(const void *a, size_t an, const void *b, size_t bn) {
    return (uintptr_t)a < (uintptr_t)b + bn && (uintptr_t)b < (uintptr_t)a + an;
}
static uint32_t u32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static uint64_t u64(const unsigned char *p) { return u32(p) | (uint64_t)u32(p + 4) << 32; }
static unsigned char lower(unsigned char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int compare(const unsigned char *a, size_t an, const unsigned char *b, size_t bn) {
    size_t n = an < bn ? an : bn;
    for (size_t i = 0; i < n; ++i)
        if (lower(a[i]) != lower(b[i])) return lower(a[i]) < lower(b[i]) ? -1 : 1;
    return an == bn ? 0 : an < bn ? -1 : 1;
}
static int literal(const unsigned char *p, size_t n, const char *s) {
    return compare(p, n, (const unsigned char *)s, strlen(s)) == 0;
}
static int safe_component(const unsigned char *p, size_t n) {
    if (!n || n > 255 || p[n - 1] == '.' || p[n - 1] == ' ' ||
        (n == 1 && p[0] == '.') || (n == 2 && p[0] == '.' && p[1] == '.')) return 0;
    size_t stem = n;
    for (size_t i = 0; i < n; ++i) {
        if (p[i] < 32 || p[i] >= 127 || strchr("<>:\"/\\|?*", p[i])) return 0;
        if (p[i] == '.' && stem == n) stem = i;
    }
    while (stem && (p[stem - 1] == '.' || p[stem - 1] == ' ')) --stem;
    if (literal(p, stem, "CON") || literal(p, stem, "PRN") ||
        literal(p, stem, "AUX") || literal(p, stem, "NUL")) return 0;
    if (stem == 4 && p[3] >= '1' && p[3] <= '9' &&
        (literal(p, 3, "COM") || literal(p, 3, "LPT"))) return 0;
    return 1;
}
static int safe_path(const unsigned char *p, size_t n) {
    if (!n || n > MAX_PATH_BYTES) return 0;
    size_t start = 0; unsigned depth = 0;
    for (size_t i = 0; i <= n; ++i) {
        if (i == n || p[i] == '/') {
            if (++depth > 128 || !safe_component(p + start, i - start)) return 0;
            start = i + 1;
        }
    }
    return 1;
}
static int extent(uint64_t base, uint64_t sector, uint64_t size, uint64_t image, uint64_t *out) {
    if (sector > UINT32_MAX || size > UINT32_MAX || base > image ||
        sector > (UINT64_MAX - base) / 2048) return 0;
    uint64_t offset = base + sector * 2048;
    if (offset > image || size > image - offset) return 0;
    *out = offset; return 1;
}
static uint32_t find(const ssx3_image_fs *fs, const unsigned char *p, size_t n) {
    uint32_t lo = 0, hi = fs->count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        const struct entry *e = &fs->entries[mid];
        int order = compare(e->path, e->path_bytes, p, n);
        if (order < 0) lo = mid + 1; else hi = mid;
    }
    return lo < fs->count && !compare(fs->entries[lo].path, fs->entries[lo].path_bytes, p, n) ?
        lo : UINT32_MAX;
}
static void free_index(ssx3_image_fs *fs) {
    ssx3_image_fs_view *v = fs->views;
    while (v) { ssx3_image_fs_view *next = v->next; free(v); v = next; }
    if (fs->mutex_ready) pthread_mutex_destroy(&fs->mutex);
    if (fs->runtime) for (uint32_t i=0;i<fs->count;i++) free((void *)fs->entries[i].path);
    free(fs->entries); free(fs->wire); free(fs);
}
ssx3_image_fs_outcome ssx3_image_fs_init(ssx3_image_fs **out, ssx3_startup_file *manager,
    const ssx3_image_fs_prepared *p) {
    if (!manager || !span(out, sizeof(*out)) || !span(p, sizeof(*p)) ||
        overlap(out, sizeof(*out), p, sizeof(*p)) || *out ||
        !span(p->index, p->index_bytes) || overlap(out, sizeof(*out), p->index, p->index_bytes))
        return result(SSX3_IMAGE_FS_INVALID_ARGUMENT, 0);
    if (p->version != 1 || p->index_qualified != 1) return result(SSX3_IMAGE_FS_IDENTITY, 0);
    if (p->index_bytes < 104 || p->index_bytes > SSX3_IMAGE_FS_MAX_INDEX_BYTES)
        return result(SSX3_IMAGE_FS_MALFORMED, 0);
    /* Copy once before parsing so every check and stored field sees the same
       immutable bytes. Authentication of these exact bytes belongs to main. */
    ssx3_image_fs *fs = calloc(1, sizeof(*fs));
    if (!fs) return result(SSX3_IMAGE_FS_RESOURCES, 0);
    int lock_error = pthread_mutex_init(&fs->mutex, NULL);
    if (lock_error) { free_index(fs); return result(SSX3_IMAGE_FS_RESOURCES, lock_error); }
    fs->mutex_ready = 1;
    fs->wire = malloc(p->index_bytes);
    if (!fs->wire) { free_index(fs); return result(SSX3_IMAGE_FS_RESOURCES, 0); }
    memcpy(fs->wire, p->index, p->index_bytes);
    const unsigned char *wire = fs->wire;
    if (memcmp(wire, "SSX3IDX1", 8) || u32(wire + 8) != 1) goto malformed;
    uint64_t image = u64(wire + 16), base = u64(wire + 24), root_offset;
    if (memcmp(wire + 32, p->image_sha256, 32) ||
        memcmp(wire + 64, p->manifest_sha256, 32)) {
        free_index(fs); return result(SSX3_IMAGE_FS_IDENTITY, 0);
    }
    fs->count = u32(wire + 12);
    if (fs->count > SSX3_IMAGE_FS_MAX_ENTRIES ||
        fs->count > (p->index_bytes - 104) / 25 || base % 2048 ||
        u32(wire + 100) > MAX_DIRECTORY_BYTES ||
        !extent(base, u32(wire + 96), u32(wire + 100), image, &root_offset)) goto malformed;
    if (fs->count) {
        fs->entries = calloc(fs->count, sizeof(*fs->entries));
        if (!fs->entries) { free_index(fs); return result(SSX3_IMAGE_FS_RESOURCES, 0); }
    }
    size_t cursor = 104;
    for (uint32_t i = 0; i < fs->count; ++i) {
        if (p->index_bytes - cursor < 24) goto malformed;
        const unsigned char *r = wire + cursor;
        uint32_t attrs = u32(r + 16), n = u32(r + 20);
        cursor += 24;
        if (n > p->index_bytes - cursor || !safe_path(wire + cursor, n) || attrs > 255 ||
            ((attrs & 0x10) && u64(r + 8) > MAX_DIRECTORY_BYTES)) goto malformed;
        struct entry *e = &fs->entries[i];
        e->path = wire + cursor; e->path_bytes = n; e->size = u64(r + 8); e->attributes = attrs;
        if (!extent(base, u64(r), e->size, image, &e->offset)) goto malformed;
        if (i && compare(fs->entries[i - 1].path, fs->entries[i - 1].path_bytes, e->path, n) >= 0)
            goto malformed;
        cursor += n;
    }
    if (cursor != p->index_bytes) goto malformed;
    for (uint32_t i = 0; i < fs->count; ++i) {
        const struct entry *e = &fs->entries[i];
        size_t parent = e->path_bytes;
        while (parent && e->path[parent - 1] != '/') --parent;
        if (parent) {
            uint32_t found = find(fs, e->path, parent - 1);
            if (found == UINT32_MAX || !(fs->entries[found].attributes & 0x10)) goto malformed;
        }
    }
    pthread_mutex_lock(&identity_mutex);
    if (next_generation != UINT64_MAX) fs->generation = ++next_generation;
    pthread_mutex_unlock(&identity_mutex);
    if (!fs->generation) { free_index(fs); return result(SSX3_IMAGE_FS_RESOURCES, 0); }
    ssx3_startup_file_outcome got = ssx3_startup_file_acquire_media(manager, &fs->media);
    if (got.code != SSX3_STARTUP_FILE_OK) {
        free_index(fs); return result(got.code == SSX3_STARTUP_FILE_NATIVE_ERROR ?
            SSX3_IMAGE_FS_NATIVE_ERROR : SSX3_IMAGE_FS_RESOURCES, got.native_error);
    }
    got = ssx3_startup_file_media_info(manager, fs->media, &fs->info);
    if (got.code != SSX3_STARTUP_FILE_OK || fs->info.image_bytes != image ||
        memcmp(fs->info.image_sha256, wire + 32, 32)) {
        ssx3_startup_file_outcome released = ssx3_startup_file_release_media(manager, &fs->media);
        free_index(fs);
        return result(released.code == SSX3_STARTUP_FILE_NATIVE_ERROR ?
            SSX3_IMAGE_FS_NATIVE_ERROR : SSX3_IMAGE_FS_IDENTITY, released.native_error);
    }
    fs->manager = manager; *out = fs; return result(SSX3_IMAGE_FS_OK, 0);
malformed:
    free_index(fs); return result(SSX3_IMAGE_FS_MALFORMED, 0);
}
ssx3_image_fs_outcome ssx3_image_fs_lookup(const ssx3_image_fs *fs,
    const unsigned char *path, size_t bytes, ssx3_image_fs_entry *out) {
    if (!fs || !span(path, bytes) || !span(out, sizeof(*out)) ||
        overlap(path, bytes, out, sizeof(*out))) return result(SSX3_IMAGE_FS_INVALID_ARGUMENT, 0);
    if (!fs->runtime && !safe_path(path, bytes)) return result(SSX3_IMAGE_FS_MALFORMED, 0);
    if (fs->runtime) { if(!bytes || bytes>MAX_PATH_BYTES) return result(SSX3_IMAGE_FS_MALFORMED,0); size_t start=0; for(size_t k=0;k<=bytes;k++){ if(k==bytes || path[k]=='/'){size_t n=k-start;if(!n || (n==1 && path[start]=='.') || (n==2 && path[start]=='.' && path[start+1]=='.'))return result(SSX3_IMAGE_FS_MALFORMED,0);start=k+1;}else {unsigned char ch=path[k];if(ch<32 || ch>=127 || ch=='\\')return result(SSX3_IMAGE_FS_MALFORMED,0);} } }
    uint32_t index = find(fs, path, bytes);
    if (index == UINT32_MAX) return result(SSX3_IMAGE_FS_NOT_FOUND, 0);
    const struct entry *e = &fs->entries[index];
    *out = (ssx3_image_fs_entry){fs->generation, fs->info.media_generation,
        e->offset, e->size, index, !!(e->attributes & 0x10), e->attributes};
    return result(SSX3_IMAGE_FS_OK, 0);
}
ssx3_image_fs_outcome ssx3_image_fs_read_at(ssx3_image_fs *fs, const ssx3_image_fs_entry *entry,
    uint64_t offset, void *buffer, size_t bytes, size_t *transferred) {
    if (!fs || !span(entry, sizeof(*entry)) || !span(transferred, sizeof(*transferred)) ||
        (bytes && !span(buffer, bytes)) ||
        overlap(entry, sizeof(*entry), transferred, sizeof(*transferred)) ||
        (bytes && (overlap(buffer, bytes, entry, sizeof(*entry)) ||
                   overlap(buffer, bytes, transferred, sizeof(*transferred)))))
        return result(SSX3_IMAGE_FS_INVALID_ARGUMENT, 0);
    if (entry->fs_generation != fs->generation || entry->media_generation != fs->info.media_generation ||
        entry->index >= fs->count) return result(SSX3_IMAGE_FS_INVALID_ENTRY, 0);
    const struct entry *e = &fs->entries[entry->index];
    if (entry->directory || (e->attributes & 0x10) || entry->attributes != e->attributes ||
        entry->image_offset != e->offset || entry->size != e->size)
        return result(SSX3_IMAGE_FS_INVALID_ENTRY, 0);
    if (offset > e->size || bytes > e->size - offset) return result(SSX3_IMAGE_FS_RANGE, 0);
    ssx3_startup_file_outcome got = ssx3_startup_file_media_read_at(fs->manager, fs->media,
        e->offset + offset, buffer, bytes, transferred);
    return result(got.code == SSX3_STARTUP_FILE_OK ? SSX3_IMAGE_FS_OK :
        got.code == SSX3_STARTUP_FILE_NATIVE_ERROR ? SSX3_IMAGE_FS_NATIVE_ERROR :
        SSX3_IMAGE_FS_BACKING_STATE, got.native_error);
}
ssx3_image_fs_outcome ssx3_image_fs_destroy(ssx3_image_fs **owner) {
    if (!span(owner, sizeof(*owner)) || !*owner) return result(SSX3_IMAGE_FS_INVALID_ARGUMENT, 0);
    ssx3_image_fs *fs = *owner;
    pthread_mutex_lock(&fs->mutex);
    if (fs->active_views) {
        pthread_mutex_unlock(&fs->mutex); return result(SSX3_IMAGE_FS_BUSY, 0);
    }
    pthread_mutex_unlock(&fs->mutex);
    ssx3_startup_file_outcome got = ssx3_startup_file_release_media(fs->manager, &fs->media);
    if (fs->media) return result(SSX3_IMAGE_FS_NATIVE_ERROR, got.native_error);
    free_index(fs); *owner = NULL;
    return result(got.code == SSX3_STARTUP_FILE_OK ? SSX3_IMAGE_FS_OK :
        SSX3_IMAGE_FS_NATIVE_ERROR, got.native_error);
}


static int valid_file_entry(const ssx3_image_fs *fs, const ssx3_image_fs_entry *e) {
    if (e->fs_generation != fs->generation || e->media_generation != fs->info.media_generation ||
        e->index >= fs->count || e->directory) return 0;
    const struct entry *r = &fs->entries[e->index];
    return !(r->attributes & 0x10) && e->image_offset == r->offset &&
        e->size == r->size && e->attributes == r->attributes;
}
static ssx3_image_fs_view *find_view(ssx3_image_fs *fs, const ssx3_image_fs_view *key) {
    for (ssx3_image_fs_view *v = fs->views; v; v = v->next)
        if (v == key && v->live) return v;
    return NULL;
}
static ssx3_image_fs_outcome acquire_view(ssx3_image_fs *fs, const ssx3_image_fs_entry *e,
    ssx3_image_fs_view **out) {
    if (!fs || !span(out, sizeof(*out)) || *out ||
        (e && (!span(e, sizeof(*e)) || overlap(out, sizeof(*out), e, sizeof(*e)))))
        return result(SSX3_IMAGE_FS_INVALID_ARGUMENT, 0);
    if (e && !valid_file_entry(fs, e)) return result(SSX3_IMAGE_FS_INVALID_ENTRY, 0);
    pthread_mutex_lock(&fs->mutex);
    if (fs->view_allocations >= 4096) {
        pthread_mutex_unlock(&fs->mutex); return result(SSX3_IMAGE_FS_RESOURCES, 0);
    }
    ssx3_image_fs_view *v = calloc(1, sizeof(*v));
    if (!v) { pthread_mutex_unlock(&fs->mutex); return result(SSX3_IMAGE_FS_RESOURCES, 0); }
    ssx3_startup_file_outcome got = ssx3_startup_file_acquire_media(fs->manager, &v->media);
    if (got.code != SSX3_STARTUP_FILE_OK) {
        free(v); pthread_mutex_unlock(&fs->mutex);
        return result(got.code == SSX3_STARTUP_FILE_NATIVE_ERROR ?
            SSX3_IMAGE_FS_NATIVE_ERROR : SSX3_IMAGE_FS_RESOURCES, got.native_error);
    }
    /* The immutable mount never changes generation; all duplicates derive from
       the same owned selected backing. A view keeps this FS and media alive. */
    if (e) { v->entry = *e; v->file = 1; }
    v->owner_slot = out; v->live = 1; v->next = fs->views; fs->views = v;
    ++fs->view_allocations; ++fs->active_views; *out = v;
    pthread_mutex_unlock(&fs->mutex); return result(SSX3_IMAGE_FS_OK, 0);
}
ssx3_image_fs_outcome ssx3_image_fs_acquire_mount(ssx3_image_fs *fs, ssx3_image_fs_view **out) {
    return acquire_view(fs, NULL, out);
}
ssx3_image_fs_outcome ssx3_image_fs_acquire_view(ssx3_image_fs *fs,
    const ssx3_image_fs_entry *e, ssx3_image_fs_view **out) {
    if (!e) return result(SSX3_IMAGE_FS_INVALID_ARGUMENT, 0);
    return acquire_view(fs, e, out);
}
ssx3_image_fs_outcome ssx3_image_fs_view_read_at(ssx3_image_fs *fs, const ssx3_image_fs_view *key,
    uint64_t offset, void *buffer, size_t bytes, size_t *transferred) {
    if (!fs || !span(transferred, sizeof(*transferred)) || (bytes && !span(buffer, bytes)) ||
        (bytes && overlap(buffer, bytes, transferred, sizeof(*transferred))))
        return result(SSX3_IMAGE_FS_INVALID_ARGUMENT, 0);
    pthread_mutex_lock(&fs->mutex);
    ssx3_image_fs_view *v = find_view(fs, key);
    if (!v || !v->file) {
        pthread_mutex_unlock(&fs->mutex); return result(SSX3_IMAGE_FS_INVALID_ENTRY, 0);
    }
    if (offset > v->entry.size || bytes > v->entry.size - offset) {
        pthread_mutex_unlock(&fs->mutex); return result(SSX3_IMAGE_FS_RANGE, 0);
    }
    ssx3_startup_file_outcome got = ssx3_startup_file_media_read_at(fs->manager, v->media,
        v->entry.image_offset + offset, buffer, bytes, transferred);
    pthread_mutex_unlock(&fs->mutex);
    return result(got.code == SSX3_STARTUP_FILE_OK ? SSX3_IMAGE_FS_OK :
        got.code == SSX3_STARTUP_FILE_NATIVE_ERROR ? SSX3_IMAGE_FS_NATIVE_ERROR :
        SSX3_IMAGE_FS_BACKING_STATE, got.native_error);
}
ssx3_image_fs_outcome ssx3_image_fs_release_view(ssx3_image_fs *fs, ssx3_image_fs_view **owner) {
    if (!fs || !span(owner, sizeof(*owner))) return result(SSX3_IMAGE_FS_INVALID_ARGUMENT, 0);
    pthread_mutex_lock(&fs->mutex);
    ssx3_image_fs_view *v = find_view(fs, *owner);
    if (!v || v->owner_slot != owner) {
        pthread_mutex_unlock(&fs->mutex); return result(SSX3_IMAGE_FS_INVALID_ENTRY, 0);
    }
    ssx3_startup_file_outcome got = ssx3_startup_file_release_media(fs->manager, &v->media);
    if (v->media) { pthread_mutex_unlock(&fs->mutex); return result(SSX3_IMAGE_FS_BACKING_STATE, 0); }
    v->live = 0; --fs->active_views; *owner = NULL;
    if (fs->runtime) {
        ssx3_image_fs_view **link = &fs->views;
        while (*link && *link != v) link = &(*link)->next;
        if (!*link) abort();
        *link = v->next; --fs->view_allocations; free(v);
    }
    pthread_mutex_unlock(&fs->mutex);
    return result(got.code == SSX3_STARTUP_FILE_OK ? SSX3_IMAGE_FS_OK :
        SSX3_IMAGE_FS_NATIVE_ERROR, got.native_error);
}

/* Runtime catalog is built from directory records on the retained medium. */
static int runtime_entry_order(const void *a, const void *b) {
 const struct entry *x=a,*y=b; return compare(x->path,x->path_bytes,y->path,y->path_bytes);
}
static ssx3_image_fs_outcome runtime_read(ssx3_image_fs *fs,uint64_t off,void *p,size_t n) {
 size_t done=0; ssx3_startup_file_outcome r=ssx3_startup_file_media_read_at(fs->manager,fs->media,off,p,n,&done);
 if(r.code==SSX3_STARTUP_FILE_OK && done==n)return result(SSX3_IMAGE_FS_OK,0);
 return result(r.code==SSX3_STARTUP_FILE_NATIVE_ERROR?SSX3_IMAGE_FS_NATIVE_ERROR:SSX3_IMAGE_FS_BACKING_STATE,r.native_error);
}

struct runtime_walk { ssx3_image_fs *fs; uint64_t base; size_t capacity, dirs; uint64_t *seen; };
static ssx3_image_fs_outcome runtime_dir(struct runtime_walk *w,uint32_t sector,uint32_t size,const unsigned char *prefix,size_t plen,unsigned depth) {
 ssx3_image_fs *fs=w->fs; uint64_t off;
 if(depth>128 || size>MAX_DIRECTORY_BYTES || !extent(w->base,sector,size,fs->info.image_bytes,&off)) return result(SSX3_IMAGE_FS_MALFORMED,0);
 if(!size)return result(SSX3_IMAGE_FS_OK,0);
 for(size_t i=0;i<w->dirs;i++)if(w->seen[i]==off)return result(SSX3_IMAGE_FS_MALFORMED,0);
 if(w->dirs>=SSX3_IMAGE_FS_MAX_ENTRIES)return result(SSX3_IMAGE_FS_RESOURCES,0);
 uint64_t *seen=realloc(w->seen,(w->dirs+1)*sizeof(*seen)); if(!seen)return result(SSX3_IMAGE_FS_RESOURCES,0); w->seen=seen; w->seen[w->dirs++]=off;
 unsigned char *buf=malloc(size),*visited=calloc(size,1); uint32_t *stack=malloc(((size_t)size/4+1)*sizeof(*stack));
 if(!buf||!visited||!stack){free(buf);free(visited);free(stack);return result(SSX3_IMAGE_FS_RESOURCES,0);}
 ssx3_image_fs_outcome r=runtime_read(fs,off,buf,size); if(r.code)goto done;
 unsigned allzero=1,allff=1; for(size_t i=0;i<size;i++){allzero &= buf[i]==0; allff &= buf[i]==0xff;}
 if(allzero||allff)goto done;
 if(size<14){r=result(SSX3_IMAGE_FS_MALFORMED,0);goto done;}
 size_t sp=0; stack[sp++]=0;
 while(sp){
  uint32_t at=stack[--sp]; if(at>size || size-at<14 || visited[at]){r=result(SSX3_IMAGE_FS_MALFORMED,0);goto done;}
  uint32_t left=((uint32_t)buf[at]|(uint32_t)buf[at+1]<<8)*4, right=((uint32_t)buf[at+2]|(uint32_t)buf[at+3]<<8)*4;
  uint32_t sec=u32(buf+at+4),len=u32(buf+at+8),attrs=buf[at+12], n=buf[at+13];
  int valid_name=n!=0; for(uint32_t k=0;k<n && k<size-at-14;k++){unsigned char ch=buf[at+14+k];if(ch<32 || ch>=127 || ch=='/' || ch=='\\')valid_name=0;}
  if(n<=size-at-14 && ((n==1 && buf[at+14]=='.') || (n==2 && buf[at+14]=='.' && buf[at+15]=='.')))valid_name=0;
  if(n>size-at-14 || !valid_name || plen+(plen?1:0)+n>MAX_PATH_BYTES){r=result(SSX3_IMAGE_FS_MALFORMED,0);goto done;}
  size_t end=at+14+n; end=(end+3)&~(size_t)3; if(end>size)end=size; for(size_t k=at;k<end;k++)if(visited[k]){r=result(SSX3_IMAGE_FS_MALFORMED,0);goto done;}else visited[k]=1;
  if((left && (left>=size || sp>size/4)) || (right && (right>=size || sp>size/4))){r=result(SSX3_IMAGE_FS_MALFORMED,0);goto done;}
  if (sp + !!left + !!right > (size_t)size/4+1) {r=result(SSX3_IMAGE_FS_MALFORMED,0);goto done;}
  if(left)stack[sp++]=left;
  if(right)stack[sp++]=right;
  uint64_t fileoff; if(!extent(w->base,sec,len,fs->info.image_bytes,&fileoff) || ((attrs&16)&&len>MAX_DIRECTORY_BYTES) || fs->count==SSX3_IMAGE_FS_MAX_ENTRIES){r=result(SSX3_IMAGE_FS_MALFORMED,0);goto done;}
  size_t pathlen=plen+(plen?1:0)+n; unsigned char *path=malloc(pathlen); if(!path){r=result(SSX3_IMAGE_FS_RESOURCES,0);goto done;}
  if(plen){memcpy(path,prefix,plen);path[plen]='/';} memcpy(path+plen+(plen?1:0),buf+at+14,n);
  if(fs->count==w->capacity){size_t cap=w->capacity?w->capacity*2:128; if(cap>SSX3_IMAGE_FS_MAX_ENTRIES)cap=SSX3_IMAGE_FS_MAX_ENTRIES; struct entry *v=realloc(fs->entries,cap*sizeof(*v)); if(!v){free(path);r=result(SSX3_IMAGE_FS_RESOURCES,0);goto done;}fs->entries=v;w->capacity=cap;}
  fs->entries[fs->count++]=(struct entry){path,pathlen,fileoff,len,attrs};
  if(attrs&16){r=runtime_dir(w,sec,len,path,pathlen,depth+1);if(r.code)goto done;}
 }
 done: free(buf);free(visited);free(stack);return r;
}

static ssx3_image_fs_outcome package_index(ssx3_image_fs *fs,const unsigned char *header)
{
 uint32_t count=u32(header+8),bytes=u32(header+12);
 if(!count||count>SSX3_IMAGE_FS_MAX_ENTRIES||bytes>SSX3_IMAGE_FS_MAX_INDEX_BYTES||bytes<13u*count||
    u32(header+16)!=SSX3_TABLE_SIZE||u32(header+20))return result(SSX3_IMAGE_FS_MALFORMED,0);
 uint64_t position=SSX3_PACKAGE_HEADER+SSX3_TABLE_SIZE+bytes;
 if(position>fs->info.image_bytes)return result(SSX3_IMAGE_FS_MALFORMED,0);
 fs->wire=malloc(bytes);
 fs->entries=calloc(count,sizeof *fs->entries);
 if(!fs->wire||!fs->entries)return result(SSX3_IMAGE_FS_RESOURCES,ENOMEM);
 ssx3_image_fs_outcome r=runtime_read(fs,SSX3_PACKAGE_HEADER+SSX3_TABLE_SIZE,fs->wire,bytes);
 if(r.code)return r;
 unsigned char hash[32];
 if(ssx3_package_digest(fs->wire,bytes,hash)||memcmp(hash,header+24,32))return result(SSX3_IMAGE_FS_IDENTITY,0);
 size_t at=0;
 for(uint32_t i=0;i<count;i++){
  if(bytes-at<12)return result(SSX3_IMAGE_FS_MALFORMED,0);
  const unsigned char *p=fs->wire+at;
  uint32_t n=u32(p),size=u32(p+4),attr=u32(p+8);at+=12;
  if(n>bytes-at||!safe_path(p+12,n)||attr>255||((attr&16)&&size)||size>fs->info.image_bytes-position)
    return result(SSX3_IMAGE_FS_MALFORMED,0);
  if(i&&compare(fs->entries[i-1].path,fs->entries[i-1].path_bytes,p+12,n)>=0)
    return result(SSX3_IMAGE_FS_MALFORMED,0);
  for(size_t k=n;k>0;k--)if(p[12+k-1]=='/'){
   uint32_t parent=find(fs,p+12,k-1);
   if(parent==UINT32_MAX||!(fs->entries[parent].attributes&16))return result(SSX3_IMAGE_FS_MALFORMED,0);
   break;
  }
  unsigned char *path=malloc(n);if(!path)return result(SSX3_IMAGE_FS_RESOURCES,ENOMEM);
  memcpy(path,p+12,n);
  fs->entries[fs->count++]=(struct entry){path,n,position,size,attr};
  position+=size;at+=n;
 }
 free(fs->wire);fs->wire=NULL;
 if(at!=bytes||position!=fs->info.image_bytes)return result(SSX3_IMAGE_FS_MALFORMED,0);
 return result(SSX3_IMAGE_FS_OK,0);
}

ssx3_image_fs_outcome ssx3_image_fs_init_runtime(ssx3_image_fs **out,ssx3_startup_file *manager) {
 if(!out||*out||!manager)return result(SSX3_IMAGE_FS_INVALID_ARGUMENT,0);
 ssx3_image_fs *fs=calloc(1,sizeof(*fs)); if(!fs)return result(SSX3_IMAGE_FS_RESOURCES,0); fs->runtime=1;fs->manager=manager;
 int e=pthread_mutex_init(&fs->mutex,NULL); if(e){free_index(fs);return result(SSX3_IMAGE_FS_RESOURCES,e);}fs->mutex_ready=1;
 ssx3_startup_file_outcome f=ssx3_startup_file_acquire_media(manager,&fs->media);
 if(f.code || f.native_error){free_index(fs);return result(SSX3_IMAGE_FS_BACKING_STATE,f.native_error);}
 f=ssx3_startup_file_media_info(manager,fs->media,&fs->info);
 ssx3_image_fs_outcome r=result(SSX3_IMAGE_FS_BACKING_STATE,f.native_error); if(f.code || f.native_error)goto fail;
 static const uint64_t bases[]={0,0xfd90,0x30600,0xfd90000,0x18300000};
 static const char magic[]="MICROSOFT*XBOX*MEDIA"; unsigned char block[2048]; unsigned matches=0; uint64_t base=0;uint32_t root=0,rootbytes=0;
 r=runtime_read(fs,0,block,SSX3_PACKAGE_HEADER);if(r.code)goto fail;
 if(!memcmp(block,SSX3_PACKAGE_MAGIC,8)){
  r=package_index(fs,block);if(r.code)goto fail;
  goto publish;
 }
 for(size_t i=0;i<sizeof(bases)/sizeof(bases[0]);i++){
  if(bases[i]>fs->info.image_bytes || 32u*2048u+2048u>fs->info.image_bytes-bases[i])continue;
  r=runtime_read(fs,bases[i]+32u*2048u,block,sizeof(block)); if(r.code)goto fail;
  if(!memcmp(block,magic,20)){if(memcmp(block+2028,magic,20)){r=result(SSX3_IMAGE_FS_MALFORMED,0);goto fail;}matches++;base=bases[i];root=u32(block+20);rootbytes=u32(block+24);}
 }
 if(matches!=1){r=result(SSX3_IMAGE_FS_MALFORMED,0);goto fail;}
 struct runtime_walk walk={.fs=fs,.base=base};r=runtime_dir(&walk,root,rootbytes,NULL,0,0);free(walk.seen);if(r.code)goto fail;
 if(fs->count)qsort(fs->entries,fs->count,sizeof(*fs->entries),runtime_entry_order);
 for(uint32_t i=1;i<fs->count;i++)if(!runtime_entry_order(&fs->entries[i-1],&fs->entries[i])){r=result(SSX3_IMAGE_FS_MALFORMED,0);goto fail;}
publish:
 pthread_mutex_lock(&identity_mutex);if(next_generation!=UINT64_MAX)fs->generation=++next_generation;pthread_mutex_unlock(&identity_mutex);
 if(!fs->generation){r=result(SSX3_IMAGE_FS_RESOURCES,0);goto fail;}
 fs->runtime_base=base;fs->runtime_root=root;fs->runtime_root_bytes=rootbytes;*out=fs;return result(SSX3_IMAGE_FS_OK,0);
 fail: {ssx3_startup_file_outcome c=ssx3_startup_file_release_media(manager,&fs->media);if(fs->media){*out=fs;return result(SSX3_IMAGE_FS_BACKING_STATE,c.native_error);}if(c.native_error)r=result(SSX3_IMAGE_FS_NATIVE_ERROR,c.native_error);free_index(fs);return r;}
}

ssx3_image_fs_outcome ssx3_image_fs_runtime_info(const ssx3_image_fs *fs,uint32_t *count,uint64_t *base,uint64_t *root_offset,uint32_t *root_bytes,ssx3_startup_file_lease_info *info) {
 if(!fs||!fs->runtime||!count||!base||!root_offset||!root_bytes||!info)return result(SSX3_IMAGE_FS_INVALID_ARGUMENT,0);
 *count=fs->count;*base=fs->runtime_base;*root_offset=fs->runtime_base+(uint64_t)fs->runtime_root*2048;*root_bytes=fs->runtime_root_bytes;*info=fs->info;return result(SSX3_IMAGE_FS_OK,0);
}
ssx3_image_fs_outcome ssx3_image_fs_runtime_entry(const ssx3_image_fs *fs,uint32_t index,const unsigned char **path,size_t *bytes,ssx3_image_fs_entry *out) {
 if(!fs||!fs->runtime||!path||!bytes||!out||index>=fs->count)return result(SSX3_IMAGE_FS_INVALID_ARGUMENT,0);
 const struct entry *e=&fs->entries[index];*path=e->path;*bytes=e->path_bytes;
 *out=(ssx3_image_fs_entry){fs->generation,fs->info.media_generation,e->offset,e->size,index,!!(e->attributes&16),e->attributes};return result(SSX3_IMAGE_FS_OK,0);
}

int ssx3_image_fs_is_runtime(const ssx3_image_fs *fs){return fs && fs->runtime;}
