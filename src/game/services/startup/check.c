#include "platform/common/thread.h"
#include "services/startup/startup.h"
#include <stdio.h>

#ifdef _WIN32
int ssx3_host_main(int argc, char **argv)
#else
int main(int argc, char **argv)
#endif
{
  if (!ssx3_host_register_main_thread()) return 1;
  struct ssx3_startup_options options;
  int e = ssx3_startup_parse(&options, argc, argv, 1);
  if (e || options.help) return e ? 2 : 0;
  e = ssx3_startup_check(&options);
  if (e) fprintf(stderr, "Offline installation check failed (error %d).\n", e);
  return e ? 1 : 0;
}
