#ifndef SSX3_HOST_PATH_WINDOWS_H
#define SSX3_HOST_PATH_WINDOWS_H
#include <windows.h>
int ssx3_windows_error(DWORD);
int ssx3_windows_path(const char *, wchar_t **);
int ssx3_windows_utf8(const wchar_t *, char **);
int ssx3_windows_final_path(HANDLE, wchar_t **);
int ssx3_windows_child_path(HANDLE, const char *, wchar_t **);
int ssx3_windows_rename(HANDLE, const wchar_t *, int);
#endif
