#ifndef SSX3_NATIVE_EQUIPMENT_PROFILE_H
#define SSX3_NATIVE_EQUIPMENT_PROFILE_H
#include "frontend/equipment/bolt_equipment.h"
#include <stdint.h>
/* 4D1E0 commits each actual live selection flag to the stored flag. */
int ssx3_native_equipment_profile_commit(struct ssx3_bolt_equipment *);
/* 4D530 sums authored points of every enabled catalog record in source order. */
int ssx3_native_equipment_profile_points(const struct ssx3_bolt_equipment *,int32_t *);
/* 4D280 snapshots all entries, applies the native selection and source
 * default/rule passes, restoring the actual entries on a declined operation. */
int ssx3_native_equipment_profile_select(struct ssx3_bolt_equipment *,int32_t identifier,int enabled,int *accepted);
/* 86170 computes a row point delta against a temporary actual selection. */
int ssx3_native_equipment_profile_preview(struct ssx3_bolt_equipment *,int32_t identifier,int32_t *delta,int *accepted);
/* 866F0 toggles the stored selection bit via 4D280, then commits. */
int ssx3_native_equipment_profile_toggle(struct ssx3_bolt_equipment *,int32_t identifier,int *accepted);
/* 4D5C0 unlocks the requested entry and authored bundled entries, then
 * applies the actual wrapping debit when requested. The credit belongs to
 * the same live profile as the equipment owner. */
int ssx3_native_equipment_profile_purchase(struct ssx3_bolt_equipment *,int32_t identifier,
 uint32_t *credit,int debit,int32_t *remaining);
/* 4CEF0 converts the actual signed record price. */
int32_t ssx3_native_equipment_record_price(const struct ssx3_bolt_detail *);
#endif
