#include "native_speech_player_entity.h"
#include "native_player_owner.h"
#include <errno.h>
struct ssx3_native_speech_entity *ssx3_player_speech_entity(struct ssx3_player *player)
{return player?player->speech_entity:NULL;}
static void unbind(void *receiver)
{
 struct ssx3_native_speech_entity *entity=receiver;
 entity->position.vector=NULL;entity->position.owner=NULL;entity->player=NULL;
}
int ssx3_speech_player_entity_construct(struct ssx3_native_speech_entity *entity,struct ssx3_player *player)
{
 if(!entity||!player||entity->player)return EINVAL;
 entity->player=player;entity->owner.destroy=unbind;entity->owner.receiver=entity;
 atomic_init(&entity->owner.references,1);atomic_init(&entity->retiring,0);
 entity->position.vector=player->motion.position;entity->position.owner=&entity->owner;
 return 0;
}
int ssx3_speech_player_entity_retain(struct ssx3_native_speech_entity *entity)
{
 if(!entity||atomic_load_explicit(&entity->retiring,memory_order_acquire))return EBUSY;
 int error=ssx3_sound_attachment_owner_retain(&entity->owner);if(error)return error;
 if(atomic_load_explicit(&entity->retiring,memory_order_acquire)){
  ssx3_sound_attachment_owner_release(&entity->owner);return EBUSY;
 }
 return 0;
}
int ssx3_speech_player_entity_retain_existing(struct ssx3_native_speech_entity *entity)
{return entity?ssx3_sound_attachment_owner_retain(&entity->owner):EINVAL;}
void ssx3_speech_player_entity_release(struct ssx3_native_speech_entity *entity)
{if(entity)ssx3_sound_attachment_owner_release(&entity->owner);}
int ssx3_speech_player_entity_begin_retire(struct ssx3_native_speech_entity *entity)
{
 if(!entity)return EINVAL;
 if(!atomic_load_explicit(&entity->owner.references,memory_order_acquire))return entity->player?EINVAL:0;
 atomic_store_explicit(&entity->retiring,1,memory_order_release);return 0;
}
int ssx3_speech_player_entity_outstanding(const struct ssx3_native_speech_entity *entity,size_t *loans)
{
 if(!entity||!loans)return EINVAL;
 size_t count=atomic_load_explicit(&entity->owner.references,memory_order_acquire);
 if(!count){if(entity->player)return EINVAL;*loans=0;return 0;}
 *loans=count-1;return 0;
}
int ssx3_speech_player_entity_close(struct ssx3_native_speech_entity *entity)
{
 if(!entity)return EINVAL;
 int error=ssx3_speech_player_entity_begin_retire(entity);if(error)return error;
 size_t expected=1;
 if(!atomic_compare_exchange_strong_explicit(&entity->owner.references,&expected,0,
    memory_order_acq_rel,memory_order_acquire))return expected==0&&!entity->player?0:EBUSY;
 unbind(entity);return 0;
}
