#ifndef SSX3_NATIVE_SOUND_PLAYER_JUMP_H
#define SSX3_NATIVE_SOUND_PLAYER_JUMP_H
#include <stdint.h>
struct ssx3_native_sound_context;struct ssx3_player;struct ssx3_player_reset_services;
/*117640: actual first-Player and AI grunt bank construction. */
int ssx3_sound_player_grunt_banks(struct ssx3_native_sound_context *,const struct ssx3_player_reset_services *,int *loaded_count);
/*1100B0's authored surface class. mode4 reads Sound's independent override. */
int32_t ssx3_sound_player_surface_class(const struct ssx3_native_sound_context *,const struct ssx3_player *);
/*119880: real contact-depth speech, including mode/listener/mapping gates. */
int ssx3_sound_player_contact_speech(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *);
/*1177D0: selected Player reaction speech and actual positional mapping/queue. */
int ssx3_sound_player_reaction(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *,uint8_t secondary);
/*111060: source active flag, contact speech, and deferred pulse request. */
int ssx3_sound_player_contact(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *);
/*115390: selected-Player gate, old-voice query/monitor retirement, actual
 * positional surface event and111060. Native failures remain owned by the
 * Player's existing launch operation and must not replay this caller. */
int ssx3_sound_player_jump(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *);
/*114F80: clear Human5C40/44; Computer-1 aliases actual race-clock5C3C. */
int ssx3_sound_player_bailout_enter(struct ssx3_native_sound_context *,const struct ssx3_player *);
/*119A20: original bailout-exit positional speech mapping and payload. */
int ssx3_sound_player_bailout_exit(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *);
/*112350/10D2D0: actual crowd reaction cue and Player-stat state reset. */
int ssx3_sound_player_score_reaction(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *,float amount);
/*111180: actual crowd landing cue and positional surface LAND event. */
int ssx3_sound_player_land(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *,float amount);
/*112410: actual positional crash bank event and retained Player lifetime. */
int ssx3_sound_player_crash(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_sound_player_wipeout_speech(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *,int32_t kind,uint8_t force);
/*112630/112940 and1128F0/112C00: actual persistent Player loops. */
int ssx3_sound_player_loop_begin(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *,unsigned slot);
int ssx3_sound_player_loop_end(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *,unsigned slot);
/*113BA0 complete cue/loop/special/stat operation. */
int ssx3_sound_player_recovery(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *);
/*11A190: actual collision grunt and optional authored speech. */
int ssx3_sound_player_collision_reaction(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *,uint8_t speech);
/*10F6E0: shared original five-point Sound interpolation. */
double ssx3_sound_player_volume_curve(const float points[10],float value);
#endif
