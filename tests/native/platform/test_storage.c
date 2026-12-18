#include "platform/common/thread.h"
#include "services/process/process_services.h"
#include "services/numeric/renderer_numeric.h"
#include "services/saves/save_creation.h"
#include "services/saves/save_storage.h"
#include "services/saves/save_container.h"
#include "services/startup/startup.h"
#include <errno.h>
#include <openssl/rand.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(expr) do { if (!(expr)) { fprintf(stderr, "Storage failure at %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static struct ssx3_native_file_channel *files;
static const uint16_t profile[] = {'S','l','o','t',0x00e7,0};
static unsigned char payload[65543], loaded[sizeof payload], footer[20];

static void pump(void) {
  int error = 0;
  REQUIRE(ssx3_native_file_pump_actor(files, &error));
}

static void create(struct ssx3_native_save_device *device, unsigned kind) {
  struct ssx3_native_save_creation owner = {0};
  REQUIRE(!ssx3_native_save_creation_begin(&owner, files, device, profile, kind));
  int done = 0;
  while (!done) {
    REQUIRE(!ssx3_native_save_creation_update(&owner, &done));
    if (!done) pump();
  }
  if (owner.result.native_error) fprintf(stderr, "Creation error %d for kind %u\n", owner.result.native_error, kind);
  REQUIRE(!owner.result.native_error && !owner.result.short_io && owner.created);
  REQUIRE(!owner.result.published);
  REQUIRE(ssx3_native_save_device_local(device) ? !owner.result.payload_bytes : owner.result.payload_bytes != 0);
  REQUIRE(!ssx3_native_save_creation_close(&owner));
}

static struct ssx3_native_save_result store(struct ssx3_native_save_device *device, unsigned value, int cancel) {
  memset(payload, value, sizeof payload);
  REQUIRE(!ssx3_native_save_device_begin_data(device, profile, SSX3_SAVE_STORE_DATA,
                                              footer, payload, sizeof payload, NULL, NULL));
  REQUIRE(ssx3_native_save_device_busy(device));
  struct ssx3_native_save_result result = {0};
  int ready = 0, terminal = 0;
  while (!ready && !terminal) {
    REQUIRE(!ssx3_native_save_device_poll_write_stage(device, &ready, &terminal, &result));
    if (!ready && !terminal) pump();
  }
  REQUIRE(ready && !terminal);
  if (cancel) {
    int accepted = 0;
    REQUIRE(!ssx3_native_save_device_cancel(device, &accepted) && accepted);
  } else {
    REQUIRE(!ssx3_native_save_device_finish_write(device));
    while (!terminal) {
      REQUIRE(!ssx3_native_save_device_poll(device, &terminal, &result));
      if (!terminal) pump();
    }
  }
  REQUIRE(!ssx3_native_save_device_retire(device, &result));
  REQUIRE(!ssx3_native_save_device_busy(device));
  return result;
}

static void write_payload(struct ssx3_native_save_device *device, unsigned value) {
  struct ssx3_native_save_result result = store(device, value, 0);
  if (result.native_error) fprintf(stderr, "Write error %d for version %u\n", result.native_error, value);
  REQUIRE(!result.native_error && !result.short_io && !result.consumer_cancelled);
  REQUIRE(result.signature_valid && result.payload_bytes == sizeof payload && result.header_bytes == (ssx3_native_save_device_local(device) ? SSX3_SAVE_TRAILER_BYTES : 20));
  REQUIRE(result.published == ssx3_native_save_device_local(device));
  if (result.published) REQUIRE(!memcmp(footer, "SSN2", 4));
}

static int progress(void *context, size_t offset, const void *data, size_t length) {
  size_t *received = context;
  REQUIRE(*received == offset && data == loaded + offset && length && length <= 65536);
  *received += length;
  return 0;
}

static void read_payload(struct ssx3_native_save_device *device, unsigned value, int valid) {
  size_t received = 0, admitted = 0;
  int done = 0;
  struct ssx3_native_save_result result = {0};
  REQUIRE(!ssx3_native_save_device_set_read_progress(device, progress, &received));
  REQUIRE(!ssx3_native_save_device_begin_data(device, profile, SSX3_SAVE_LOAD_DATA,
                                              footer, loaded, sizeof loaded, NULL, NULL));
  while (!done) {
    if (admitted == received && admitted < sizeof loaded) {
      size_t bytes = admitted ? sizeof loaded - admitted : 65536;
      REQUIRE(!ssx3_native_save_device_admit_read(device, bytes));
      admitted += bytes;
    }
    REQUIRE(!ssx3_native_save_device_poll(device, &done, &result));
    if (!done) pump();
  }
  REQUIRE(!ssx3_native_save_device_retire(device, &result));
  REQUIRE(!ssx3_native_save_device_set_read_progress(device, NULL, NULL));
  REQUIRE(!result.native_error && !result.short_io && result.signature_checked && result.signature_valid == valid);
  REQUIRE(received == sizeof loaded && result.header_bytes == (ssx3_native_save_device_local(device) ? SSX3_SAVE_TRAILER_BYTES : 20));
  if (valid) for (size_t i = 0; i < sizeof loaded; ++i) REQUIRE(loaded[i] == value);
}

static int inspect(void *context, const uint16_t *name, const char *slot,
                   const struct ssx3_native_save_entry_files *entry) {
  REQUIRE(!memcmp(name, profile, sizeof profile) && strlen(slot) < 128 && !*(char *)context);
  REQUIRE(entry->last_write_time && entry->modern && !entry->metadata_present && !entry->image_present);
  REQUIRE(entry->data_regular && entry->data_size == sizeof payload + SSX3_SAVE_TRAILER_BYTES);
  strcpy(context, slot);
  return 0;
}

static void exercise(struct ssx3_host_install *host) {
  struct ssx3_native_save_device *device = NULL;
  REQUIRE(!ssx3_native_save_device_open(&device, host->saves) && ssx3_native_save_device_local(device));
  char url[4096], slot[128] = {0};
  REQUIRE(ssx3_native_save_device_folder_url(device, url, 8) == ENAMETOOLONG);
  REQUIRE(!ssx3_native_save_device_folder_url(device, url, sizeof url));
  REQUIRE(!strncmp(url, "file:///", 8) && strstr(url, "/userdata/saves"));
  uint64_t unit, available, blocks;
  REQUIRE(!ssx3_native_save_device_capacity(device, &unit, &available));
  REQUIRE(ssx3_native_save_available_blocks(unit, available) > 0);
  create(device, 1);
  for (unsigned i = 1; i <= 5; ++i) write_payload(device, i);
  REQUIRE(!ssx3_native_save_device_enumerate_inspected(device, inspect, slot) && *slot);
  REQUIRE(!ssx3_native_save_device_write_blocks(device, profile, sizeof payload, &blocks));
  REQUIRE(blocks == ssx3_native_save_staging_blocks(sizeof payload + SSX3_SAVE_TRAILER_BYTES - 20, sizeof payload + SSX3_SAVE_TRAILER_BYTES, 5));
  struct ssx3_native_save_directory *root = NULL, *dir = NULL, *blocked = NULL;
  int created = 0;
  REQUIRE(!ssx3_native_save_directory_open(&root, host->saves));
  REQUIRE(!ssx3_native_save_directory_child(&dir, root, slot, 0, &created));
  unsigned regular = 0;
  uint64_t size = 0;
  REQUIRE(ssx3_native_save_directory_inspect_file(dir, "SaveImage.xbx", &regular, &size) == ENOENT);
  REQUIRE(ssx3_native_save_directory_inspect_file(dir, "SaveMeta.xbx", &regular, &size) == ENOENT);
  REQUIRE(ssx3_native_save_directory_inspect_file(dir, "Data.ssx", &regular, &size) == ENOENT);
  REQUIRE(ssx3_native_save_directory_close(&root) == EBUSY);
#ifdef _WIN32
  REQUIRE(ssx3_native_save_directory_child(&blocked, root, "CON.txt", 1, &created) == EINVAL);
  REQUIRE(ssx3_native_save_directory_child(&blocked, root, "..\\escape", 1, &created) == EINVAL);
  char alias[128];
  strcpy(alias, slot);
  alias[0] = 's';
  REQUIRE(ssx3_native_save_directory_child(&blocked, root, alias, 1, &created) == EILSEQ);
#endif
  REQUIRE(!ssx3_native_save_directory_child(&blocked, dir, "Save.ss3x.bak5", 1, &created) && created);
  REQUIRE(!ssx3_native_save_directory_close(&blocked));
  struct ssx3_native_save_result result = store(device, 6, 0);
  REQUIRE(result.native_error && !result.published && !result.consumer_cancelled);
  read_payload(device, 5, 1);
  REQUIRE(!ssx3_native_save_directory_remove(dir, "Save.ss3x.bak5", 1));
  write_payload(device, 6);
  write_payload(device, 7);
  result = store(device, 8, 1);
  REQUIRE(!result.native_error && result.consumer_cancelled && !result.published);
  read_payload(device, 7, 1);
  struct ssx3_native_save_file *file = NULL;
  unsigned effects;
  size_t done;
  unsigned char byte;
  REQUIRE(!ssx3_native_save_file_open(&file, dir, "Save.ss3x.bak5", SSX3_SAVE_READ,
                                      SSX3_SAVE_OPEN_EXISTING, &effects));
  REQUIRE(!ssx3_native_save_file_read(file, 0, &byte, 1, &done) && done == 1 && byte == 2);
  REQUIRE(!ssx3_native_save_file_read(file, UINT64_C(1)<<32, &byte, 1, &done) && !done);
  REQUIRE(!ssx3_native_save_file_close(&file));
  REQUIRE(!ssx3_native_save_file_open(&file, dir, "Save.ss3x", SSX3_SAVE_WRITE,
                                      SSX3_SAVE_OPEN_EXISTING, &effects));
  byte = 9;
  REQUIRE(!ssx3_native_save_file_write(file, 0, &byte, 1, &done) && done == 1);
  REQUIRE(!ssx3_native_save_file_close(&file));
  read_payload(device, 9, 0);
  REQUIRE(!ssx3_native_save_directory_close(&dir));
  REQUIRE(!ssx3_native_save_directory_close(&root));
  write_payload(device, 10);
  REQUIRE(!ssx3_native_save_device_set_replays(device, 1));
  create(device, 0);
  write_payload(device, 11);
  REQUIRE(!ssx3_native_save_device_close(&device));
  REQUIRE(!ssx3_native_save_device_open(&device, host->saves));
  read_payload(device, 10, 1);
  REQUIRE(!ssx3_native_save_device_set_replays(device, 1));
  read_payload(device, 11, 1);
  REQUIRE(!ssx3_native_save_device_delete_profile(device, profile));
  REQUIRE(!ssx3_native_save_device_set_replays(device, 0));
  read_payload(device, 10, 1);
  REQUIRE(!ssx3_native_save_device_delete_profile(device, profile));
  REQUIRE(!ssx3_native_save_device_close(&device));

  ssx3_host_directory signed_root = SSX3_HOST_CLOSED;
  REQUIRE(!ssx3_host_open_child(host->root, "signed", &signed_root));
  REQUIRE(!ssx3_native_save_device_open(&device, signed_root) && !ssx3_native_save_device_local(device));
  REQUIRE(!ssx3_host_close_handle(signed_root));
  REQUIRE(ssx3_native_save_device_require_integrity(device) == ENOKEY);
  unsigned char key[16];
  REQUIRE(RAND_bytes(key, sizeof key) == 1);
  REQUIRE(!ssx3_native_save_device_set_signature_key(device, key));
  create(device, 0);
  write_payload(device, 12);
  write_payload(device, 13);
  read_payload(device, 13, 1);
  REQUIRE(!ssx3_native_save_device_delete_profile(device, profile));
  REQUIRE(!ssx3_native_save_device_close(&device));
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
  struct ssx3_host_install host;
  struct ssx3_installation media = {0};
  ssx3_native_output_settings audio;
  REQUIRE(!ssx3_startup_open(&options, &host, &media, &audio));
  struct ssx3_native_process_services *process = NULL;
  struct ssx3_native_file_result result = {0};
  int e = 0, retired = 0;
  REQUIRE(ssx3_native_process_services_actor_open(&process, &e));
  REQUIRE(ssx3_native_process_services_clock_open(process, &e));
  REQUIRE(ssx3_native_process_services_files_open(process, media.fs, &result));
  files = ssx3_native_process_services_files(process);
  exercise(&host);
  REQUIRE(ssx3_native_process_services_files_close(process, &result));
  REQUIRE(ssx3_native_process_services_clock_close(process, &e, &retired) && retired);
  REQUIRE(ssx3_native_process_services_actor_close(&process, &e) && !process);
  REQUIRE(!ssx3_startup_close(&host, &media));
  puts("Verified portable and signed storage, previews, replacement, cancellation, rotation and Replay isolation.");
  return 0;
}
