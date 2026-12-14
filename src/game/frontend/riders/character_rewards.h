#ifndef SSX3_NATIVE_CHARACTER_REWARDS_H
#define SSX3_NATIVE_CHARACTER_REWARDS_H
#include <stddef.h>
#include <stdint.h>
#include "services/io/scene_sync_io.h"

struct ssx3_character_reward {
 const char *text[3];
 uint32_t value;
};
struct ssx3_character_reward_list {
 struct ssx3_character_reward *items;
 size_t count;
};
struct ssx3_character_rewards {
 struct ssx3_character_reward_list categories[9];
 char *strings;
 unsigned char *input;
 struct ssx3_native_file *file;
 struct ssx3_native_file_result result;
 struct ssx3_native_file_channel *channel;
 int priority;
};
enum ssx3_character_rewards_result {
 SSX3_CHARACTER_REWARDS_OK,SSX3_CHARACTER_REWARDS_INVALID,
 SSX3_CHARACTER_REWARDS_FILE,SSX3_CHARACTER_REWARDS_NOMEM
};
/* 5A0B0(0) and 59D30, with all serialized references admitted once. */
enum ssx3_character_rewards_result ssx3_character_rewards_open(struct ssx3_character_rewards *,
 struct ssx3_native_file_channel *,int priority);
int ssx3_character_rewards_close(struct ssx3_character_rewards *);
#endif
