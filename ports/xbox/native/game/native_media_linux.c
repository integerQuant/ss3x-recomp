#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#define _FILE_OFFSET_BITS 64
#include "native_media.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <stdlib.h>
#include <unistd.h>

int ssx3_media_open(const char *path, ssx3_media_handle *out) {
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) return errno;
    struct stat st;
    int e = fstat(fd, &st) ? errno : 0;
    if (!e && !S_ISREG(st.st_mode)) e = EINVAL;
    if (!e && fcntl(fd, F_SETFL, 0) < 0) e = errno;
    if (e) close(fd);
    else *out = fd;
    return e;
}

int ssx3_media_identity(ssx3_media_handle fd, struct ssx3_media_identity *out) {
    if (fstat(fd, &out->file)) return errno;
    if (!S_ISREG(out->file.st_mode) || out->file.st_size < 0) return EINVAL;
    out->bytes = (uint64_t)out->file.st_size;
    return 0;
}

ssx3_startup_file_outcome ssx3_media_validate(ssx3_media_handle fd, struct ssx3_media_identity *out) {
    if (fd < 0) return (ssx3_startup_file_outcome){SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0};
    int e = ssx3_media_identity(fd, out);
    if (e == EINVAL) return (ssx3_startup_file_outcome){SSX3_STARTUP_FILE_CONTEXT, 0};
    if (e) return (ssx3_startup_file_outcome){SSX3_STARTUP_FILE_NATIVE_ERROR, e};
    int flags = fcntl(fd, F_GETFL);
    if (flags == -1) return (ssx3_startup_file_outcome){SSX3_STARTUP_FILE_NATIVE_ERROR, errno};
    if ((flags & O_ACCMODE) != O_RDONLY || (flags & (O_APPEND | O_NONBLOCK | O_PATH | O_DIRECT)))
        return (ssx3_startup_file_outcome){SSX3_STARTUP_FILE_UNSUPPORTED, 0};
    return (ssx3_startup_file_outcome){SSX3_STARTUP_FILE_OK, 0};
}

int ssx3_media_matches(const struct ssx3_media_identity *left, const struct ssx3_media_identity *right) {
    const struct stat *a = &left->file, *b = &right->file;
    return a->st_dev == b->st_dev && a->st_ino == b->st_ino && a->st_size == b->st_size &&
        a->st_mtim.tv_sec == b->st_mtim.tv_sec && a->st_mtim.tv_nsec == b->st_mtim.tv_nsec &&
        a->st_ctim.tv_sec == b->st_ctim.tv_sec && a->st_ctim.tv_nsec == b->st_ctim.tv_nsec;
}

int ssx3_media_duplicate(ssx3_media_handle source, ssx3_media_handle *out) {
    int fd = fcntl(source, F_DUPFD_CLOEXEC, 0);
    if (fd < 0) return errno;
    *out = fd;
    return 0;
}

int ssx3_media_read(ssx3_media_handle fd, uint64_t offset, void *buffer, size_t bytes, size_t *done) {
    *done = 0;
    while (*done < bytes) {
        ssize_t n = pread(fd, (unsigned char *)buffer + *done, bytes - *done, (off_t)(offset + *done));
        if (n > 0) *done += (size_t)n;
        else if (n < 0 && errno == EINTR) continue;
        else return n < 0 ? errno : EIO;
    }
    return 0;
}

int ssx3_media_close(ssx3_media_handle fd) {
    return close(fd) ? errno : 0;
}

int ssx3_package_output_open(struct ssx3_package_output *out, const char *destination) {
    struct stat st;
    if (!lstat(destination, &st)) return EEXIST;
    if (errno != ENOENT) return errno;
    char *temp = NULL;
    if (asprintf(&temp, "%s.partial.XXXXXX", destination) < 0) return ENOMEM;
    int fd = mkostemp(temp, O_CLOEXEC);
    if (fd < 0) {
        int e = errno;
        free(temp);
        return e;
    }
    FILE *file = fdopen(fd, "wb");
    if (!file) {
        int e = errno;
        close(fd);
        unlink(temp);
        free(temp);
        return e;
    }
    *out = (struct ssx3_package_output){file, temp, destination};
    return 0;
}

int ssx3_package_output_seal(struct ssx3_package_output *out, ssx3_media_handle *reader) {
    if (fflush(out->stream) || fsync(fileno(out->stream))) return errno ? errno : EIO;
    int e = fclose(out->stream) ? (errno ? errno : EIO) : 0;
    out->stream = NULL;
    return e ? e : ssx3_media_open(out->temporary, reader);
}

int ssx3_package_output_finish(struct ssx3_package_output *out, int publish) {
    int e = 0;
    if (out->stream && fclose(out->stream)) e = errno ? errno : EIO;
    if (publish && !e && renameat2(AT_FDCWD, out->temporary, AT_FDCWD, out->destination, RENAME_NOREPLACE))
        e = errno;
    if ((!publish || e) && unlink(out->temporary) && !e) e = errno;
    free(out->temporary);
    *out = (struct ssx3_package_output){0};
    return e;
}
