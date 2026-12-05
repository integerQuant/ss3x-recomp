#include "native_player_manager_animation.h"
#include <errno.h>
int ssx3_player_animation_source_construct(struct ssx3_player_animation_source *source,
 struct ssx3_animation_runtime *process)
{
 if(!source||!process)return EINVAL;
 return ssx3_animation_source_construct(&source->owner,process->mapping,process->registry);
}
enum ssx3_animation_runtime_result ssx3_player_animation_source_load(
 struct ssx3_player_animation_source *source,struct ssx3_native_file_channel *channel,const int *priority)
{
 if(!source)return SSX3_ANIMATION_RUNTIME_INVALID;
 return ssx3_animation_source_load(&source->owner,channel,priority,"data/char/anm.big|data/char/basic.afl");
}
enum ssx3_animation_runtime_result ssx3_player_animation_source_unload(
 struct ssx3_player_animation_source *source,struct ssx3_native_file_channel *channel)
{return source?ssx3_animation_source_unload(&source->owner,channel):SSX3_ANIMATION_RUNTIME_INVALID;}
enum ssx3_animation_runtime_result ssx3_player_animation_source_cleanup_archive(
 struct ssx3_player_animation_source *source,struct ssx3_native_file_channel *channel)
{return source?ssx3_animation_source_cleanup_archive(&source->owner,channel):SSX3_ANIMATION_RUNTIME_INVALID;}
enum ssx3_animation_runtime_result ssx3_player_animation_source_close(
 struct ssx3_player_animation_source *source,struct ssx3_native_file_channel *channel)
{
 enum ssx3_animation_runtime_result result=ssx3_player_animation_source_unload(source,channel);
 if(result!=SSX3_ANIMATION_RUNTIME_OK)return result;
 result=ssx3_player_animation_source_cleanup_archive(source,channel);
 if(result!=SSX3_ANIMATION_RUNTIME_OK)return result;
 return ssx3_animation_source_destruct(&source->owner);
}

int ssx3_player_animation_source_close_continue(struct ssx3_player_animation_source *source,struct ssx3_native_file_channel *channel,struct ssx3_sound_cancel_outcome *out)
{
 if(!source||!out)return EINVAL;return ssx3_animation_source_close_continue(&source->owner,channel,out);
}
