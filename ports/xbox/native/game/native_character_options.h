#ifndef SSX3_NATIVE_CHARACTER_OPTIONS_H
#define SSX3_NATIVE_CHARACTER_OPTIONS_H
#include <stdint.h>

/* Each option group has its own selected value and two mutable masks. */
struct ssx3_character_option {
 uint8_t kind, selected;
 uint16_t available, unlocked;
};
struct ssx3_character_option_catalog {
 uint16_t choice_count[15];
};
void ssx3_character_options_initialize(struct ssx3_character_option out[15],
 const struct ssx3_character_option_catalog *catalog, unsigned mode);
#endif
