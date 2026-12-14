#ifndef SSX3_NATIVE_GAME_SCORE_DEFAULTS_H
#define SSX3_NATIVE_GAME_SCORE_DEFAULTS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_game_score_entry { int32_t score, character; char name[12]; };
/* Native value data decoded once from the original asset container. The
 * process retains this immutable owner through lazy service construction. */
struct ssx3_game_score_defaults { struct ssx3_game_score_entry entries[26][5]; };
/* Only the asset boundary reads serialized executable section metadata.
 * Output is unchanged on malformed input; no game bytes are compiled in. */
int ssx3_game_score_defaults_decode_executable(struct ssx3_game_score_defaults *,
 const void *bytes,size_t length);
#endif
