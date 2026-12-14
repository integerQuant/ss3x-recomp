#ifndef SSX3_NATIVE_GAMEPLAY_SOUND_VIEW_H
#define SSX3_NATIVE_GAMEPLAY_SOUND_VIEW_H
#include <stdint.h>
struct ssx3_native_gameplay_state;
struct ssx3_native_game_view_layout;
/* Source-operation borrow of the actual GameModule view and Replay owners.
 * NULL means the actual subowner has not yet been constructed, not a stub. */
int ssx3_native_gameplay_sound_view(const struct ssx3_native_gameplay_state *,
 const struct ssx3_native_game_view_layout **views,const int32_t **phase_state);
struct ssx3_native_replay;
int ssx3_native_gameplay_replay(const struct ssx3_native_gameplay_state *,struct ssx3_native_replay **);
#endif
