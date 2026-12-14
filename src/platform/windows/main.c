#define WIN32_LEAN_AND_MEAN
#define SDL_MAIN_HANDLED
#include "platform/windows/path.h"
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>

int ssx3_host_main(int, char **);

int wmain(int argc, wchar_t **wide) {
  char **argv = calloc((size_t)argc + 1, sizeof *argv);
  if (!argv) return 1;
  int error = 0;
  for (int i = 0; i < argc && !error; ++i)
    error = ssx3_windows_utf8(wide[i], &argv[i]);
  int status = 2;
  if (error) fprintf(stderr, "Cannot convert command line to UTF-8 (error %d).\n", error);
  else {
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_SCALING, "0");
    status = ssx3_host_main(argc, argv);
  }
  for (int i = 0; i < argc; ++i) free(argv[i]);
  free(argv);
  return status;
}
