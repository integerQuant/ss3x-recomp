#include "native_package.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#endif

static const char *import_error(int e) {
  switch (e) {
    case EBADMSG: return "incorrect USA media catalog or content digest";
    case EILSEQ: return "invalid filename or title data";
    case ECANCELED: return "operation cancelled";
    case ENOTSUP: return "unsupported file operation";
    default: return strerror(e);
  }
}

static int run(int argc, char **argv) {
  if (argc != 3) {
    fprintf(stderr, "usage: %s GAME.iso OUTPUT.pak | --verify FILE\n", argv[0]);
    return 2;
  }
  int verify = !strcmp(argv[1], "--verify");
  struct ssx3_installation in = {0};
  int e = ssx3_installation_open(&in, argv[verify ? 2 : 1], verify);
  if (!e && !verify)
    e = ssx3_package_create(&in, argv[2]);
  int cleanup = ssx3_installation_close(&in);
  if (!e)
    e = cleanup;
  if (e) {
    fprintf(stderr, "SSX3 %s failed (%s, error %d).\n",
            verify ? "verification" : "import", import_error(e), e);
    return 1;
  }
#ifdef _WIN32
  HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD mode;
  if (GetConsoleMode(output, &mode)) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, argv[2], -1, NULL, 0);
    wchar_t *name = n ? malloc((size_t)n * sizeof(*name)) : NULL;
    if (name && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, argv[2], -1, name, n)) {
      DWORD count;
      WriteConsoleW(output, verify ? L"Verified " : L"Created ", verify ? 9 : 8, &count, NULL);
      WriteConsoleW(output, name, (DWORD)n - 1, &count, NULL);
      WriteConsoleW(output, L"\r\n", 2, &count, NULL);
      free(name);
      return 0;
    }
    free(name);
  }
#endif
  printf("%s %s\n", verify ? "Verified" : "Created", argv[2]);
  return 0;
}

#ifdef _WIN32
int wmain(int argc, wchar_t **wide) {
  char *argv[3] = {"ssx3_import", NULL, NULL};
  if (argc != 3) return run(argc, argv);
  int result = 2;
  for (int i = 1; i < 3; ++i) {
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[i], -1, NULL, 0, NULL, NULL);
    if (!n || !(argv[i] = malloc((size_t)n)) ||
        !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[i], -1, argv[i], n, NULL, NULL)) {
      fprintf(stderr, "Cannot convert Windows filename to UTF-8\n");
      goto done;
    }
  }
  result = run(argc, argv);
done:
  free(argv[1]);
  free(argv[2]);
  return result;
}
#else
int main(int argc, char **argv) {
  return run(argc, argv);
}
#endif
