#ifndef SSX3_NATIVE_SAVE_SIGNING_H
#define SSX3_NATIVE_SAVE_SIGNING_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_save_signing_key {
 uint8_t bytes[16];unsigned initialized,present;
};
int ssx3_native_title_executable_authenticate(const void *,size_t);
int ssx3_native_save_signing_key_initialize(struct ssx3_native_save_signing_key *,
 const void *,size_t,const uint8_t *,size_t,const uint8_t *,size_t);
void ssx3_native_save_signing_key_close(struct ssx3_native_save_signing_key *);
#endif
