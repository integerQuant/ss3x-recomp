#ifndef SSX3_NATIVE_SPEECH_PLAYER_ENTITY_H
#define SSX3_NATIVE_SPEECH_PLAYER_ENTITY_H
#include "audio/process/sound_context.h"
#include <stdatomic.h>
struct ssx3_player;
/* Actual embedded Player owner; the result is a Source-serialized borrow. */
struct ssx3_native_speech_entity *ssx3_player_speech_entity(struct ssx3_player *);
/* Embedded in the actual Player owner. Timer mappings, in-flight launch and
 * the actual positional monitor retain this one lifetime owner. */
struct ssx3_native_speech_entity {
 struct ssx3_player *player;
 struct ssx3_sound_attachment_owner owner;
 struct ssx3_sound_context_attachment position;
 atomic_uint retiring;
};
int ssx3_speech_player_entity_construct(struct ssx3_native_speech_entity *,struct ssx3_player *);
int ssx3_speech_player_entity_retain(struct ssx3_native_speech_entity *);
/* A previously retained mapping may transfer its existing loan while the
 * enclosing Player is retiring. A raw pointer is not such a loan. */
int ssx3_speech_player_entity_retain_existing(struct ssx3_native_speech_entity *);
void ssx3_speech_player_entity_release(struct ssx3_native_speech_entity *);
/* Close new raw-Player admission before real 110350/Script retirement.
 * Already-owned mapping, voice and monitor loans may still transfer. */
int ssx3_speech_player_entity_begin_retire(struct ssx3_native_speech_entity *);
/* Excludes the enclosing Player's construction reference. The caller holds
 * that reference and serializes logical destruction with the Sound actor. */
int ssx3_speech_player_entity_outstanding(const struct ssx3_native_speech_entity *,size_t *loans);
/* Returns EBUSY while any actual loan remains. No completion or wake is
 * invented: Player and its real parent borrows remain live until retry. */
int ssx3_speech_player_entity_close(struct ssx3_native_speech_entity *);
#endif
