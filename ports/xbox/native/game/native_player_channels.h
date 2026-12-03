#ifndef SSX3_NATIVE_PLAYER_CHANNELS_H
#define SSX3_NATIVE_PLAYER_CHANNELS_H
/* The actual nineteen smoothing channels updated in order by22240. These
 * are game values, not an executable address map. Unknown semantic names
 * retain an ordinal until their authored producers are reconstructed. */
enum ssx3_player_channel_index {
 SSX3_PLAYER_BEND_260,SSX3_PLAYER_CHANNEL_1,SSX3_PLAYER_BEND_278,
 SSX3_PLAYER_BEND_284,SSX3_PLAYER_CAMERA_290,SSX3_PLAYER_CHANNEL_5,
 SSX3_PLAYER_CHANNEL_6,SSX3_PLAYER_CHANNEL_7,SSX3_PLAYER_ROLL_2C0,
 SSX3_PLAYER_CHANNEL_9,SSX3_PLAYER_CHANNEL_10,SSX3_PLAYER_WAKE_2E4,
 SSX3_PLAYER_CHANNEL_12,SSX3_PLAYER_CHANNEL_13,SSX3_PLAYER_CHANNEL_14,
 SSX3_PLAYER_ANIMATION_314,SSX3_PLAYER_ANIMATION_320,SSX3_PLAYER_TWIST_32C,
 SSX3_PLAYER_CHANNEL_18,SSX3_PLAYER_CHANNEL_COUNT
};
struct ssx3_player_channel {float current,step,target;};
/* 20980 explicitly initializes the first seven. The actual enclosing Human
 * and AI allocations are zero-filled; other constructors retain their stores. */
void ssx3_player_channels_construct(struct ssx3_player_channel [SSX3_PLAYER_CHANNEL_COUNT]);
/* 25610 /22F70 reset all19; channel9 has current/target1 and step0. */
void ssx3_player_channels_reset(struct ssx3_player_channel [SSX3_PLAYER_CHANNEL_COUNT]);
/* The channel portion of22240, after its real219B0 operation. */
void ssx3_player_channels_update(struct ssx3_player_channel [SSX3_PLAYER_CHANNEL_COUNT]);
/*1E900 is also used by the embedded Physics pose owner. */
float ssx3_player_channel_approach(float current,float target,float step);
/* The channel portion of2D710; callers retain its other stance effects. */
void ssx3_player_channels_toggle_stance(struct ssx3_player_channel [SSX3_PLAYER_CHANNEL_COUNT]);
#endif
