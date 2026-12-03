#ifndef SSX3_NATIVE_AUDIO_CONFIG_PARSER_H
#define SSX3_NATIVE_AUDIO_CONFIG_PARSER_H
#include <stddef.h>
#include <stdint.h>
/* Cursor borrows the actual retained 101E60 file bytes. The file owner must
 * remain alive and immutable until all parser operations have completed. */
struct ssx3_audio_config_parser {const char *p,*end;};
int ssx3_audio_config_equal(const char *,size_t,const char *);
/* next section: 1 found, 0 EOF, -1 malformed; token: 1 found, 0 section/end. */
int ssx3_audio_config_section(struct ssx3_audio_config_parser *,const char **,size_t *);
int ssx3_audio_config_token(struct ssx3_audio_config_parser *,const char **,size_t *);
/* Source key must already have matched. Destination bounds are established
 * once at this load boundary; invalid or unsupported input reports errno. */
int ssx3_audio_config_quoted(struct ssx3_audio_config_parser *,char *,size_t);
int ssx3_audio_config_integer_value(struct ssx3_audio_config_parser *,int32_t *);
int ssx3_audio_config_float_value(struct ssx3_audio_config_parser *,float *);
#endif
