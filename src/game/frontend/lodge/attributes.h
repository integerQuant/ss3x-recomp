#ifndef SSX3_NATIVE_LODGE_ATTRIBUTES_H
#define SSX3_NATIVE_LODGE_ATTRIBUTES_H
#include <stdint.h>
/* Private B4FA0/B5A00 transaction backing. The owning context retains the
 * actual kind-3 value snapshot and kind-11 profile throughout this operation. */
struct ssx3_lodge_attributes {
 int32_t original[7], tier[7], pending[7], cost, credit;
};
int ssx3_lodge_attributes_open(struct ssx3_lodge_attributes *,const int32_t values[7],int32_t credit,int *error);
/* Original action: -1 left, +1 right. Result is 1 accepted, 0 audible decline,
 * or -1 for the original silent per-tier limit. */
int ssx3_lodge_attributes_step(struct ssx3_lodge_attributes *,unsigned row,int action,int *accepted,int *error);
int ssx3_lodge_attributes_price(const struct ssx3_lodge_attributes *,unsigned row,int32_t *,int *error);
#endif
