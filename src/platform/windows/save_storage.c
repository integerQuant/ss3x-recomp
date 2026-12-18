#define WIN32_LEAN_AND_MEAN
#include "platform/windows/path.h"
#include "services/saves/save_publication.h"
#include "services/saves/save_container.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

struct ssx3_native_save_directory {
  HANDLE handle;
  size_t children;
  struct ssx3_native_save_directory *parent;
};

struct ssx3_native_save_file {
  HANDLE handle;
  struct ssx3_native_save_directory *directory;
  char pending[64];
};

static int release(HANDLE handle, int error) {
  if (!CloseHandle(handle) && !error) return ssx3_windows_error(GetLastError());
  return error;
}

static int attributes(HANDLE handle, int directory, BY_HANDLE_FILE_INFORMATION *info) {
  if (GetFileType(handle) != FILE_TYPE_DISK) return EINVAL;
  if (!GetFileInformationByHandle(handle, info)) return ssx3_windows_error(GetLastError());
  if (info->dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) return ELOOP;
  if (info->dwFileAttributes & FILE_ATTRIBUTE_DEVICE) return EINVAL;
  if (!!(info->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != directory)
    return directory ? ENOTDIR : EISDIR;
  if (!directory && info->nNumberOfLinks != 1) return EMLINK;
  return 0;
}

static int child_path(HANDLE parent, const char *name, wchar_t **out) {
  if (!name) return EINVAL;
  wchar_t *path = NULL;
  int e = ssx3_windows_child_path(parent, name, &path);
  if (e) return e;
  WIN32_FIND_DATAW data;
  HANDLE search = FindFirstFileW(path, &data);
  if (search == INVALID_HANDLE_VALUE) {
    DWORD error = GetLastError();
    if (error != ERROR_FILE_NOT_FOUND) e = ssx3_windows_error(error);
  } else {
    const wchar_t *leaf = wcsrchr(path, L'\\');
    if (!leaf || wcscmp(leaf + 1, data.cFileName)) e = EILSEQ;
    if (!FindClose(search) && !e) e = ssx3_windows_error(GetLastError());
  }
  if (e) free(path);
  else *out = path;
  return e;
}

static int existing(const wchar_t *path, DWORD access, int directory, HANDLE *out) {
  HANDLE handle = CreateFileW(path, access | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
      NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, NULL);
  if (handle == INVALID_HANDLE_VALUE) return ssx3_windows_error(GetLastError());
  BY_HANDLE_FILE_INFORMATION info;
  int e = attributes(handle, directory, &info);
  if (e) return release(handle, e);
  *out = handle;
  return 0;
}

static int own_directory(struct ssx3_native_save_directory **out, HANDLE handle,
                         struct ssx3_native_save_directory *parent) {
  struct ssx3_native_save_directory *dir = calloc(1, sizeof *dir);
  if (!dir) return release(handle, ENOMEM);
  dir->handle = handle;
  dir->parent = parent;
  if (parent) ++parent->children;
  *out = dir;
  return 0;
}

int ssx3_native_save_directory_open(struct ssx3_native_save_directory **out, ssx3_host_directory root) {
  if (!out || *out || !ssx3_host_directory_valid(root)) return EINVAL;
  HANDLE process = GetCurrentProcess(), handle;
  if (!DuplicateHandle(process, root, process, &handle, 0, FALSE, DUPLICATE_SAME_ACCESS))
    return ssx3_windows_error(GetLastError());
  BY_HANDLE_FILE_INFORMATION info;
  int e = attributes(handle, 1, &info);
  if (e) return release(handle, e);
  return own_directory(out, handle, NULL);
}

int ssx3_native_save_directory_child(struct ssx3_native_save_directory **out,
    struct ssx3_native_save_directory *parent, const char *name, int create, int *created) {
  if (created) *created = 0;
  if (!out || *out || !parent || !created || (create != 0 && create != 1)) return EINVAL;
  wchar_t *path = NULL;
  int e = child_path(parent->handle, name, &path);
  if (e) return e;
  if (create) {
    if (CreateDirectoryW(path, NULL)) *created = 1;
    else {
      DWORD error = GetLastError();
      if (error != ERROR_ALREADY_EXISTS) e = ssx3_windows_error(error);
    }
  }
  HANDLE handle;
  if (!e) e = existing(path, FILE_LIST_DIRECTORY, 1, &handle);
  free(path);
  return e ? e : own_directory(out, handle, parent);
}

int ssx3_native_save_directory_close(struct ssx3_native_save_directory **slot) {
  if (!slot || !*slot) return EINVAL;
  struct ssx3_native_save_directory *dir = *slot;
  if (dir->children) return EBUSY;
  int e = release(dir->handle, 0);
  if (dir->parent) --dir->parent->children;
  free(dir);
  *slot = NULL;
  return e;
}

static int enumerate(HANDLE parent, ssx3_native_save_directory_entry_fn callback, void *context) {
  wchar_t *pattern = NULL;
  int e = ssx3_windows_child_path(parent, "x", &pattern);
  if (e) return e;
  pattern[wcslen(pattern) - 1] = L'*';
  WIN32_FIND_DATAW data;
  HANDLE search = FindFirstFileW(pattern, &data);
  DWORD error = GetLastError();
  free(pattern);
  if (search == INVALID_HANDLE_VALUE) return error == ERROR_FILE_NOT_FOUND ? 0 : ssx3_windows_error(error);
  for (;;) {
    if (wcscmp(data.cFileName, L".") && wcscmp(data.cFileName, L"..")) {
      char *name = NULL;
      e = ssx3_windows_utf8(data.cFileName, &name);
      if (!e) e = callback(context, name);
      free(name);
      if (e) break;
    }
    if (!FindNextFileW(search, &data)) {
      error = GetLastError();
      if (error != ERROR_NO_MORE_FILES) e = ssx3_windows_error(error);
      break;
    }
  }
  if (!FindClose(search) && !e) e = ssx3_windows_error(GetLastError());
  return e;
}

int ssx3_native_save_directory_enumerate(struct ssx3_native_save_directory *dir,
    ssx3_native_save_directory_entry_fn callback, void *context) {
  if (!dir || !callback) return EINVAL;
  ++dir->children;
  int e = enumerate(dir->handle, callback, context);
  --dir->children;
  return e;
}

int ssx3_native_save_directory_url(struct ssx3_native_save_directory *dir, char *url, size_t capacity) {
  if (!dir || !url || capacity < 8) return EINVAL;
  wchar_t *wide = NULL;
  int e = ssx3_windows_final_path(dir->handle, &wide);
  if (e) return e;
  int unc = !_wcsnicmp(wide, L"\\\\?\\UNC\\", 8);
  if (!unc && (wcsncmp(wide, L"\\\\?\\", 4) || !wide[4] || wide[5] != L':' || wide[6] != L'\\')) e = EINVAL;
  char *path = NULL;
  if (!e) e = ssx3_windows_utf8(wide + (unc ? 8 : 4), &path);
  free(wide);
  if (e) return e;
  static const char hex[] = "0123456789ABCDEF";
  size_t used = unc ? 7 : 8;
  memcpy(url, "file:///", used);
  for (size_t i = 0; path[i]; ++i) {
    unsigned char c = path[i];
    if (c == '\\') c = '/';
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
        strchr("/-._~", c) || (!unc && i == 1 && c == ':')) {
      if (capacity - used < 2) { e = ENAMETOOLONG; break; }
      url[used++] = (char)c;
    } else {
      if (capacity - used < 4) { e = ENAMETOOLONG; break; }
      url[used++] = '%';
      url[used++] = hex[c >> 4];
      url[used++] = hex[c & 15];
    }
  }
  if (!e) url[used] = 0;
  free(path);
  return e;
}

int ssx3_native_save_directory_capacity(struct ssx3_native_save_directory *dir, uint64_t *unit, uint64_t *count) {
  if (!dir || !unit || !count) return EINVAL;
  wchar_t *path = NULL;
  int e = ssx3_windows_final_path(dir->handle, &path);
  if (e) return e;
  ULARGE_INTEGER available;
  if (!GetDiskFreeSpaceExW(path, &available, NULL, NULL)) e = ssx3_windows_error(GetLastError());
  if (!e) {
    DWORD sectors, bytes, free_clusters, clusters;
    wchar_t *volume = malloc(32768 * sizeof *volume);
    *unit = 16384;
    if (volume && GetVolumePathNameW(path, volume, 32768) &&
        GetDiskFreeSpaceW(volume, &sectors, &bytes, &free_clusters, &clusters) && sectors && bytes)
      *unit = (uint64_t)sectors * bytes;
    free(volume);
    *count = available.QuadPart / *unit;
  }
  free(path);
  return e;
}

int ssx3_native_save_directory_last_write(struct ssx3_native_save_directory *dir, uint64_t *timestamp) {
  if (!dir || !timestamp) return EINVAL;
  FILETIME time;
  if (!GetFileTime(dir->handle, NULL, NULL, &time)) return ssx3_windows_error(GetLastError());
  *timestamp = ((uint64_t)time.dwHighDateTime << 32) | time.dwLowDateTime;
  return 0;
}

int ssx3_native_save_directory_inspect_file(struct ssx3_native_save_directory *dir,
    const char *name, unsigned *regular, uint64_t *size) {
  if (!dir || !regular || !size) return EINVAL;
  wchar_t *path = NULL;
  int e = child_path(dir->handle, name, &path);
  if (e) return e;
  WIN32_FILE_ATTRIBUTE_DATA info;
  if (!GetFileAttributesExW(path, GetFileExInfoStandard, &info)) e = ssx3_windows_error(GetLastError());
  free(path);
  if (e) return e;
  *regular = !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_DEVICE | FILE_ATTRIBUTE_REPARSE_POINT));
  *size = ((uint64_t)info.nFileSizeHigh << 32) | info.nFileSizeLow;
  return 0;
}

static int discard(HANDLE handle) {
  FILE_DISPOSITION_INFO info = {TRUE};
  return SetFileInformationByHandle(handle, FileDispositionInfo, &info, sizeof info)
      ? 0 : ssx3_windows_error(GetLastError());
}

static int remove_child(HANDLE parent, const char *name, int directory, unsigned depth);

struct remove_context { HANDLE parent; unsigned depth; };

static int remove_entry(void *opaque, const char *name) {
  struct remove_context *context = opaque;
  int e = remove_child(context->parent, name, 0, 0);
  if (e == EISDIR) e = remove_child(context->parent, name, 1, context->depth + 1);
  return e;
}

static int remove_child(HANDLE parent, const char *name, int directory, unsigned depth) {
  if (depth > 128) return ELOOP;
  wchar_t *path = NULL;
  int e = child_path(parent, name, &path);
  if (e) return e;
  HANDLE handle;
  e = existing(path, DELETE | (directory ? FILE_LIST_DIRECTORY : 0), directory, &handle);
  free(path);
  if (e) return e;
  if (depth) {
    struct remove_context context = {handle, depth};
    e = enumerate(handle, remove_entry, &context);
  }
  if (!e) e = discard(handle);
  return release(handle, e);
}

int ssx3_native_save_directory_remove(struct ssx3_native_save_directory *dir, const char *name, int directory) {
  if (!dir || (directory != 0 && directory != 1)) return EINVAL;
  return remove_child(dir->handle, name, directory, 0);
}

int ssx3_native_save_directory_remove_tree(struct ssx3_native_save_directory *dir, const char *name) {
  if (!dir) return EINVAL;
  if (dir->children) return EBUSY;
  return remove_child(dir->handle, name, 1, 1);
}

static int replacement_path(HANDLE parent, const char *name, wchar_t **out) {
  int e = child_path(parent, name, out);
  if (e) return e;
  HANDLE handle;
  e = existing(*out, 0, 0, &handle);
  if (e == ENOENT) return 0;
  return e ? e : release(handle, 0);
}

static int move_child(HANDLE parent, const char *src, HANDLE target, const char *dst, int directory) {
  wchar_t *from = NULL, *to = NULL;
  int e = child_path(parent, src, &from);
  if (e) return e;
  HANDLE handle;
  e = existing(from, DELETE, directory, &handle);
  free(from);
  if (e) return e;
  e = directory ? child_path(target, dst, &to) : replacement_path(target, dst, &to);
  if (!e) e = ssx3_windows_rename(handle, to, !directory);
  free(to);
  return release(handle, e);
}

int ssx3_native_save_directory_archive(struct ssx3_native_save_directory *dir, const char *name) {
  if (!dir || !name || dir->children || !_stricmp(name, ".recovery")) return EINVAL;
  struct ssx3_native_save_directory *recovery = NULL;
  int created = 0;
  int e = ssx3_native_save_directory_child(&recovery, dir, ".recovery", 1, &created);
  if (e) return e;
  FILETIME now;
  GetSystemTimeAsFileTime(&now);
  uint64_t ticks = ((uint64_t)now.dwHighDateTime << 32) | now.dwLowDateTime;
  for (unsigned i = 0; i < 64; ++i) {
    char archived[256];
    int n = snprintf(archived, sizeof archived, "%s.%llu.%u", name, (unsigned long long)ticks, i);
    if (n < 0 || n >= (int)sizeof archived) { e = ENAMETOOLONG; break; }
    e = move_child(dir->handle, name, recovery->handle, archived, 1);
    if (e != EEXIST) break;
  }
  int closed = ssx3_native_save_directory_close(&recovery);
  return e ? e : closed;
}

static int open_file(struct ssx3_native_save_file **out, struct ssx3_native_save_directory *dir,
    const char *name, enum ssx3_native_save_access access, enum ssx3_native_save_create create,
    unsigned *effects, int pending) {
  if (effects) *effects = 0;
  if (!out || *out || !dir || !effects || access < SSX3_SAVE_READ || access > SSX3_SAVE_READ_WRITE ||
      create < SSX3_SAVE_OPEN_EXISTING || create > SSX3_SAVE_REPLACE ||
      (access == SSX3_SAVE_READ && create != SSX3_SAVE_OPEN_EXISTING)) return EINVAL;
  wchar_t *path = NULL;
  int e = child_path(dir->handle, name, &path);
  if (e) return e;
  struct ssx3_native_save_file *file = calloc(1, sizeof *file);
  if (!file) { free(path); return ENOMEM; }
  DWORD rights = FILE_READ_ATTRIBUTES | (access == SSX3_SAVE_WRITE ? 0 : GENERIC_READ) |
      (access == SSX3_SAVE_READ ? 0 : GENERIC_WRITE) | (pending ? DELETE : 0);
  DWORD mode = create == SSX3_SAVE_OPEN_EXISTING ? OPEN_EXISTING : CREATE_NEW;
  HANDLE handle = CreateFileW(path, rights, FILE_SHARE_READ, NULL, mode,
      FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
  if (handle == INVALID_HANDLE_VALUE) {
    e = ssx3_windows_error(GetLastError());
    if (e == EEXIST && (create == SSX3_SAVE_OPEN_OR_CREATE || create == SSX3_SAVE_REPLACE)) {
      handle = CreateFileW(path, rights, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT, NULL);
      e = handle == INVALID_HANDLE_VALUE ? ssx3_windows_error(GetLastError()) : 0;
    }
  } else if (mode == CREATE_NEW) *effects = SSX3_SAVE_EFFECT_CREATED;
  free(path);
  BY_HANDLE_FILE_INFORMATION info;
  if (!e) e = attributes(handle, 0, &info);
  if (!e && create == SSX3_SAVE_REPLACE && !*effects) {
    FILE_END_OF_FILE_INFO end = {0};
    if (!SetFileInformationByHandle(handle, FileEndOfFileInfo, &end, sizeof end))
      e = ssx3_windows_error(GetLastError());
    else *effects = SSX3_SAVE_EFFECT_TRUNCATED;
  }
  if (e) {
    if (handle != INVALID_HANDLE_VALUE) {
      if (pending && *effects) discard(handle);
      release(handle, e);
    }
    free(file);
    return e;
  }
  file->handle = handle;
  file->directory = dir;
  if (pending) memcpy(file->pending, name, strlen(name) + 1);
  ++dir->children;
  *out = file;
  return 0;
}

int ssx3_native_save_file_open(struct ssx3_native_save_file **out, struct ssx3_native_save_directory *dir,
    const char *name, enum ssx3_native_save_access access, enum ssx3_native_save_create create,
    unsigned *effects) {
  return open_file(out, dir, name, access, create, effects, 0);
}

static int position(struct ssx3_native_save_file *file, uint64_t offset, const void *buffer,
                    size_t size, size_t *done) {
  if (done) *done = 0;
  if (!file || !done || (!buffer && size) || size > UINT32_MAX || offset > INT64_MAX ||
      size > (uint64_t)INT64_MAX - offset) return EINVAL;
  LARGE_INTEGER distance;
  distance.QuadPart = (LONGLONG)offset;
  return SetFilePointerEx(file->handle, distance, NULL, FILE_BEGIN) ? 0 : ssx3_windows_error(GetLastError());
}

int ssx3_native_save_file_read(struct ssx3_native_save_file *file, uint64_t offset, void *buffer,
                               size_t size, size_t *done) {
  int e = position(file, offset, buffer, size, done);
  if (e) return e;
  DWORD transferred = 0;
  if (!ReadFile(file->handle, buffer, (DWORD)size, &transferred, NULL)) {
    DWORD error = GetLastError();
    if (error != ERROR_HANDLE_EOF) e = ssx3_windows_error(error);
  }
  *done = transferred;
  return e;
}

int ssx3_native_save_file_write(struct ssx3_native_save_file *file, uint64_t offset, const void *buffer,
                                size_t size, size_t *done) {
  int e = position(file, offset, buffer, size, done);
  if (e) return e;
  DWORD transferred = 0;
  if (!WriteFile(file->handle, buffer, (DWORD)size, &transferred, NULL)) e = ssx3_windows_error(GetLastError());
  *done = transferred;
  return e;
}

int ssx3_native_save_file_size(struct ssx3_native_save_file *file, uint64_t *size) {
  if (!file || !size) return EINVAL;
  LARGE_INTEGER length;
  if (!GetFileSizeEx(file->handle, &length)) return ssx3_windows_error(GetLastError());
  if (length.QuadPart < 0) return EOVERFLOW;
  *size = (uint64_t)length.QuadPart;
  return 0;
}

int ssx3_native_save_file_flush(struct ssx3_native_save_file *file) {
  if (!file) return EINVAL;
  return FlushFileBuffers(file->handle) ? 0 : ssx3_windows_error(GetLastError());
}

int ssx3_native_save_file_close(struct ssx3_native_save_file **slot) {
  if (!slot || !*slot) return EINVAL;
  struct ssx3_native_save_file *file = *slot;
  int e = file->pending[0] ? discard(file->handle) : 0;
  e = release(file->handle, e);
  --file->directory->children;
  free(file);
  *slot = NULL;
  return e;
}

int ssx3_native_save_file_stage(struct ssx3_native_save_file **slot,
    struct ssx3_native_save_directory *dir, char name[64]) {
  static LONG serial;
  if (!name) return EINVAL;
  for (unsigned i = 0; i < 64; ++i) {
    snprintf(name, 64, ".pending.%lu.%lu", GetCurrentProcessId(), (unsigned long)InterlockedIncrement(&serial));
    unsigned effects;
    int e = open_file(slot, dir, name, SSX3_SAVE_WRITE, SSX3_SAVE_CREATE_NEW, &effects, 1);
    if (e != EEXIST) return e;
  }
  return EEXIST;
}

int ssx3_save_copy(struct ssx3_native_save_file *old, struct ssx3_native_save_file *copy, uint64_t length) {
  return ssx3_save_copy_buffered(old, copy, 0, length);
}

int ssx3_save_rotate(struct ssx3_native_save_directory *dir, const char *src, const char *dst) {
  return move_child(dir->handle, src, dir->handle, dst, 0);
}

int ssx3_save_finish(struct ssx3_native_save_file **slot, const char *temp, const char *name,
                     int publish, unsigned *published) {
  struct ssx3_native_save_file *file = *slot;
  int e = strcmp(temp, file->pending) ? EINVAL : 0;
  if (!e && publish) {
    wchar_t *path = NULL;
    e = replacement_path(file->directory->handle, name, &path);
    if (!e) e = ssx3_windows_rename(file->handle, path, publish != SSX3_SAVE_PUBLISH_NEW);
    if (!e) {
      file->pending[0] = 0;
      *published = 1;
    }
    free(path);
  }
  int closed = ssx3_native_save_file_close(slot);
  return e ? e : closed;
}

int ssx3_native_save_file_publish(struct ssx3_native_save_file **slot, const char *temp,
    const char *name, unsigned backups, int publish, unsigned *published) {
  if (!slot || !*slot || !temp || !name || !published || backups > 32 || !(*slot)->pending[0] ||
      strcmp(temp, (*slot)->pending) || (strcmp(name, SSX3_SAVE_CONTAINER_NAME) && strcmp(name, "Data.ssx") && strcmp(name, "SaveImage.xbx"))) return EINVAL;
  return ssx3_save_publish(slot, (*slot)->directory, temp, name, backups, publish, published);
}
