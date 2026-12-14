#define WIN32_LEAN_AND_MEAN
#include "platform/windows/path.h"
#include "media/media.h"
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#if !defined(_UCRT) || !defined(__x86_64__)
#error Windows media requires x64 UCRT
#endif

struct ssx3_media_reader {
    HANDLE file, event;
};

int ssx3_windows_error(DWORD code) {
    switch (code) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_INVALID_DRIVE: return ENOENT;
    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS: return EEXIST;
    case ERROR_ACCESS_DENIED: return EACCES;
    case ERROR_DIRECTORY: return ENOTDIR;
    case ERROR_DIR_NOT_EMPTY: return ENOTEMPTY;
    case ERROR_NOT_SAME_DEVICE: return EXDEV;
    case ERROR_FILE_TOO_LARGE: return EFBIG;
    case ERROR_LOCK_VIOLATION:
    case ERROR_SHARING_VIOLATION: return EBUSY;
    case ERROR_TOO_MANY_OPEN_FILES: return EMFILE;
    case ERROR_INVALID_HANDLE: return EBADF;
    case ERROR_HANDLE_DISK_FULL:
    case ERROR_DISK_FULL: return ENOSPC;
    case ERROR_WRITE_PROTECT: return EROFS;
    case ERROR_INVALID_PARAMETER:
    case ERROR_INVALID_NAME: return EINVAL;
    case ERROR_FILENAME_EXCED_RANGE: return ENAMETOOLONG;
    case ERROR_OUTOFMEMORY:
    case ERROR_NOT_ENOUGH_MEMORY: return ENOMEM;
    case ERROR_NO_UNICODE_TRANSLATION: return EILSEQ;
    case ERROR_OPERATION_ABORTED: return ECANCELED;
    case ERROR_NOT_SUPPORTED: return ENOTSUP;
    default: return EIO;
    }
}

static int valid_leaf(const wchar_t *s) {
    size_t n = wcslen(s);
    if (!n || s[n-1] == L'.' || s[n-1] == L' ' || wcspbrk(s, L"<>:\"/\\|?*")) return 0;
    for (size_t i = 0; i < n; i++) if (s[i] < 32) return 0;
    size_t stem = wcscspn(s, L".");
    while (stem && s[stem-1] == L' ') stem--;
    if (stem == 3 && (!_wcsnicmp(s, L"CON", 3) || !_wcsnicmp(s, L"NUL", 3) ||
                      !_wcsnicmp(s, L"PRN", 3) || !_wcsnicmp(s, L"AUX", 3))) return 0;
    if (stem == 4 && (!_wcsnicmp(s, L"COM", 3) || !_wcsnicmp(s, L"LPT", 3)) &&
        wcschr(L"0123456789\u00b9\u00b2\u00b3", s[3])) return 0;
    return 1;
}

int ssx3_windows_path(const char *path, wchar_t **out) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
    if (!n) return ssx3_windows_error(GetLastError());
    wchar_t *input = malloc((size_t)n * sizeof(*input));
    if (!input) return ENOMEM;
    int e = 0;
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, input, n))
        e = ssx3_windows_error(GetLastError());
    if (!e) for (wchar_t *p = input; *p; ++p) if (*p == L'/') *p = L'\\';
    DWORD length = e ? 0 : GetFullPathNameW(input, 0, NULL, NULL);
    if (!e && !length) e = ssx3_windows_error(GetLastError());
    if (!e && length > 32760) e = ENAMETOOLONG;
    wchar_t *buffer = e ? NULL : malloc(((size_t)length + 8) * sizeof(wchar_t));
    if (!e && !buffer) e = ENOMEM;
    if (!e) {
        wchar_t *p = buffer + 8;
        DWORD got = GetFullPathNameW(input, length, p, NULL);
        if (!got) e = ssx3_windows_error(GetLastError());
        else if (got >= length) e = ENAMETOOLONG;
        else {
            int extended = !wcsncmp(p, L"\\\\?\\", 4);
            if (extended) p += 4;
            int unc = extended ? !_wcsnicmp(p, L"UNC\\", 4) : !wcsncmp(p, L"\\\\", 2);
            if (unc) p += extended ? 4 : 2;
            else if (((p[0] >= L'A' && p[0] <= L'Z') || (p[0] >= L'a' && p[0] <= L'z')) &&
                     p[1] == L':' && p[2] == L'\\') p += 3;
            else e = EINVAL;
            unsigned parts = 0;
            for (wchar_t *part = p; !e;) {
                wchar_t *next = wcschr(part, L'\\');
                if (next) *next = 0;
                if (!valid_leaf(part)) e = EINVAL;
                parts++;
                if (!next) break;
                *next = L'\\';
                part = next + 1;
            }
            if (unc && parts < 3) e = EINVAL;
            if (!e) {
                const wchar_t *prefix = unc ? L"\\\\?\\UNC\\" : L"\\\\?\\";
                if (!unc) p -= 3;
                size_t prefix_size = wcslen(prefix);
                memmove(buffer + prefix_size, p, (wcslen(p) + 1) * sizeof(*p));
                memcpy(buffer, prefix, prefix_size * sizeof(*p));
            }
        }
    }
    free(input);
    if (e) free(buffer);
    else *out = buffer;
    return e;
}

static int inspect(HANDLE file, struct ssx3_media_identity *out) {
    BY_HANDLE_FILE_INFORMATION info;
    FILE_BASIC_INFO times;
    if (GetFileType(file) != FILE_TYPE_DISK) return EINVAL;
    if (!GetFileInformationByHandle(file, &info) ||
        !GetFileInformationByHandleEx(file, FileBasicInfo, &times, sizeof times))
        return ssx3_windows_error(GetLastError());
    if (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT |
                                 FILE_ATTRIBUTE_DEVICE)) return EINVAL;
    *out = (struct ssx3_media_identity){
        info.dwVolumeSerialNumber, ((uint64_t)info.nFileIndexHigh << 32) | info.nFileIndexLow,
        ((uint64_t)info.nFileSizeHigh << 32) | info.nFileSizeLow,
        (uint64_t)times.LastWriteTime.QuadPart, (uint64_t)times.ChangeTime.QuadPart};
    return 0;
}

int ssx3_media_identity(ssx3_media_handle reader, struct ssx3_media_identity *out) {
    return inspect(reader->file, out);
}

ssx3_startup_file_outcome ssx3_media_validate(ssx3_media_handle reader, struct ssx3_media_identity *out) {
    if (!reader) return (ssx3_startup_file_outcome){SSX3_STARTUP_FILE_INVALID_ARGUMENT, 0};
    int e = inspect(reader->file, out);
    return (ssx3_startup_file_outcome){e ? SSX3_STARTUP_FILE_NATIVE_ERROR : SSX3_STARTUP_FILE_OK, e};
}

int ssx3_media_matches(const struct ssx3_media_identity *a, const struct ssx3_media_identity *b) {
    return a->volume == b->volume && a->index == b->index && a->bytes == b->bytes &&
           a->written == b->written && a->changed == b->changed;
}

static int take_reader(HANDLE file, ssx3_media_handle *out) {
    ssx3_media_handle reader = malloc(sizeof *reader);
    if (!reader) {
        CloseHandle(file);
        return ENOMEM;
    }
    reader->file = file;
    reader->event = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!reader->event) {
        int e = ssx3_windows_error(GetLastError());
        CloseHandle(file);
        free(reader);
        return e;
    }
    *out = reader;
    return 0;
}

static int open_reader(const wchar_t *path, DWORD share, ssx3_media_handle *out) {
    HANDLE file = CreateFileW(path, GENERIC_READ, share, NULL, OPEN_EXISTING,
                              FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_OVERLAPPED, NULL);
    if (file == INVALID_HANDLE_VALUE) return ssx3_windows_error(GetLastError());
    return take_reader(file, out);
}

int ssx3_media_open(const char *path, ssx3_media_handle *out) {
    wchar_t *full = NULL;
    int e = ssx3_windows_path(path, &full);
    if (!e) e = open_reader(full, FILE_SHARE_READ, out);
    free(full);
    return e;
}

static int duplicate(HANDLE source, HANDLE *out) {
    HANDLE process = GetCurrentProcess();
    if (!DuplicateHandle(process, source, process, out, 0, FALSE, DUPLICATE_SAME_ACCESS))
        return ssx3_windows_error(GetLastError());
    return 0;
}

int ssx3_media_duplicate(ssx3_media_handle source, ssx3_media_handle *out) {
    HANDLE file;
    int e = duplicate(source->file, &file);
    return e ? e : take_reader(file, out);
}

int ssx3_media_read(ssx3_media_handle reader, uint64_t offset, void *buffer, size_t bytes, size_t *done) {
    *done = 0;
    while (*done < bytes) {
        uint64_t position = offset + *done;
        OVERLAPPED op = {0};
        op.Offset = (DWORD)position;
        op.OffsetHigh = (DWORD)(position >> 32);
        op.hEvent = reader->event;
        DWORD n = 0, request = bytes - *done > 0x1000000 ? 0x1000000 : (DWORD)(bytes - *done);
        if (!ReadFile(reader->file, (unsigned char *)buffer + *done, request, &n, &op)) {
            DWORD error = GetLastError();
            if (error != ERROR_IO_PENDING) return ssx3_windows_error(error);
            if (!GetOverlappedResult(reader->file, &op, &n, TRUE)) return ssx3_windows_error(GetLastError());
        }
        if (!n || n > request) return EIO;
        *done += n;
    }
    return 0;
}

int ssx3_media_close(ssx3_media_handle reader) {
    int e = CloseHandle(reader->event) ? 0 : ssx3_windows_error(GetLastError());
    if (!CloseHandle(reader->file) && !e) e = ssx3_windows_error(GetLastError());
    free(reader);
    return e;
}

static int create_output(struct ssx3_package_output *out) {
    if (GetFileAttributesW(out->destination) != INVALID_FILE_ATTRIBUTES) return EEXIST;
    DWORD error = GetLastError();
    if (error != ERROR_FILE_NOT_FOUND) return ssx3_windows_error(error);
    size_t prefix = (size_t)(wcsrchr(out->destination, L'\\') + 1 - out->destination);
    if (prefix > 32767 - 64) return ENAMETOOLONG;
    out->temporary = malloc((prefix + 64) * sizeof(wchar_t));
    if (!out->temporary) return ENOMEM;
    memcpy(out->temporary, out->destination, prefix * sizeof(wchar_t));
    static LONG sequence;
    for (unsigned i = 0; i < 64; ++i) {
        int n = swprintf(out->temporary + prefix, 64, L".ssx3-%08lx-%08lx.partial",
                         GetCurrentProcessId(), (unsigned long)InterlockedIncrement(&sequence));
        if (n < 0 || n >= 64) return EIO;
        if (!_wcsicmp(out->temporary, out->destination)) continue;
        HANDLE file = CreateFileW(out->temporary, GENERIC_WRITE | GENERIC_READ | DELETE,
                                  FILE_SHARE_READ, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE) {
            error = GetLastError();
            if (error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS) continue;
            return ssx3_windows_error(error);
        }
        out->owner = file;
        HANDLE copy;
        int e = duplicate(file, &copy);
        if (e) return e;
        int fd = _open_osfhandle((intptr_t)copy, _O_WRONLY | _O_BINARY | _O_NOINHERIT);
        if (fd < 0) {
            e = errno ? errno : EIO;
            CloseHandle(copy);
            return e;
        }
        out->stream = _fdopen(fd, "wb");
        if (!out->stream) {
            e = errno ? errno : EIO;
            _close(fd);
            return e;
        }
        return 0;
    }
    return EEXIST;
}

int ssx3_package_output_open(struct ssx3_package_output *out, const char *destination) {
    int e = ssx3_windows_path(destination, &out->destination);
    if (!e) e = create_output(out);
    if (e) ssx3_package_output_finish(out, 0);
    return e;
}

int ssx3_package_output_seal(struct ssx3_package_output *out, ssx3_media_handle *reader) {
    if (fflush(out->stream)) return errno ? errno : EIO;
    if (!FlushFileBuffers(out->owner)) return ssx3_windows_error(GetLastError());
    int e = fclose(out->stream) ? (errno ? errno : EIO) : 0;
    out->stream = NULL;
    if (e) return e;
    ssx3_media_handle candidate;
    e = open_reader(out->temporary, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &candidate);
    if (e) return e;
    struct ssx3_media_identity writer, check;
    e = inspect(out->owner, &writer);
    if (!e) e = ssx3_media_identity(candidate, &check);
    if (!e && !ssx3_media_matches(&writer, &check)) e = EIO;
    if (e) ssx3_media_close(candidate);
    else *reader = candidate;
    return e;
}

int ssx3_windows_rename(HANDLE file, const wchar_t *destination, int replace) {
    size_t length = wcslen(destination) * sizeof(wchar_t);
    DWORD size = (DWORD)(sizeof(FILE_RENAME_INFO) + length);
    FILE_RENAME_INFO *rename = calloc(1, size);
    if (!rename) return ENOMEM;
    rename->ReplaceIfExists = replace != 0;
    rename->FileNameLength = (DWORD)length;
    memcpy(rename->FileName, destination, length);
    int e = SetFileInformationByHandle(file, FileRenameInfo, rename, size)
        ? 0 : ssx3_windows_error(GetLastError());
    free(rename);
    return e;
}

int ssx3_package_output_finish(struct ssx3_package_output *out, int publish) {
    int e = 0;
    if (out->stream && fclose(out->stream)) e = errno ? errno : EIO;
    if (out->owner) {
        if (publish && !e) e = ssx3_windows_rename(out->owner, out->destination, 0);
        if (!publish || e) {
            FILE_DISPOSITION_INFO discard = {TRUE};
            if (!SetFileInformationByHandle(out->owner, FileDispositionInfo, &discard, sizeof discard) && !e)
                e = ssx3_windows_error(GetLastError());
        }
        if (!CloseHandle(out->owner) && !e) e = ssx3_windows_error(GetLastError());
    }
    free(out->destination);
    free(out->temporary);
    *out = (struct ssx3_package_output){0};
    return e;
}
