#include "platform/common/thread.h"
#include "platform/common/video_preferences.h"
#include "services/process/process_services.h"
#include "services/numeric/renderer_numeric.h"
#include "services/io/scene_sync_io.h"
#include "services/startup/startup.h"
#include "services/io/strm_owner.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../fixtures/priority-join-fixture.inc"

#define REQUIRE(expr) do { if (!(expr)) { fprintf(stderr, "File service failure at %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static void run(struct ssx3_native_file_channel *files, struct ssx3_native_file_request *request) {
  int error = 0;
  REQUIRE(ssx3_native_file_submit(files, request));
  REQUIRE(ssx3_native_file_wait(files, request, &error));
  REQUIRE(ssx3_native_file_retire(files, request));
  REQUIRE(!error && request->result.status == SSX3_NATIVE_FILE_OK);
}

static void exercise_files(ssx3_image_fs *fs) {
  struct ssx3_native_process_services *process = NULL;
  struct ssx3_native_file_result result = {0};
  int e = 0, retired = 0;
  REQUIRE(ssx3_native_process_services_actor_open(&process, &e));
  REQUIRE(ssx3_native_process_services_clock_open(process, &e));
  REQUIRE(ssx3_native_process_services_files_open(process, fs, &result));
  struct ssx3_native_file_channel *files = ssx3_native_process_services_files(process);
  struct ssx3_native_file *file = NULL;
  const char *font = "data/fonts/fefont.ffn";
  uint32_t bytes = 0;
  REQUIRE(ssx3_native_file_path_info(files, NULL, font, &bytes, &result));
  REQUIRE(bytes > 7 && bytes <= 64 * 1024 * 1024);
  unsigned char *contents = malloc(bytes);
  REQUIRE(contents);
  REQUIRE(ssx3_scene_sync_read(files, font, contents, bytes, 50, &file, &result) && !file);
  struct ssx3_native_file_worker *worker = NULL;
  REQUIRE(ssx3_native_file_worker_open(files, &worker, fs, &result));
  struct ssx3_native_file_request q = {.job=SSX3_NATIVE_FILE_OPEN, .worker=worker, .input.open={font}};
  run(files, &q);
  file = q.result.file;
  REQUIRE(file);
  q = (struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_SIZE, .input.size={file}};
  run(files, &q);
  REQUIRE(q.result.size == bytes);
  unsigned char tail[16] = {0};
  q = (struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_READ,
      .input.read={file, (int32_t)bytes - 7, tail, sizeof tail}};
  run(files, &q);
  REQUIRE(q.result.transferred == 7 && !memcmp(tail, contents + bytes - 7, 7));
  free(contents);
  q = (struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_CLOSE, .input.close={file}};
  run(files, &q);
  REQUIRE(!q.input.close.file);
  REQUIRE(ssx3_native_file_worker_close(&worker, &result) && !worker);
  q = (struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_MOUNT_BIGF,
      .input.mount={"data/worlds/bam.big", ""}};
  run(files, &q);
  struct ssx3_native_file_provider *provider = q.result.provider;
  REQUIRE(provider && ssx3_native_file_path_info(files, NULL, "data/worlds/bam.xdb", &bytes, &result) && bytes);
  q = (struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT, .input.unmount={provider}};
  run(files, &q);
  uint32_t member_bytes = bytes;
  REQUIRE(!ssx3_native_file_path_info(files, NULL, "|data/worlds/bam.xdb", &bytes, &result));
  q = (struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_MOUNT_BIGF,
      .input.mount={"data/worlds/bam.big", "mount"}};
  run(files, &q);
  provider = q.result.provider;
  REQUIRE(ssx3_native_file_path_info(files, NULL, "mount|DATA/WORLDS/BAM.XDB", &bytes, &result) && bytes == member_bytes);
  REQUIRE(!ssx3_native_file_path_info(files, NULL, "Mount|data/worlds/bam.xdb", &bytes, &result));
  REQUIRE(!ssx3_native_file_path_info(files, NULL, "mount|data/worlds/absent.xdb", &bytes, &result));
  q = (struct ssx3_native_file_request){.job=SSX3_NATIVE_FILE_UNMOUNT, .input.unmount={provider}};
  run(files, &q);
  REQUIRE(!check_priority_join(files));
  REQUIRE(ssx3_native_process_services_files_close(process, &result));
  REQUIRE(ssx3_native_process_services_clock_close(process, &e, &retired) && retired);
  REQUIRE(ssx3_native_process_services_actor_close(&process, &e) && !process);
}

#ifdef _WIN32
int ssx3_host_main(int argc, char **argv)
#else
int main(int argc, char **argv)
#endif
{
  REQUIRE(argc == 2 && ssx3_host_register_main_thread() && ssx3_native_numeric_thread_init());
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
  exercise_files(media.fs);
  struct ssx3_host_video_preferences saved, loaded;
  unsigned found = 0, committed = 0;
  ssx3_host_video_preferences_defaults(&saved);
  REQUIRE(!ssx3_host_video_preferences_save(&saved, &committed) && committed);
  saved.frame_limit = 144;
  REQUIRE(!ssx3_host_video_preferences_save(&saved, &committed) && committed);
  char *resolved = NULL;
  REQUIRE(!ssx3_host_resolve(install.media, &resolved));
  REQUIRE(!ssx3_startup_close(&install, &media));
  REQUIRE(!ssx3_host_install_open(&install, NULL, 1, 0));
  REQUIRE(!strcmp(install.media, resolved));
  free(resolved);
  REQUIRE(!ssx3_host_video_preferences_load(&loaded, &found) && found);
  REQUIRE(ssx3_host_video_preferences_equal(&loaded, &saved));
  REQUIRE(!ssx3_host_install_close(&install));
  puts("Verified file workers, short read, BIGF, STRM priority join, preferences and portable restart.");
  return 0;
}
