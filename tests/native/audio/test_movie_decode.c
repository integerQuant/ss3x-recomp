#include "platform/common/thread.h"
#include "audio/movie/decoder.h"
#include "services/process/process_services.h"
#include "services/numeric/renderer_numeric.h"
#include "services/startup/startup.h"
#include "services/io/strm_owner.h"
#include <errno.h>
#include <openssl/evp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(expr) do { if (!(expr)) { fprintf(stderr, "Movie check failed at %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static void pump(struct ssx3_native_file_channel *files) {
  int error = 0;
  REQUIRE(ssx3_native_file_pump_actor(files, &error));
}

static void decode(struct ssx3_native_file_channel *files, const char *path) {
  struct ssx3_native_strm_route routes[] = {
    {.mask=0xff, .value=0x4d, .target=1},
    {.mask=0xffff, .value=0x4353, .target=-1},
    {.target=-2}
  };
  struct ssx3_native_strm *stream = NULL;
  struct ssx3_native_strm_file_entry *entry = NULL;
  REQUIRE(!ssx3_native_strm_open(&stream, files, 0xbfb80, 2, routes, 3, 2));
  REQUIRE(!ssx3_native_strm_enqueue_owned(stream, path, 0, 0, &entry));
  REQUIRE(!ssx3_native_strm_start(stream));
  struct ssx3_native_strm_segment *first = NULL;
  while (!first) {
    REQUIRE(!ssx3_native_strm_take(stream, 0, &first));
    if (!first) {
      bool finished = false;
      REQUIRE(!ssx3_native_strm_finished(stream, 0, &finished) && !finished);
      pump(files);
    } else if (first->extent < 4 || memcmp(first->bytes, "MAD", 3)) {
      REQUIRE(!ssx3_native_strm_segment_return(first));
      first = NULL;
    }
  }
  REQUIRE(first->extent >= 24 && first->bytes[3] == 'k');
  uint32_t width = first->bytes[16] | first->bytes[17] << 8;
  uint32_t height = first->bytes[18] | first->bytes[19] << 8;
  struct ssx3_native_movie_decoder decoder = {0};
  struct ssx3_native_movie_frames frames = {0};
  REQUIRE(!ssx3_native_movie_decoder_open(&decoder, width, height));
  REQUIRE(!ssx3_native_movie_frames_open(&frames, width, height));
  REQUIRE(!ssx3_native_movie_decoder_submit(&decoder, first));
  decoder.frame_counter = 1;
  EVP_MD_CTX *hash = EVP_MD_CTX_new();
  REQUIRE(hash && EVP_DigestInit_ex(hash, EVP_sha256(), NULL));
  unsigned count = 0;
  for (;;) {
    struct ssx3_native_movie_input input;
    const struct ssx3_native_movie_image *image = NULL;
    REQUIRE(!ssx3_native_movie_decoder_frame(&decoder, &input));
    REQUIRE(!ssx3_native_movie_frames_write(&frames, &input, &image));
    REQUIRE(image == &frames.images[(++count) & 1] && !((uintptr_t)image->pixels & 63));
    for (unsigned i = 0; i < 3; ++i)
      REQUIRE(EVP_DigestUpdate(hash, input.plane[i], input.plane_bytes[i]));
    for (unsigned y = 0; y < height; ++y)
      REQUIRE(EVP_DigestUpdate(hash, image->pixels + y * image->row_bytes, (size_t)width * 4));
    REQUIRE(!ssx3_native_movie_decoder_release_frame(&decoder));
    int e;
    while ((e = ssx3_native_movie_decoder_pull(&decoder, stream, 0)) == EAGAIN) pump(files);
    if (e == ENODATA) break;
    REQUIRE(!e);
  }
  REQUIRE(count && !decoder.has_reference && !decoder.pending && !decoder.ready);
  unsigned char digest[EVP_MAX_MD_SIZE];
  unsigned bytes;
  REQUIRE(EVP_DigestFinal_ex(hash, digest, &bytes) && bytes == 32);
  EVP_MD_CTX_free(hash);
  printf("Movie %ux%u frames=%u YUV+RGBA=", width, height, count);
  for (unsigned i = 0; i < bytes; ++i) printf("%02x", digest[i]);
  puts("");
  ssx3_native_movie_frames_close(&frames);
  REQUIRE(!ssx3_native_movie_decoder_close(&decoder));
  REQUIRE(!ssx3_native_strm_release_owned(stream, &entry));
  struct ssx3_native_file_result result = {0};
  while (stream) {
    int e = ssx3_native_strm_close(&stream, &result);
    if (!stream) REQUIRE(!e);
    else {
      REQUIRE(e == EAGAIN || e == EBUSY);
      pump(files);
    }
  }
}

#ifdef _WIN32
int ssx3_host_main(int argc, char **argv)
#else
int main(int argc, char **argv)
#endif
{
  REQUIRE(argc >= 3 && ssx3_host_register_main_thread() && ssx3_native_numeric_thread_init());
  char *base = NULL, *root = NULL;
  int exists = 0;
  REQUIRE(!ssx3_host_base(&base) && !ssx3_host_join(&root, base, "userdata"));
  REQUIRE(!ssx3_host_exists(root, &exists) && !exists);
  free(root);
  free(base);
  struct ssx3_startup_options options = {.path=argv[1], .portable=1};
  struct ssx3_host_install install;
  struct ssx3_installation media = {0};
  ssx3_native_output_settings audio;
  REQUIRE(!ssx3_startup_open(&options, &install, &media, &audio));
  struct ssx3_native_process_services *process = NULL;
  struct ssx3_native_file_result result = {0};
  int e = 0, retired = 0;
  REQUIRE(ssx3_native_process_services_actor_open(&process, &e));
  REQUIRE(ssx3_native_process_services_clock_open(process, &e));
  REQUIRE(ssx3_native_process_services_files_open(process, media.fs, &result));
  for (int i = 2; i < argc; ++i) decode(ssx3_native_process_services_files(process), argv[i]);
  REQUIRE(ssx3_native_process_services_files_close(process, &result));
  REQUIRE(ssx3_native_process_services_clock_close(process, &e, &retired) && retired);
  REQUIRE(ssx3_native_process_services_actor_close(&process, &e) && !process);
  REQUIRE(!ssx3_startup_close(&install, &media));
  return 0;
}
