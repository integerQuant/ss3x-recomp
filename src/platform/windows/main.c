#define WIN32_LEAN_AND_MEAN
#define SDL_MAIN_HANDLED
#include "platform/windows/path.h"
#include "platform/common/frame_profile.h"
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
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "1");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_SCALING, "0");
    int tracing = ssx3_frame_profile_enabled() && ssx3_windows_frame_trace_start(stderr);
    status = ssx3_host_main(argc, argv);
    if (tracing && !ssx3_windows_frame_trace_stop())
      fprintf(stderr, "NATIVE_FRAME_TRACE_FAILURE\n");
  }
  for (int i = 0; i < argc; ++i) free(argv[i]);
  free(argv);
  return status;
}
