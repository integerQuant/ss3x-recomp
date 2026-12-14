#include "scripts/player/player_script.h"
#include "player/animation/assets.h"
#include "scripts/sound/script_sound_resources.h"
#include <errno.h>

/* F78B0/F3EB0 then F78C0/F6B80. Scope loans keep the actual fixed entries
 * and banks live until F6800; retirement refuses at that ownership boundary. */
int ssx3_player_script_bind_assets(struct ssx3_player_script *o,int32_t source_key)
{
 if(!o||!o->animations||!o->sounds||!o->animations->constructed||!o->animations->registry)return EINVAL;
 if(o->settings||o->aux_settings)return EBUSY;
 int error=ssx3_animation_registry_enter(o->animations->registry);if(error)return error;
 o->settings=NULL;
 for(size_t i=0;i<o->animations->count;i++){
  struct ssx3_animation_asset_entry *entry=&o->animations->entries[i];
  if(entry->bank&&entry->source_key==source_key){
   if(entry->scope_users==SIZE_MAX){error=EOVERFLOW;break;}
   ++entry->scope_users;o->settings=entry;break;
  }
 }
 int unlock=ssx3_animation_registry_leave(o->animations->registry);if(error||unlock)return error?error:unlock;
 o->aux_settings=NULL;
 for(size_t i=0;i<o->sounds->count;i++){
  struct ssx3_script_sound_resource *entry=&o->sounds->entries[i];
  if(entry->archive&&entry->source_key==source_key){
   if(entry->scope_users==SIZE_MAX)return EOVERFLOW;
   ++entry->scope_users;o->aux_settings=entry;break;
  }
 }
 return 0;
}

/* F6400 resolves the event's authored ordinal through the actual loaded
 * animation entry; the process registry excludes bank retirement through the
 * whole lookup. No serialized pointer or guessed clip ID is retained. */
int ssx3_player_script_animation_id(struct ssx3_player_script *o,uint32_t ordinal,
 uint32_t *clip,uint8_t *bank)
{
 if(!o||!o->animations||!o->animations->registry||!clip||!bank)return EINVAL;
 int error=ssx3_animation_registry_enter(o->animations->registry);if(error)return error;
 struct ssx3_animation_asset_entry *entry=o->settings;
 if(!entry||!entry->bank||ordinal>=entry->present_count||!entry->present_clips)error=ENODATA;
 else {*clip=entry->present_clips[ordinal];*bank=entry->bank_id;}
 int leave=ssx3_animation_registry_leave(o->animations->registry);
 return error?error:leave;
}

/* F6430 copies the real sound entry's effect ID and preserves the authored
 * instrument ID supplied by the event. */
int ssx3_player_script_sound_id(const struct ssx3_player_script *o,int32_t instrument,
 int32_t *effect,int32_t *resolved_instrument)
{
 if(!o||!o->aux_settings||!o->aux_settings->archive||!effect||!resolved_instrument)return EINVAL;
 *effect=o->aux_settings->effect_id;*resolved_instrument=instrument;return 0;
}
