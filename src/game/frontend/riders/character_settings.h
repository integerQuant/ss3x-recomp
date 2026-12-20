#ifndef SSX3_NATIVE_CHARACTER_SETTINGS_H
#define SSX3_NATIVE_CHARACTER_SETTINGS_H
#include <stdint.h>
#include "frontend/equipment/bolt_equipment.h"
#include "frontend/riders/character_options.h"

struct ssx3_character_descriptor {
 uint8_t default_enabled, default_marked;
};
struct ssx3_character_mode_defaults {
 int32_t first_slot, second_slot, third_value;
};
/* Process-owned inputs are constructed before the character settings. */
struct ssx3_character_defaults {
 struct ssx3_character_descriptor descriptors[88];
 struct ssx3_character_mode_defaults modes[10];
 struct ssx3_character_option_catalog options;
};
enum {SSX3_GREEN_STATION=17};
struct ssx3_character_record { uint8_t enabled; uint32_t value[2]; };
struct ssx3_character_score { uint8_t state; int8_t selection; uint16_t flags; uint32_t value; };
struct ssx3_character_mode_slot { uint8_t kind, selection, flags; };
enum { SSX3_INBOX_CAPACITY = 25 };
struct ssx3_character_pair { uint32_t value, retained; };
struct ssx3_character_settings {
 struct ssx3_bolt_equipment equipment;
 uint8_t enabled;
 uint16_t current[2], previous[2];
 struct ssx3_character_record records[23];
 uint32_t descriptors[88], selection_flags, return_station;
 uint32_t progress[3];
 struct ssx3_character_score scores[26];
 uint32_t counters[6], secondary_counters[2];
 struct ssx3_character_mode_slot mode_slots[10];
 uint8_t values[7];
 /* 4CA10 initializes the first 15; the save consumer and profile copy retain
  * all 85 live entries, including the 70 not reset by that operation. */
 struct ssx3_character_option options[85];
 uint32_t results[21];
 struct ssx3_character_pair challenges[SSX3_INBOX_CAPACITY];
 /* Only the first 61 bits are reset; six later words are retained. */
 uint32_t challenge_flags, result_flags[8];
 uint8_t result_enabled;
 uint32_t summary, retained_summary, detail[20], detail_count;
};

/* 59800 resets an existing object. Its equipment is established before this
 * call; reset_equipment is the original caller's nonzero reset argument. */
enum ssx3_bolt_result ssx3_character_settings_reset(
 struct ssx3_character_settings *settings,
 const struct ssx3_character_defaults *defaults,
 const uint8_t mode_values[7],unsigned mode, int reset_equipment);
void ssx3_character_settings_close(struct ssx3_character_settings *settings);
/* 58F50 restores equipment flags from their saved-default bit. */
void ssx3_character_equipment_restore_defaults(struct ssx3_character_settings *settings);
void ssx3_character_mode_slots_initialize(struct ssx3_character_settings *,
 const struct ssx3_character_defaults *,unsigned mode);
int ssx3_character_record_set_bit(struct ssx3_character_record *,unsigned bit);
int ssx3_character_record_test_bit(const struct ssx3_character_record *,unsigned bit,int *set);
#endif
