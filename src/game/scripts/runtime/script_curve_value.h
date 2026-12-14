#ifndef SSX3_NATIVE_SCRIPT_CURVE_VALUE_H
#define SSX3_NATIVE_SCRIPT_CURVE_VALUE_H
#include "scripts/runtime/script_arena.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_script_scope;
/* Serialized curve offsets are decoded by the owning script asset before
 * publication. The owning asset retains the nodes and their extra objects. */
struct ssx3_native_script_curve_key {
 uint16_t time;
 float coefficient[4];
 const void *extra;
 const struct ssx3_native_script_curve_key *next;
};
struct ssx3_native_script_curve_asset {
 struct ssx3_native_script_curve_key *keys;
 size_t count,borrowers;
};
/* Decode the source count and variable-length curve keys once. */
int ssx3_native_script_curve_asset_open(struct ssx3_native_script_curve_asset *,const void *,size_t,int *native_error);
int ssx3_native_script_curve_asset_close(struct ssx3_native_script_curve_asset *);
struct ssx3_native_script_curve_value;
/* F1B60/F1A10. On success *continues is the original low-byte result;
 * failure is a real native allocation/admission failure. */
int ssx3_native_script_curve_create(struct ssx3_native_script_arena *,
 struct ssx3_native_script_curve_asset *,
 struct ssx3_native_script_scope *,struct ssx3_native_script_curve_value **,
 unsigned char *continues,int *native_error);
/* F1AB0 updates one key transition at most, preserving the source return. */
unsigned char ssx3_native_script_curve_update(struct ssx3_native_script_curve_value *,float time);
float *ssx3_native_script_curve_current(struct ssx3_native_script_curve_value *);
const void *ssx3_native_script_curve_extra(const struct ssx3_native_script_curve_value *);
/* F1A90 then F1050: clear live references and release the actual arena lease. */
int ssx3_native_script_curve_destroy(struct ssx3_native_script_curve_value **);
int ssx3_native_script_curve_reset(struct ssx3_native_script_curve_value *,unsigned char *,int *);
#endif
