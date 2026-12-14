#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include "platform/windows/path.h"
#include "platform/common/install.h"
#include <shlobj.h>
#include <shobjidl.h>
#include <SDL.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

int ssx3_windows_utf8(const wchar_t *input, char **out) {
  int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, input, -1, NULL, 0, NULL, NULL);
  if (!n) return ssx3_windows_error(GetLastError());
  char *text = malloc((size_t)n);
  if (!text) return ENOMEM;
  if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, input, -1, text, n, NULL, NULL)) {
    int e = ssx3_windows_error(GetLastError());
    free(text);
    return e;
  }
  *out = text;
  return 0;
}

static int shell_error(HRESULT result) {
  if (result == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return ECANCELED;
  if (result == E_OUTOFMEMORY) return ENOMEM;
  return HRESULT_FACILITY(result) == FACILITY_WIN32 ? ssx3_windows_error(HRESULT_CODE(result)) : EIO;
}

int ssx3_host_picker(char **out) {
  HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  if (FAILED(hr)) return shell_error(hr);
  IFileOpenDialog *dialog = NULL;
  IShellItem *item = NULL;
  PWSTR path = NULL;
  FILEOPENDIALOGOPTIONS options;
  const COMDLG_FILTERSPEC filters[] = {{L"SSX3 USA disc or package", L"*.iso;*.xiso;*.pak"}};
  hr = CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                        &IID_IFileOpenDialog, (void **)&dialog);
  if (SUCCEEDED(hr)) hr = IFileOpenDialog_GetOptions(dialog, &options);
  if (SUCCEEDED(hr)) hr = IFileOpenDialog_SetOptions(dialog, options | FOS_FORCEFILESYSTEM |
      FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT);
  if (SUCCEEDED(hr)) hr = IFileOpenDialog_SetFileTypes(dialog, 1, filters);
  if (SUCCEEDED(hr)) hr = IFileOpenDialog_Show(dialog, NULL);
  if (SUCCEEDED(hr)) hr = IFileOpenDialog_GetResult(dialog, &item);
  if (SUCCEEDED(hr)) hr = IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &path);
  int e = FAILED(hr) ? shell_error(hr) : ssx3_windows_utf8(path, out);
  CoTaskMemFree(path);
  if (item) IShellItem_Release(item);
  if (dialog) IFileOpenDialog_Release(dialog);
  CoUninitialize();
  return e;
}

int ssx3_host_base(char **out) {
  wchar_t *path = malloc(32768 * sizeof *path);
  if (!path) return ENOMEM;
  DWORD length = GetModuleFileNameW(NULL, path, 32768);
  int e = !length ? ssx3_windows_error(GetLastError()) : length >= 32768 ? ENAMETOOLONG : 0;
  if (!e) {
    wchar_t *slash = wcsrchr(path, L'\\');
    if (!slash) e = EINVAL;
    else {
      if (slash > path && slash[-1] == L':') ++slash;
      *slash = 0;
      e = ssx3_windows_utf8(path, out);
    }
  }
  free(path);
  return e;
}

int ssx3_host_absolute(const char *s) {
  return ((s[0] == '\\' || s[0] == '/') && s[0] == s[1]) ||
         (*s && s[1] == ':' && (s[2] == '\\' || s[2] == '/'));
}

int ssx3_host_resolve(const char *path, char **out) {
  wchar_t *full = NULL;
  int e = ssx3_windows_path(path, &full);
  if (!e) e = ssx3_windows_utf8(full, out);
  free(full);
  return e;
}

int ssx3_host_exists(const char *path, int *present) {
  wchar_t *full = NULL;
  int e = ssx3_windows_path(path, &full);
  if (e) return e;
  DWORD attributes = GetFileAttributesW(full);
  if (attributes == INVALID_FILE_ATTRIBUTES) e = ssx3_windows_error(GetLastError());
  free(full);
  *present = !e;
  return e == ENOENT ? 0 : e;
}

int ssx3_host_scan(const char *base, int (*visit)(const char *, void *), void *context) {
  char *joined = NULL;
  wchar_t *pattern = NULL;
  int e = ssx3_host_join(&joined, base, "x");
  if (!e) e = ssx3_windows_path(joined, &pattern);
  free(joined);
  if (e) return e;
  pattern[wcslen(pattern) - 1] = L'*';
  WIN32_FIND_DATAW data;
  HANDLE search = FindFirstFileW(pattern, &data);
  DWORD last = GetLastError();
  free(pattern);
  if (search == INVALID_HANDLE_VALUE) return last == ERROR_FILE_NOT_FOUND ? 0 : ssx3_windows_error(last);
  for (;;) {
    if (!(data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
      char *name = NULL;
      e = ssx3_windows_utf8(data.cFileName, &name);
      if (!e) e = visit(name, context);
      free(name);
      if (e) break;
    }
    if (!FindNextFileW(search, &data)) {
      last = GetLastError();
      if (last != ERROR_NO_MORE_FILES) e = ssx3_windows_error(last);
      break;
    }
  }
  if (!FindClose(search) && !e) e = ssx3_windows_error(GetLastError());
  return e;
}

int ssx3_windows_final_path(HANDLE dir, wchar_t **out) {
  DWORD n = GetFinalPathNameByHandleW(dir, NULL, 0, FILE_NAME_NORMALIZED);
  if (!n) return ssx3_windows_error(GetLastError());
  if (n > 32767) return ENAMETOOLONG;
  wchar_t *path = malloc(n * sizeof *path);
  if (!path) return ENOMEM;
  DWORD got = GetFinalPathNameByHandleW(dir, path, n, FILE_NAME_NORMALIZED);
  int e = !got ? ssx3_windows_error(GetLastError()) : got >= n ? ENAMETOOLONG : 0;
  if (e) free(path);
  else *out = path;
  return e;
}

int ssx3_windows_child_path(HANDLE dir, const char *leaf, wchar_t **out) {
  if (!*leaf || strpbrk(leaf, "/\\:") || !strcmp(leaf, ".") || !strcmp(leaf, "..")) return EINVAL;
  wchar_t *path = NULL;
  int e = ssx3_windows_final_path(dir, &path);
  char *base = NULL, *full = NULL;
  if (!e) e = ssx3_windows_utf8(path, &base);
  if (!e) e = ssx3_host_join(&full, base, leaf);
  if (!e) e = ssx3_windows_path(full, out);
  free(full);
  free(base);
  free(path);
  return e;
}

static int inspect(HANDLE file, int directory, uint64_t *size) {
  BY_HANDLE_FILE_INFORMATION info;
  if (GetFileType(file) != FILE_TYPE_DISK) return EINVAL;
  if (!GetFileInformationByHandle(file, &info)) return ssx3_windows_error(GetLastError());
  if (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE)) return EINVAL;
  if (!!(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != directory) return EINVAL;
  if (size) *size = ((uint64_t)info.nFileSizeHigh << 32) | info.nFileSizeLow;
  return 0;
}

static int open_directory(const wchar_t *path, HANDLE *out) {
  if (!CreateDirectoryW(path, NULL)) {
    DWORD error = GetLastError();
    if (error != ERROR_ALREADY_EXISTS) return ssx3_windows_error(error);
  }
  HANDLE file = CreateFileW(path, FILE_READ_ATTRIBUTES | FILE_LIST_DIRECTORY,
      FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
      FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
  if (file == INVALID_HANDLE_VALUE) return ssx3_windows_error(GetLastError());
  int e = inspect(file, 1, NULL);
  if (e) CloseHandle(file);
  else *out = file;
  return e;
}

int ssx3_host_open_child(HANDLE parent, const char *leaf, HANDLE *out) {
  wchar_t *path = NULL;
  int e = ssx3_windows_child_path(parent, leaf, &path);
  if (!e) e = open_directory(path, out);
  free(path);
  return e;
}

int ssx3_host_close_handle(HANDLE file) {
  return file && !CloseHandle(file) ? ssx3_windows_error(GetLastError()) : 0;
}

int ssx3_host_roots(struct ssx3_host_install *c) {
  int e;
  if (c->portable) e = ssx3_host_join(&c->home, c->base, "userdata");
  else {
    PWSTR root = NULL;
    HRESULT result = SHGetKnownFolderPath(&FOLDERID_LocalAppData, KF_FLAG_CREATE, NULL, &root);
    char *base = NULL;
    e = FAILED(result) ? shell_error(result) : ssx3_windows_utf8(root, &base);
    CoTaskMemFree(root);
    if (!e) e = ssx3_host_join(&c->home, base, "SSX3");
    free(base);
  }
  wchar_t *path = NULL;
  if (!e) e = ssx3_windows_path(c->home, &path);
  if (!e) e = open_directory(path, &c->root);
  free(path);
  if (e) return e;
  e = ssx3_windows_child_path(c->root, "instance.lock", &path);
  if (e) return e;
  HANDLE file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
                            FILE_FLAG_OPEN_REPARSE_POINT, NULL);
  if (file == INVALID_HANDLE_VALUE) e = ssx3_windows_error(GetLastError());
  else {
    c->lock = file;
    e = inspect(file, 0, NULL);
  }
  free(path);
  return e;
}

int ssx3_host_preference_directory(HANDLE *out) {
  const struct ssx3_host_install *install = ssx3_host_install_current();
  if (install) {
    HANDLE process = GetCurrentProcess();
    return DuplicateHandle(process, install->root, process, out, 0, FALSE, DUPLICATE_SAME_ACCESS)
        ? 0 : ssx3_windows_error(GetLastError());
  }
  char *path = SDL_GetPrefPath("ssx3-recomp", "ssx3");
  if (!path) return EIO;
  size_t n = strlen(path);
  while (n && (path[n-1] == '/' || path[n-1] == '\\')) path[--n] = 0;
  wchar_t *full = NULL;
  int e = ssx3_windows_path(path, &full);
  if (!e) e = open_directory(full, out);
  SDL_free(path);
  free(full);
  return e;
}

int ssx3_host_user_read(HANDLE dir, const char *name, size_t limit, unsigned char **out, size_t *size) {
  wchar_t *path = NULL;
  int e = ssx3_windows_child_path(dir, name, &path);
  if (e) return e;
  HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT, NULL);
  if (file == INVALID_HANDLE_VALUE) e = ssx3_windows_error(GetLastError());
  free(path);
  if (e) return e;
  uint64_t bytes = 0;
  e = inspect(file, 0, &bytes);
  if (!e && (bytes > limit || bytes == SIZE_MAX)) e = EFBIG;
  unsigned char *data = e ? NULL : malloc((size_t)bytes + 1);
  if (!e && !data) e = ENOMEM;
  for (size_t at = 0; !e && at < bytes;) {
    DWORD request = bytes - at > 0x1000000 ? 0x1000000 : (DWORD)(bytes - at), done;
    if (!ReadFile(file, data + at, request, &done, NULL)) e = ssx3_windows_error(GetLastError());
    else if (!done || done > request) e = EIO;
    else at += done;
  }
  if (!CloseHandle(file) && !e) e = ssx3_windows_error(GetLastError());
  if (e) { free(data); return e; }
  data[bytes] = 0;
  *out = data;
  *size = bytes;
  return 0;
}

int ssx3_host_user_write(HANDLE dir, const char *name, const void *data, size_t size,
                         ssx3_host_recheck recheck, unsigned *committed) {
  static LONG sequence;
  *committed = 0;
  wchar_t *destination = NULL;
  int e = ssx3_windows_child_path(dir, name, &destination);
  if (e) return e;
  HANDLE file = INVALID_HANDLE_VALUE;
  for (unsigned i = 0; i < 128; ++i) {
    char leaf[64];
    snprintf(leaf, sizeof leaf, ".ssx3-%08lx-%08lx.tmp", GetCurrentProcessId(),
             (unsigned long)InterlockedIncrement(&sequence));
    wchar_t *temp = NULL;
    e = ssx3_windows_child_path(dir, leaf, &temp);
    if (e) break;
    file = CreateFileW(temp, GENERIC_WRITE | DELETE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) e = ssx3_windows_error(GetLastError());
    free(temp);
    if (e != EEXIST) break;
  }
  if (file != INVALID_HANDLE_VALUE) {
    for (size_t at = 0; !e && at < size;) {
      DWORD request = size - at > 0x1000000 ? 0x1000000 : (DWORD)(size - at), done;
      if (!WriteFile(file, (const unsigned char *)data + at, request, &done, NULL))
        e = ssx3_windows_error(GetLastError());
      else if (!done || done > request) e = EIO;
      else at += done;
    }
    if (!e && !FlushFileBuffers(file)) e = ssx3_windows_error(GetLastError());
    if (!e && recheck) e = recheck(dir);
    if (!e) e = ssx3_windows_rename(file, destination, 1);
    if (!e) *committed = 1;
    else {
      FILE_DISPOSITION_INFO discard = {TRUE};
      if (!SetFileInformationByHandle(file, FileDispositionInfo, &discard, sizeof discard))
        e = ssx3_windows_error(GetLastError());
    }
    if (!CloseHandle(file) && !e) e = ssx3_windows_error(GetLastError());
  }
  free(destination);
  return e;
}
