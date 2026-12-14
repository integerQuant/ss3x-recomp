#ifndef SSX3_NATIVE_SCRIPT_PULSE_VALUE_H
#define SSX3_NATIVE_SCRIPT_PULSE_VALUE_H
#include "scripts/runtime/script_arena.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_script_pulse_record;
struct ssx3_native_script_pulse_asset {struct ssx3_native_script_pulse_record *records;size_t count,slots,borrowers;};
struct ssx3_native_script_pulse_item {uint32_t value;const void *extra;size_t extra_bytes;};
struct ssx3_native_script_pulse_value;
int ssx3_native_script_pulse_asset_open(struct ssx3_native_script_pulse_asset *,const void *,size_t,int *);
int ssx3_native_script_pulse_asset_close(struct ssx3_native_script_pulse_asset *);
int ssx3_native_script_pulse_create(struct ssx3_native_script_arena *,struct ssx3_native_script_pulse_asset *,struct ssx3_native_script_pulse_value **,unsigned char *,uint32_t *,int *);
int ssx3_native_script_pulse_update(struct ssx3_native_script_pulse_value *,float time,uint32_t *changed,unsigned char *animated,int *native_error);
int32_t ssx3_native_script_pulse_next_boundary(const struct ssx3_native_script_pulse_value *);
const struct ssx3_native_script_pulse_item *ssx3_native_script_pulse_items(const struct ssx3_native_script_pulse_value *,size_t *count);
int ssx3_native_script_pulse_destroy(struct ssx3_native_script_pulse_value **);
int ssx3_native_script_pulse_reset(struct ssx3_native_script_pulse_value *,unsigned char *,uint32_t *,int *);
#endif
