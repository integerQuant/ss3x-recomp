#ifndef SSX3_NATIVE_PLAYER_SPEECH_LISTENER_H
#define SSX3_NATIVE_PLAYER_SPEECH_LISTENER_H
#include <stdint.h>
struct ssx3_native_game_view_layout;
/* 10C6F0: actual live GameView cameras and Player +180 position, with the
 * process-owned 2FFF2C distance supplied by its actual caller. Native errors
 * remain distinct from the original -1 no-listener result. */
int ssx3_player_speech_listener(const struct ssx3_native_game_view_layout *,const float position[4],float range,int32_t *result);
#endif
