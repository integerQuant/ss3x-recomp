#include "platform/common/thread.h"
#include "platform/common/video_driver.h"
#include "platform/common/video_settings.h"
#include "rendering/display/display_config.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/system_timezone.h"
#include <SDL.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(expr) do { if (!(expr)) { fprintf(stderr, "Display check failed at %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static void check_calendar(void) {
  struct ssx3_native_system_timezone zone = {.host_local=1};
  struct ssx3_system_calendar now, file;
  uint32_t seed;
  REQUIRE(!ssx3_native_system_calendar_seed(&zone, &seed));
  REQUIRE(!ssx3_native_system_local_calendar(&zone, &now));
  REQUIRE(now.year >= 2000 && now.month >= 1 && now.month <= 12 && now.day >= 1 && now.day <= 31);
  REQUIRE(now.hour < 24 && now.minute < 60 && now.second <= 60);
  REQUIRE(ssx3_native_system_file_calendar(&zone, UINT64_MAX, &file) == EOVERFLOW);
  REQUIRE(!ssx3_native_system_file_calendar(&zone, UINT64_C(133536384000000000), &file));
  printf("Calendar %04u-%02u-%02u %02u:%02u:%02u, file %04u-%02u-%02u %02u:%02u:%02u\n",
         now.year, now.month, now.day, now.hour, now.minute, now.second,
         file.year, file.month, file.day, file.hour, file.minute, file.second);
}

static void check_input(ssx3_startup_native_graphics *graphics) {
  ssx3_host_input_sdl *backend = NULL;
  ssx3_host_input *manager = NULL;
  ssx3_host_input_sdl_config config = {SSX3_HOST_INPUT_SDL_CONTROLLER, 100};
  ssx3_host_input_callbacks callbacks;
  ssx3_host_input_config host = {4, 0};
  REQUIRE(!ssx3_host_input_sdl_create(&backend, &config));
  REQUIRE(!ssx3_host_input_sdl_callbacks(backend, &callbacks));
  REQUIRE(!ssx3_host_input_init(&manager, &host, &callbacks));
  uint32_t count = 0;
  REQUIRE(!ssx3_host_input_sdl_list(backend, NULL, 0, &count));
  printf("SDL controller scan found %u joystick devices.\n", count);
  if (graphics) {
    REQUIRE(!ssx3_startup_native_graphics_input_open(graphics, manager, backend, 16, 100).code);
    REQUIRE(!ssx3_startup_native_graphics_input_dispatch(graphics).code);
    REQUIRE(!ssx3_startup_native_graphics_input_close(graphics).code);
  }
  REQUIRE(!ssx3_host_input_destroy(&manager) && !manager);
  REQUIRE(!ssx3_host_input_sdl_destroy(&backend) && !backend);
}

static int check_window(const ssx3_native_graphics_options *options) {
  ssx3_startup_native_graphics *core = NULL;
  ssx3_native_graphics_outcome opened = ssx3_startup_native_graphics_create_runtime(&core, options);
  if (opened.code) {
    fprintf(stderr, "Window creation failed (%u, %d) %s\n", opened.code, opened.native_error,
            opened.window_cause.inner.sdk_error);
    if (core) REQUIRE(!ssx3_startup_native_graphics_destroy(&core).code);
    return 1;
  }
  REQUIRE(!ssx3_startup_native_graphics_cooperative_close(core).code);
  ssx3_native_graphics_state state = {0};
  REQUIRE(!ssx3_startup_native_graphics_get_state(core, &state).code);
  SDL_Window *window = SDL_GetWindowFromID(state.native.window.frame.window_id);
  REQUIRE(window && (SDL_GetWindowFlags(window) & SDL_WINDOW_VULKAN));
  REQUIRE(ssx3_host_video_driver_supported(SDL_GetCurrentVideoDriver()));
  struct ssx3_host_video_backend backend = {
    .observe=ssx3_startup_native_graphics_video_observe,
    .apply=ssx3_startup_native_graphics_video_apply,
    .cancel=ssx3_startup_native_graphics_video_cancel_wait,
    .capabilities=ssx3_startup_native_graphics_video_capabilities, .context=core
  };
  struct ssx3_host_video_settings *settings = NULL;
  REQUIRE(!ssx3_host_video_settings_create(&settings, &backend));
  check_input(core);
  ssx3_native_graphics_progress progress = {0};
  ssx3_native_graphics_outcome pumped = ssx3_startup_native_graphics_pump(core, &progress);
  REQUIRE(!pumped.code || pumped.code == SSX3_NATIVE_GRAPHICS_BUSY || pumped.code == SSX3_NATIVE_GRAPHICS_TIMEOUT);
  REQUIRE(!ssx3_host_video_settings_stop(settings));
  REQUIRE(!ssx3_host_video_settings_pump(settings));
  REQUIRE(!ssx3_host_video_settings_destroy(&settings));
  REQUIRE(!ssx3_startup_native_graphics_stop(core, SSX3_GRAPHICS_STOP_DRAIN).code);
  REQUIRE(!ssx3_startup_native_graphics_destroy(&core).code && !core);
  return 0;
}

#ifdef _WIN32
int ssx3_host_main(int argc, char **argv)
#else
int main(int argc, char **argv)
#endif
{
  if (argc != 2 || (strcmp(argv[1], "--offline") && strcmp(argv[1], "--window"))) return 2;
  REQUIRE(ssx3_host_register_main_thread() && ssx3_native_numeric_thread_init());
  check_calendar();
  REQUIRE(!ssx3_host_video_driver_supported(NULL) && !ssx3_host_video_driver_supported("dummy"));
#ifdef _WIN32
  REQUIRE(ssx3_host_video_driver_supported("windows") && !ssx3_host_video_driver_supported("x11"));
#else
  REQUIRE(ssx3_host_video_driver_supported("x11") && ssx3_host_video_driver_supported("wayland"));
  REQUIRE(!ssx3_host_video_driver_supported("windows"));
#endif
  struct ssx3_host_video_preferences video;
  ssx3_host_video_preferences_defaults(&video);
  struct ssx3_native_title_inputs in = {0};
  video.render_width=2560;video.render_height=1440;
  ssx3_native_display_configure(&in, &video, 1);
  REQUIRE(in.initial_display.width==1280 && in.initial_display.height==960);
  REQUIRE(in.graphics.native.service.factory.surface_width==in.initial_display.width);
  REQUIRE(in.graphics.native.window.source_height==in.initial_display.height);
  uint32_t w=0,h=0;
  video.aspect=SSX3_HOST_VIDEO_ASPECT_16_9;
  video.quality.antialiasing=SSX3_HOST_AA_SSAA_2X;
  REQUIRE(!ssx3_host_video_preferences_validate(&video));
  REQUIRE(!ssx3_host_video_render_extent(&video,&w,&h)&&w==5120&&h==2880);
  video.render_width=3840;video.render_height=2160;
  REQUIRE(!ssx3_host_video_preferences_validate(&video));
  REQUIRE(!ssx3_host_video_render_extent(&video,&w,&h)&&w==7680&&h==4320);
  REQUIRE((uint64_t)w*h*4<=in.graphics.native.service.queue.result_bytes_per_job);
  REQUIRE((uint64_t)w*h*4<=in.graphics.native.window.maximum_source_bytes);
  video.render_width=4096;video.render_height=3072;
  REQUIRE(ssx3_host_video_render_extent(&video,&w,&h)==ERANGE);
  video.quality.antialiasing=SSX3_HOST_AA_OFF;
  video.render_width=4097;video.render_height=1080;
  REQUIRE(ssx3_host_video_render_extent(&video,&w,&h)==ERANGE);
  video.render_width=1920;video.render_height=1080;
  ssx3_native_display_configure(&in, &video, 1);
  REQUIRE(in.initial_display.width==1920 && in.initial_display.height==1080);
  ssx3_host_video_preferences_defaults(&video);
  ssx3_native_display_configure(&in, &video, 0);
  REQUIRE(in.graphics.native.window.source_width == in.initial_display.width);
  REQUIRE(in.graphics.native.window.source_height == in.initial_display.height);
  REQUIRE(in.graphics.native.window.pacing.rate_numerator == video.frame_limit);
  if (!strcmp(argv[1], "--window")) return check_window(&in.graphics);
  check_input(NULL);
  REQUIRE(!SDL_WasInit(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER));
  puts("Verified offline calendar, display configuration, driver policy and SDL input lifecycle.");
  return 0;
}
