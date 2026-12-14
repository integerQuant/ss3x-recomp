#ifndef SSX3_HOST_VIDEO_DRIVER_H
#define SSX3_HOST_VIDEO_DRIVER_H
#include <string.h>

static inline int ssx3_host_video_driver_supported(const char *driver) {
#ifdef _WIN32
  return driver && !strcmp(driver, "windows");
#else
  return driver && (!strcmp(driver, "x11") || !strcmp(driver, "wayland"));
#endif
}
#endif
