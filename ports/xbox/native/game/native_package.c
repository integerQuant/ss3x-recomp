#include "native_package.h"
#include "native_title_data.h"
#include "native_media.h"
#include <errno.h>
#include <openssl/evp.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static int executable_path(const unsigned char *path, size_t length) {
  if (length < 4) return 0;
  const unsigned char *suffix = path + length - 4;
  return suffix[0] == '.' && (suffix[1] | 32) == 'x' &&
         (suffix[2] | 32) == 'b' && (suffix[3] | 32) == 'e';
}

int ssx3_package_digest(const void *p, size_t n, unsigned char hash[32]) {
  unsigned length = 0;
  return EVP_Digest(p, n, hash, &length, EVP_sha256(), NULL) && length == 32 ? 0 : EIO;
}
static int table_digest(const unsigned char *data, size_t bytes) {
  static const unsigned char expected[32] = {
      0xb5, 0x75, 0x77, 0xb5, 0x94, 0x7b, 0xac, 0xec, 0xd5, 0x4c, 0x02, 0x41, 0x95, 0xae, 0xb0, 0xb2,
      0x1e, 0x36, 0x4f, 0x52, 0x5b, 0xac, 0x61, 0x84, 0x4c, 0xb3, 0x30, 0x29, 0x8f, 0x38, 0x4d, 0xf5};
  unsigned char hash[32];
  if (bytes != SSX3_TABLE_SIZE || ssx3_package_digest(data, bytes, hash) || memcmp(hash, expected, 32))
    return EBADMSG;
  return 0;
}
static int source_tables(struct ssx3_installation *in) {
  ssx3_image_fs_entry entry;
  ssx3_image_fs_outcome r =
      ssx3_image_fs_lookup(in->fs, (const unsigned char *)"default.xbe", 11, &entry);
  if (r.code || entry.directory || entry.size != 3235840)
    return EBADMSG;
  unsigned char *p = malloc(entry.size);
  if (!p)
    return ENOMEM;
  size_t got = 0;
  r = ssx3_image_fs_read_at(in->fs, &entry, 0, p, entry.size, &got);
  int e = r.code || got != entry.size ? (r.native_error ? r.native_error : EIO)
                                      : ssx3_title_data_extract(p, got, &in->tables, &in->bytes);
  free(p);
  return e;
}
static void put(unsigned char *p, uint32_t n) {
  for (unsigned i = 0; i < 4; i++)
    p[i] = (unsigned char)(n >> (8 * i));
}
static const unsigned char usa_content[32] = {
    0xd9, 0x1e, 0x72, 0x29, 0x46, 0xdf, 0xf2, 0x17, 0x4c, 0x47, 0xfd, 0x30, 0x3b, 0x99, 0x7e, 0x2c,
    0x6b, 0xef, 0xb1, 0x1d, 0xe1, 0x0b, 0x03, 0xc9, 0x06, 0xce, 0x75, 0x8c, 0x70, 0xee, 0x3d, 0xd1};
static int check_catalog(struct ssx3_installation *in) {
  static const unsigned char expected[32] = {
      0x63, 0xb2, 0x44, 0x2f, 0x77, 0x97, 0x8d, 0x7c, 0x14, 0xbf, 0x2c, 0x17, 0xd2, 0xa5, 0x3a, 0x4d,
      0x09, 0xb8, 0x1d, 0xe9, 0xd4, 0xbf, 0xe4, 0x87, 0x28, 0xe2, 0x34, 0x06, 0x44, 0x7e, 0x45, 0xae};
  uint32_t count, root;
  uint64_t base, offset;
  ssx3_startup_file_lease_info info;
  if (ssx3_image_fs_runtime_info(in->fs, &count, &base, &offset, &root, &info).code)
    return EINVAL;
  EVP_MD_CTX *ctx = EVP_MD_CTX_new();
  if (!ctx)
    return ENOMEM;
  int e = EVP_DigestInit_ex(ctx, EVP_sha256(), NULL) ? 0 : EIO;
  for (uint32_t i = 0; !e && i < count; i++) {
    const unsigned char *path;
    size_t length;
    ssx3_image_fs_entry entry;
    unsigned char record[8 + 1024];
    if (ssx3_image_fs_runtime_entry(in->fs, i, &path, &length, &entry).code ||
        length > sizeof record - 8) {
      e = EBADMSG;
      break;
    }
    if (entry.directory)
      continue;
    if (!in->packaged && executable_path(path, length))
      continue;
    put(record, length);
    put(record + 4, entry.size);
    for (size_t k = 0; k < length; k++)
      record[k + 8] = path[k] >= 'A' && path[k] <= 'Z' ? path[k] + 32 : path[k];
    if (!EVP_DigestUpdate(ctx, record, length + 8))
      e = EIO;
  }
  unsigned char digest[32];
  unsigned n = 0;
  if (!e && (!EVP_DigestFinal_ex(ctx, digest, &n) || n != 32))
    e = EIO;
  EVP_MD_CTX_free(ctx);
  if (!e && memcmp(digest, expected, 32))
    e = EBADMSG;
  return e;
}
static int copy_assets(struct ssx3_installation *in, FILE *out, unsigned char digest[32]) {
  uint32_t count, root;
  uint64_t base, offset;
  ssx3_startup_file_lease_info info;
  if (ssx3_image_fs_runtime_info(in->fs, &count, &base, &offset, &root, &info).code)
    return EINVAL;
  EVP_MD_CTX *ctx = EVP_MD_CTX_new();
  if (!ctx)
    return ENOMEM;
  int e = EVP_DigestInit_ex(ctx, EVP_sha256(), NULL) ? 0 : EIO;
  size_t capacity = 1024 * 1024;
  unsigned char *buf = malloc(capacity);
  if (!buf)
    e = ENOMEM;
  for (uint32_t i = 0; !e && i < count; i++) {
    const unsigned char *path;
    size_t n;
    ssx3_image_fs_entry entry;
    if (ssx3_image_fs_runtime_entry(in->fs, i, &path, &n, &entry).code) {
      e = EINVAL;
      break;
    }
    if (entry.directory || executable_path(path, n))
      continue;
    for (uint64_t pos = 0; !e && pos < entry.size;) {
      size_t chunk = entry.size - pos < capacity ? entry.size - pos : capacity, got = 0;
      ssx3_image_fs_outcome r = ssx3_image_fs_read_at(in->fs, &entry, pos, buf, chunk, &got);
      if (r.code || got != chunk)
        e = r.native_error ? r.native_error : EIO;
      else if (!EVP_DigestUpdate(ctx, buf, chunk))
        e = EIO;
      else if (out && fwrite(buf, 1, chunk, out) != chunk)
        e = errno ? errno : EIO;
      pos += chunk;
    }
  }
  unsigned n = 0;
  if (!e && (!EVP_DigestFinal_ex(ctx, digest, &n) || n != 32))
    e = EIO;
  if (!e && memcmp(digest, usa_content, 32))
    e = EBADMSG;
  free(buf);
  EVP_MD_CTX_free(ctx);
  return e;
}
int ssx3_installation_close(struct ssx3_installation *in) {
  if (!in)
    return EINVAL;
  int e = 0;
  if (in->fs) {
    ssx3_image_fs_outcome r = ssx3_image_fs_destroy(&in->fs);
    if (r.code)
      e = r.native_error ? r.native_error : EBUSY;
    if (in->fs)
      return e;
  }
  if (in->volume) {
    ssx3_startup_file_outcome r = ssx3_startup_file_destroy(&in->volume);
    if (r.code && !e)
      e = r.native_error ? r.native_error : EBUSY;
  }
  free(in->tables);
  in->tables = NULL;
  in->bytes = 0;
  in->packaged = 0;
  return e;
}
static int open_media(struct ssx3_installation *in, ssx3_media_handle fd, int verify) {
  struct ssx3_media_identity identity;
  unsigned char header[SSX3_PACKAGE_HEADER];
  int e = ssx3_media_identity(fd, &identity);
  if (!e && identity.bytes < sizeof header) e = EINVAL;
  ssx3_startup_file_media *lease = NULL;
  size_t got = 0;
  if (!e) {
    ssx3_startup_file_prepared prep = {.version = SSX3_STARTUP_FILE_XP18_V1,
                                       .readonly_image_fd = fd,
                                       .image_bytes = identity.bytes};
    ssx3_startup_file_outcome f = ssx3_startup_file_init_runtime(&in->volume, &prep);
    if (!f.code) f = ssx3_startup_file_acquire_media(in->volume, &lease);
    if (!f.code) f = ssx3_startup_file_media_read_at(in->volume, lease, 0, header, sizeof header, &got);
    if (f.code || got != sizeof header) e = f.native_error ? f.native_error : EIO;
  }
  if (!e) {
    ssx3_image_fs_outcome r = ssx3_image_fs_init_runtime(&in->fs, in->volume);
    if (r.code)
      e = r.native_error ? r.native_error : EBADMSG;
  }
  if (!e) {
    in->packaged = !memcmp(header, SSX3_PACKAGE_MAGIC, 8);
    if (in->packaged) {
      in->bytes = SSX3_TABLE_SIZE;
      in->tables = malloc(in->bytes);
      if (!in->tables)
        e = ENOMEM;
      else {
        ssx3_startup_file_outcome f = ssx3_startup_file_media_read_at(
            in->volume, lease, sizeof header, in->tables, in->bytes, &got);
        if (f.code || got != in->bytes) e = f.native_error ? f.native_error : EIO;
      }
    } else
      e = source_tables(in);
  }
  if (lease) {
    ssx3_startup_file_outcome f = ssx3_startup_file_release_media(in->volume, &lease);
    if (!e && f.code) e = f.native_error ? f.native_error : EIO;
  }
  int closed = ssx3_media_close(fd);
  if (!e) e = closed;
  if (!e)
    e = table_digest(in->tables, in->bytes);
  if (!e)
    e = check_catalog(in);
  if (!e && in->packaged && memcmp(header + 56, usa_content, 32))
    e = EBADMSG;
  if (!e && verify) {
    unsigned char hash[32];
    e = copy_assets(in, NULL, hash);
  }
  if (e)
    ssx3_installation_close(in);
  return e;
}
int ssx3_installation_open(struct ssx3_installation *in, const char *path, int verify) {
  if (!in || in->volume || in->fs || in->tables || !path || !*path) return EINVAL;
  ssx3_media_handle fd;
  int e = ssx3_media_open(path, &fd);
  return e ? e : open_media(in, fd, verify);
}
static int write_package(struct ssx3_installation *in, FILE *file) {
  uint32_t count, root;
  uint64_t base, offset;
  ssx3_startup_file_lease_info info;
  if (ssx3_image_fs_runtime_info(in->fs, &count, &base, &offset, &root, &info).code)
    return EINVAL;
  unsigned char header[SSX3_PACKAGE_HEADER] = {0};
  memcpy(header, SSX3_PACKAGE_MAGIC, 8);
  size_t length = 0, capacity = 0;
  unsigned char *index = NULL;
  int e = 0;
  uint32_t entries = 0;
  for (uint32_t i = 0; i < count; i++) {
    const unsigned char *path;
    size_t n;
    ssx3_image_fs_entry entry;
    if (ssx3_image_fs_runtime_entry(in->fs, i, &path, &n, &entry).code) {
      e = EINVAL;
      break;
    }
    if (!entry.directory && executable_path(path, n))
      continue;
    if (length + 12 + n > SSX3_IMAGE_FS_MAX_INDEX_BYTES) {
      e = EFBIG;
      break;
    }
    if (length + 12 + n > capacity) {
      capacity = 2 * (length + 12 + n) + 4096;
      void *next = realloc(index, capacity);
      if (!next) {
        e = ENOMEM;
        break;
      }
      index = next;
    }
    put(index + length, n);
    put(index + length + 4, entry.directory ? 0 : entry.size);
    put(index + length + 8, entry.attributes);
    memcpy(index + length + 12, path, n);
    length += 12 + n;
    entries++;
  }
  put(header + 8, entries);
  put(header + 12, length);
  put(header + 16, in->bytes);
  if (!e)
    e = ssx3_package_digest(index, length, header + 24);
  if (!e &&
      (fwrite(header, 1, sizeof header, file) != sizeof header ||
       fwrite(in->tables, 1, in->bytes, file) != in->bytes || fwrite(index, 1, length, file) != length))
    e = errno ? errno : EIO;
  free(index);
  if (!e)
    e = copy_assets(in, file, header + 56);
  if (!e && (fseek(file, 0, SEEK_SET) || fwrite(header, 1, sizeof header, file) != sizeof header))
    e = errno ? errno : EIO;
  return e;
}
int ssx3_package_create(struct ssx3_installation *in, const char *destination) {
  if (!in || !in->fs || !in->tables || in->packaged || !destination || !*destination)
    return EINVAL;
  struct ssx3_package_output output = {0};
  int e = ssx3_package_output_open(&output, destination);
  if (e) return e;
  e = write_package(in, output.stream);
  ssx3_media_handle reader;
  if (!e) e = ssx3_package_output_seal(&output, &reader);
  if (!e) {
    struct ssx3_installation check = {0};
    e = open_media(&check, reader, 1);
    int closed = ssx3_installation_close(&check);
    if (!e) e = closed;
  }
  int finished = ssx3_package_output_finish(&output, !e);
  return e ? e : finished;
}
