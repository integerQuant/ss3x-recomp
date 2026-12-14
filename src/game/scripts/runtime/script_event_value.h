#ifndef SSX3_NATIVE_SCRIPT_EVENT_VALUE_H
#define SSX3_NATIVE_SCRIPT_EVENT_VALUE_H
#include "scripts/runtime/script_arena.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_script_event_record;
struct ssx3_native_script_event_asset {struct ssx3_native_script_event_record *records;size_t count,slots,borrowers;unsigned kind;};
struct ssx3_native_script_event_item {
 uint32_t kind,start,end,slot,parameter;
 float current,rate;
 const void *extra;
 size_t extra_bytes; /* Decoded authored payload, retained by the asset owner. */
 struct ssx3_native_script_event_item *next;
};
struct ssx3_native_script_event_value;
int ssx3_native_script_event_asset_open(struct ssx3_native_script_event_asset *,const void *,size_t,unsigned kind,int *);
int ssx3_native_script_event_asset_close(struct ssx3_native_script_event_asset *);
int ssx3_native_script_event_create(struct ssx3_native_script_arena *,struct ssx3_native_script_event_asset *,struct ssx3_native_script_event_value **,unsigned char *animated,uint32_t *changed,int *);
int ssx3_native_script_event_update(struct ssx3_native_script_event_value *,float time,float elapsed,uint32_t *changed,unsigned char *animated,int *native_error);
int32_t ssx3_native_script_event_next_boundary(const struct ssx3_native_script_event_value *);
/* F1790/F17A0 and F11E0/F11F0 expose the live count and list. */
uint32_t *ssx3_native_script_event_active_count(struct ssx3_native_script_event_value *);
struct ssx3_native_script_event_item *ssx3_native_script_event_active(struct ssx3_native_script_event_value *);
int ssx3_native_script_event_destroy(struct ssx3_native_script_event_value **);
int ssx3_native_script_event_reset(struct ssx3_native_script_event_value *,unsigned char *,uint32_t *,int *);
#endif
