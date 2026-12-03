#ifndef SSX3_NATIVE_FRONTEND_RULES_H
#define SSX3_NATIVE_FRONTEND_RULES_H
#include <stdint.h>
/* 33923C: two actual twelve-byte player rule records, followed by the
 * process-wide rule flags and value. This owner survives screen replacement. */
struct ssx3_frontend_rule_player {uint32_t flags,word4,word8;};
struct ssx3_frontend_rules {
 struct ssx3_frontend_rule_player player[2];
 uint32_t flags,value;
};
_Static_assert(sizeof(struct ssx3_frontend_rules)==32,"rule owner must contain the eight title words");
/* 9B830/9C190 clear the real 32-byte owner on entry/back. */
void ssx3_frontend_rules_clear(struct ssx3_frontend_rules *);
/* 9A7D0's actual selector-item mutations, including the original low-bit
 * masking. Unsupported selector IDs are source no-ops. */
void ssx3_frontend_rules_set(struct ssx3_frontend_rules *,int32_t selector,uint32_t value);
uint32_t ssx3_frontend_rules_get(const struct ssx3_frontend_rules *,int32_t selector);
/* 9B830 chooses the immutable authored row list from the actual event byte. */
const uint8_t *ssx3_frontend_rules_rows(uint8_t event,unsigned *count);
struct ssx3_frontend_rule_choice {const char *text;uint32_t value;uint8_t localized;};
const struct ssx3_frontend_rule_choice *ssx3_frontend_rule_choices(unsigned rule,unsigned *count);
const char *ssx3_frontend_rule_title(unsigned rule);
const char *ssx3_frontend_rule_help(unsigned rule);
/* 9BBF0 maintains one signed byte per rule while mutually exclusive rules
 * are selected. The screen owner retains these counters across page changes. */
void ssx3_frontend_rules_dependencies(struct ssx3_frontend_rules *,int8_t disabled[14],unsigned selector,uint32_t value);
#endif
