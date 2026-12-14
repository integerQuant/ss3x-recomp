#ifndef SSX3_NATIVE_ACTION_LEXER_H
#define SSX3_NATIVE_ACTION_LEXER_H
#include <stddef.h>
#include <stdint.h>
/* The preprocessed byte owner remains live for the entire compilation. */
struct ssx3_action_lexer {
 const unsigned char *bytes;size_t size,position;
 uint32_t line;char source[128];
 uint32_t token;char spelling[64];float number;unsigned char had_error;
};
void ssx3_action_lexer_initialize(struct ssx3_action_lexer *,const void *,size_t);
/* Returns zero only for a real native conversion failure. Source lexical
 * errors are token 1; EOF is token 0; numeric literals are token 11. */
int ssx3_action_lexer_next(struct ssx3_action_lexer *);
/* The original 213119 `%f` conversion is a separate native numeric join.
 * The lexer calls it at the source token-publication point. */
int ssx3_native_action_decimal_float(const char *text,float *value);
#endif
