#ifndef SSX3_NATIVE_GAMEPLAY_AWARD_LIST_H
#define SSX3_NATIVE_GAMEPLAY_AWARD_LIST_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_rider_award_results;
struct ssx3_gameplay_award_row {int32_t reward,kind,item;};
int ssx3_gameplay_award_list_collect(const struct ssx3_rider_award_results *,uint32_t,
 struct ssx3_gameplay_award_row *,size_t,size_t *);
#endif
