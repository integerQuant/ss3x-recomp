#ifndef SSX3_NATIVE_FE_REWARDS_DATA_H
#define SSX3_NATIVE_FE_REWARDS_DATA_H
#include <stdint.h>
#include <stddef.h>
struct ssx3_character_process;
/* 53870/538D0: raw profile and character indices, not mapped selection. */
int ssx3_fe_rewards_counts(const struct ssx3_character_process *,unsigned profile,
 unsigned character,unsigned kind,uint32_t *unlocked,uint32_t *total,int *error);
/* 53330/53F30. These operate on the live Source-owned raw profile. */
int ssx3_fe_rewards_item(const struct ssx3_character_process *,unsigned profile,unsigned character,
 unsigned kind,size_t index,int *unlocked,int32_t *price,int32_t *peak,int *error);
int ssx3_fe_rewards_purchase(struct ssx3_character_process *,unsigned profile,unsigned character,
 unsigned kind,size_t index,int32_t *remaining,int *error);

#endif
