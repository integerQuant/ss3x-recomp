#ifndef SSX3_NATIVE_EQUIPMENT_CATALOG_H
#define SSX3_NATIVE_EQUIPMENT_CATALOG_H
#include "frontend/equipment/bolt_catalog.h"
#include "frontend/equipment/bolt_equipment.h"
#include <stddef.h>
/* 58820 walks the selected mode in source order. Returned indices borrow the
 * catalog owner; the caller must retain that owner through all uses. */
int ssx3_native_equipment_catalog_children(const struct ssx3_bolt_catalog *,unsigned mode,
 int32_t group,int depth,int recurse_groups,size_t *indices,size_t capacity,size_t *count);
/* 586E0 groups by the distinct authored +06 field. */
int ssx3_native_equipment_catalog_group(const struct ssx3_bolt_catalog *,unsigned mode,
 int32_t group,int depth,int recurse_groups,size_t *indices,size_t capacity,size_t *count);
/* 85EB0/85D40/85DF0 construct the actual equip or buy list from the
 * admitted character equipment. Output indices borrow its catalog. */
int ssx3_native_equipment_catalog_list(const struct ssx3_bolt_equipment *,int32_t group,
 int buy_mode,int32_t type_filter,size_t *indices,size_t capacity,size_t *count);
#endif
