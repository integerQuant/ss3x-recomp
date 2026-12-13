#include "native_package.h"
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv) {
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
    fprintf(stderr, "SSX3 import failed (%s). Check the USA retail image and use a new destination.\n",
            strerror(e));
    return 1;
  }
  printf("%s %s\n", verify ? "Verified" : "Created", argv[2]);
  return 0;
}
