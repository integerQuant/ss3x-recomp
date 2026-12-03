#include "native_frontend_sequence.h"
#include "native_music_context.h"
#include "native_music_song.h"
#include "native_sound_sequence.h"
#include "native_game_scheduler.h"
#include "native_audio_tick_owner.h"
#include "native_sound_inherited.h"
#include "native_sound_process.h"
#include "native_file_channel.h"
#include "native_renderer_numeric.h"
#include "native_game_random.h"
#include "native_music_voice.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
int ssx3_frontend_sequence_find_song(const struct ssx3_native_music_context *music,
 const char *name,size_t *index)
{
 if(!music||!name||!index)return EINVAL;
 for(size_t i=music->count;i>0;i--)if(strcmp(music->entries[i-1].section,name)==0){
  *index=i-1;return 0;
 }
 return ENOENT;
}
int ssx3_frontend_sequence_load_loop_effect(struct ssx3_sound_sequence *s,struct ssx3_game_random *random,int *error)
{
 if(!s||!error){if(error)*error=EINVAL;return 0;}
 *error=0;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(s->scheduler))){*error=EPERM;return 0;}
 if(s->loop_effect_error){*error=s->loop_effect_error;return 0;}
 if(s->loop_effect_phase==2)return 1;
 if(s->song->loop_count<=0){s->loop_effect_phase=2;return 1;}
 if(!random){*error=EINVAL;return 0;}
 /* The native parser admits the one real inline loop name in this object. */
 if(s->song->loop_count!=1){*error=ENOTSUP;return 0;}
 if(!s->music->channel||!s->music->live_priority||s->resource_index<0){*error=EINVAL;return 0;}
 if(!s->loop_effect_phase){(void)ssx3_game_random_next(random);s->loop_effect_phase=1;}
 size_t a=strlen(s->archive_prefix),b=strlen(s->song->loop_data);
 if(a>SIZE_MAX-b-1){*error=EOVERFLOW;s->loop_effect_error=*error;return 0;}
 char *path=malloc(a+b+1);if(!path){*error=ENOMEM;s->loop_effect_error=*error;return 0;}
 memcpy(path,s->archive_prefix,a);memcpy(path+a,s->song->loop_data,b+1);
 int admitted=0;
 *error=ssx3_sound_loader_load_effect_file(&s->inherited->loader,&s->inherited->effects,
  s->music->channel,(size_t)s->resource_index,path,*s->music->live_priority,0x100,0,&admitted);
 free(path);
 if(*error){s->loop_effect_error=*error;return 0;}
 /* 104A41 commits this state even when the original queue declines. */
 s->transition_state=1;s->loop_effect_phase=2;return 1;
}
int ssx3_frontend_sequence_construct(struct ssx3_sound_sequence **out,
 struct ssx3_native_music_context *music,const struct ssx3_native_music_song *song,
 struct ssx3_native_sound_sequence_owner *players,struct ssx3_audio_channel_actor *actor,
 struct ssx3_native_game_scheduler *scheduler,struct ssx3_sound_inherited *inherited,
 const struct ssx3_audio_event_request *event,
 int32_t resource_index,int8_t level,uint8_t synchronous,int *error)
{
 if(!out||*out||!music||!song||!players||!actor||!scheduler||!inherited||!event||!error){if(error)*error=EINVAL;return 0;}
 *error=0;
 struct ssx3_sound_context *context=&inherited->context;
 if(!context->current||context->depth<0||context->depth>=4||event!=&context->current[context->depth]){*error=EINVAL;return 0;}
 struct ssx3_sound_sequence *s=calloc(1,sizeof *s);
 if(!s){*error=ENOMEM;return 0;}
 *out=s;s->music=music;s->song=song;s->players=players;s->actor=actor;s->scheduler=scheduler;s->inherited=inherited;
 s->primary_result=-1;s->pending_selection=-1;s->last_value=-1;
 s->resource_index=resource_index;s->level=level;s->flag_51=1;s->synchronous=synchronous;
 /* 104C90 calls 189AE0(1,0): 105890 gives 128, then the player
  * overhead and its next-boundary alignment give 432 bytes. */
 s->primary_workspace=malloc(0x28000);
 s->loop_workspace=malloc(432);
 if(!s->primary_workspace||!s->loop_workspace){*error=ENOMEM;return 0;}
 /*104370 authenticates song+8C as Pathlevel;104D3B/104D4E store
  * its integer conversion and divide by100 before the real FF660 effect.
  * The modified current context is then copied into the sequence event. */
 float path_level=ssx3_native_original_i32_f32(song->path_level);
 float scale=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(
  ssx3_native_pc24_load_extended(path_level),100.0f));
 *error=ssx3_sound_context_scale_volume(context,scale);if(*error)return 0;
 s->event=*event;s->last_filter=event->layer.filter_cutoff;
 s->volume_control=context->volume_control[context->depth];
 /*104D5C builds data/ + the selected BIG name + music.inf BASEPATH.
  * BASEPATH owns the archive separator and the internal directory. */
 const char *archive=song->song_big==1?"data/audio/music.big":"data/audio/music2.big";
 size_t archive_bytes=strlen(archive),base_bytes=strlen(music->base_path);
 if(base_bytes>SIZE_MAX-archive_bytes-1){*error=EOVERFLOW;return 0;}
 size_t prefix=archive_bytes+base_bytes,part=strlen(song->path_data);
 if(prefix>=sizeof s->archive_prefix||part>SIZE_MAX-prefix-1){*error=EOVERFLOW;return 0;}
 memcpy(s->archive_prefix,archive,archive_bytes);
 memcpy(s->archive_prefix+archive_bytes,music->base_path,base_bytes+1);
 char *path=malloc(prefix+part+1);
 if(!path){*error=ENOMEM;return 0;}
 memcpy(path,s->archive_prefix,prefix);memcpy(path+prefix,song->path_data,part+1);
 s->load_attempted=1;
 int ok=ssx3_native_music_context_load_sequence(music,path,synchronous);
 free(path);
 if(!ok){*error=music->native_error?music->native_error:EIO;return 0;}
 s->constructor_complete=1;
 /*104DFC..104E09 performs the real synchronous start before105400
  * publishes the sequence; it is not deferred to a later Source update. */
 if(synchronous){int ready=0;if(!ssx3_frontend_sequence_start(s,&ready,error))return 0;
  if(!ready){*error=EAGAIN;return 0;}}
 return 1;
}
/*1039D0 is the already-loaded branch of the same real1038C0 caller. */
static int refresh_sequence(struct ssx3_sound_sequence *s,int *error)
{
 if(!ssx3_native_sound_sequence_primary_filter(s->players,s->song->low_pass,&s->last_filter,error))return 0;
 if(s->flag_48||!s->flag_51)return 1;
 double volume=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(
  ssx3_native_original_i32_f32(s->song->path_level)),100.0f);
 volume=ssx3_native_pc24_mul_extended(volume,ssx3_native_original_i32_f32(s->level));
 if(s->volume_control)volume=ssx3_native_pc24_mul_extended(volume,*s->volume_control);
 float stored=ssx3_native_pc24_store_extended(volume);
 stored=ssx3_native_original_mul_f32(1.0f,stored); /*Authenticated2FFC54.*/
 return ssx3_native_sound_sequence_primary_volume(s->players,stored,error);
}
int ssx3_frontend_sequence_start(struct ssx3_sound_sequence *s,
 int *ready,int *error)
{
 if(!s||!ready||!error||!s->constructor_complete){if(error)*error=EINVAL;return 0;}
 *ready=0;*error=0;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(s->scheduler))){*error=EPERM;return 0;}
 if(s->start_error){*error=s->start_error;return 0;}
 if(s->start_phase==3){if(!refresh_sequence(s,error))return 0;*ready=1;return 1;}
 if(s->start_phase==0){
  if(!ssx3_native_music_context_sequence_ready(s->music,s->synchronous)){
   if(s->music->native_error){*error=s->music->native_error;return 0;}
   return 1;
  }
  const unsigned char *bytes=NULL;size_t size=0;
  if(!ssx3_native_music_context_sequence_data(s->music,&bytes,&size)){
   *error=s->music->native_error?s->music->native_error:EIO;return 0;
  }
  s->loaded=1;
  int e=ssx3_native_audio_actor_lock(s->actor);if(e){*error=e;return 0;}
  int32_t result=-1;int native_error=0;
  int ok=ssx3_native_sound_sequence_load_bank(s->players,bytes,size,&result,&native_error);
  if(ok&&result>=0)s->bank_published=1;
  int release=ssx3_native_audio_actor_unlock(s->actor);
  if(!ok||native_error||release){*error=native_error?native_error:release?release:EIO;s->start_error=*error;return 0;}
  s->start_phase=1;
 }
 if(s->start_phase==1||s->start_phase==2){
  unsigned loop=s->start_phase==2;
  if(loop&&s->song->loop_count<=0){s->start_phase=3;}
  else {
   const char *name=loop?s->song->loop_data:s->song->music_data;
   size_t a=strlen(s->archive_prefix),b=strlen(name);
   if(b>SIZE_MAX-a-1){*error=EOVERFLOW;return 0;}
   char *path=malloc(a+b+1);if(!path){*error=ENOMEM;return 0;}
   memcpy(path,s->archive_prefix,a);memcpy(path+a,name,b+1);
   struct ssx3_native_sequence_player **player=loop?&s->loop:&s->primary;
   int32_t *result=loop?&s->loop_result:&s->primary_result;
   int ok=ssx3_native_sound_sequence_player_create(s->players,player,
    loop?UINT32_C(0x11000002):UINT32_C(0x11000001),path,loop?10:500,
    &s->event,loop?1:2,loop?0:150,
    loop?s->loop_workspace:s->primary_workspace,loop?432:0x28000,
    result,error);
   free(path);
   if(!ok||*error){if(!*error)*error=EIO;s->start_error=*error;return 0;}
   ++s->start_phase;
  }
 }
 /* The original may start both players in this same call. */
 if(s->start_phase==2)return ssx3_frontend_sequence_start(s,ready,error);
 if(s->pending_selection!=-1){
  int32_t ignored=0;int32_t pending=s->pending_selection;
  s->flushing_selection=1;
  int ok=ssx3_frontend_sequence_select(s,pending,1,&ignored,error);
  s->flushing_selection=0;
  if(!ok){s->start_error=*error;return 0;}
  s->pending_selection=-1;
 }
 *ready=1;return 1;
}
int ssx3_frontend_sequence_transition(struct ssx3_sound_sequence *s,int *error)
{
 if(!s||!error){if(error)*error=EINVAL;return 0;}
 *error=0;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(s->scheduler))){*error=EPERM;return 0;}
 /* 104A70 stores this before checking whether the requested effect has
  * reached state one; state two and the no-transition state need no work. */
 s->flag_4c=1;
 if(s->transition_state!=1)return 1;
 if(s->resource_index<0||(size_t)s->resource_index>=s->inherited->effects.count){*error=EINVAL;return 0;}
 struct ssx3_script_sound_effect *effect=&s->inherited->effects.states[s->resource_index];
 if(effect->state!=1)return 1;
 int32_t ignored=0;int completed=0;
 int ok=ssx3_native_sound_sequence_assign_manual(s->players,UINT32_C(0x11000002),0,
  effect->bank_slot,&ignored,&completed,error);
 /* 104ADD stores state two even for a negative game result. */
 if(completed)s->transition_state=2;
 return ok;
}
int ssx3_frontend_sequence_select_attempt(struct ssx3_sound_sequence *s,int32_t selection,
 uint8_t force,int32_t *result,int *completed,int *error)
{
 if(!s||!result||!completed||!error){if(error)*error=EINVAL;return 0;}
 *result=0;*completed=0;*error=0;
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(s->scheduler))){*error=EPERM;return 0;}
 if(s->selection_blocked&&!force){*completed=1;return 1;}
 if(!s->loaded){if(s->pending_selection==-1)s->pending_selection=selection;*completed=1;return 1;}
 int e=ssx3_native_audio_actor_lock(s->actor);if(e){*error=e;return 0;}
 int ok=ssx3_native_sound_sequence_event(s->players,UINT32_MAX,(uint32_t)selection,result,error);
 /* 102D30 ignores the game result; record the actual enqueue before unlock. */
 if(ok&&!*error){*completed=1;if(s->flushing_selection)s->pending_selection=-1;}
 int release=ssx3_native_audio_actor_unlock(s->actor);
 if(!*error)*error=release;
 return ok&&!*error;
}
int ssx3_frontend_sequence_select(struct ssx3_sound_sequence *s,int32_t selection,
 uint8_t force,int32_t *result,int *error)
{int completed=0;return ssx3_frontend_sequence_select_attempt(s,selection,force,result,&completed,error);}
int ssx3_frontend_sequence_fade(struct ssx3_sound_sequence *s,float seconds,int *error)
{
 if(!s||!error){if(error)*error=EINVAL;return 0;}
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(s->scheduler))){*error=EPERM;return 0;}
 if(!ssx3_native_sound_sequence_fade_primary(s->players,UINT32_C(0x11000001),seconds,error))return 0;
 s->flag_48=1;return 1;
}
static int frontend_pause_abort(struct ssx3_sound_sequence *s,int *completed,int *error)
{
 *completed=0;*error=0;if(!s->pause_operation_stage){*completed=1;return 1;}
 if(s->pause_operation_stage==2||s->pause_operation_stage==3){int done=0,native=0;
  int ok=ssx3_native_sound_sequence_pause_mask_cancel(s->players,s,&done,&native);
  if(!done){*error=native?native:EBUSY;return 0;}
  if(!ok&&!s->pause_operation_error)s->pause_operation_error=native?native:EIO;
  s->pause_operation_stage=4;
 }
 if(s->pause_operation_stage==4){int done=0,native=0;
  int ok=ssx3_native_sound_sequence_primary_pause(s->players,!s->pause_operation_direction,&done,&native);
  if(!ok&&!s->pause_operation_error)s->pause_operation_error=native?native:EIO;
  if(!done){*error=native?native:EBUSY;return 0;}}
 *error=s->pause_operation_error;s->pause_operation_error=0;s->pause_operation_stage=0;*completed=1;return *error==0;
}
int ssx3_frontend_sequence_pause_abort(struct ssx3_sound_sequence *s,int *completed,int *error)
{
 if(!s||!completed||!error){if(error)*error=EINVAL;return 0;}
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(s->scheduler))){*completed=0;*error=EPERM;return 0;}
 return frontend_pause_abort(s,completed,error);
}
int ssx3_frontend_sequence_pause(struct ssx3_sound_sequence *s,uint8_t pause,int *error)
{
 if(!s||!error){if(error)*error=EINVAL;return 0;}
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(s->scheduler))){*error=EPERM;return 0;}
 *error=0;if(!s->pause_operation_stage){s->pause_operation_direction=pause!=0;s->pause_operation_stage=1;}
 if(s->pause_operation_direction!=(pause!=0)){*error=EBUSY;return 0;}
 if(s->pause_operation_stage>=3){int done=0;int ok=frontend_pause_abort(s,&done,error);if(!done&&!*error)*error=EBUSY;return ok&&done;}
 if(s->pause_operation_stage==1){int done=0;int ok=ssx3_native_sound_sequence_primary_pause(s->players,pause,&done,error);
  if(done)s->pause_operation_stage=2;
  if(!ok){if(*error!=EBUSY&&*error!=EAGAIN){if(done){s->pause_operation_error=*error;s->pause_operation_stage=3;}else s->pause_operation_stage=0;}return 0;}
  if(!done){*error=EBUSY;return 0;}}
 int done=0;int ok=ssx3_native_sound_sequence_pause_mask_attempt(s->players,s,UINT32_C(0x11000002),pause,&done,error);
 if(done){s->pause_operation_stage=0;return ok;}
 if(!ok&&*error!=EBUSY&&*error!=EAGAIN){s->pause_operation_error=*error;s->pause_operation_stage=3;}
 return 0;
}
int ssx3_frontend_sequence_close(struct ssx3_sound_sequence **slot,int *error)
{
 if(!slot||!*slot||!error){if(error)*error=EINVAL;return 0;}
 struct ssx3_sound_sequence *s=*slot;*error=0;
 if(s->inherited&&s->inherited->owner&&(s->inherited->owner->sound_pause.stage||s->inherited->owner->sound_pause.cleanup_stage)&&s->inherited->owner->sound_pause.sequence==s){*error=EBUSY;return 0;}
 *error=ssx3_native_audio_actor_lock(s->actor);if(*error)return 0;
 int borrowed=s->music_loop_loans!=0;
 *error=ssx3_native_audio_actor_unlock(s->actor);if(*error)return 0;
 if(borrowed){*error=EBUSY;return 0;}
 if(!ssx3_process_callbacks_is_actor(ssx3_native_game_scheduler_callbacks(s->scheduler))){*error=EPERM;return 0;}
 if(s->pause_operation_stage){int done=0;int ok=frontend_pause_abort(s,&done,error);if(!done||!ok)return 0;}
 if(s->close_phase==0){
  *error=ssx3_sound_loader_remove_effect(&s->inherited->loader,&s->inherited->effects,s->resource_index);
  if(*error)return 0;s->close_phase=1;
 }
 if(s->close_phase==1){
  struct ssx3_native_file_result file={0};
  if(!s->primary_remove_done){
   int completed=0;
   int ok=ssx3_native_sound_sequence_remove_mask(s->players,UINT32_C(0x11000001),&s->retiring,&file,&completed,error);
   if(completed)s->primary_remove_done=1;
   if(!ok)return 0;
  }
  if(s->primary){
   if(s->primary_result>=0){*error=EBUSY;return 0;}
   if(!ssx3_native_sound_sequence_player_close(s->players,&s->primary,&file,error))return 0;
  }
  s->close_phase=2;
 }
 if(s->close_phase==2){
  if(s->song->loop_count>0){struct ssx3_native_file_result file={0};
   if(!s->loop_remove_done){
    int completed=0;
    int ok=ssx3_native_sound_sequence_remove_mask(s->players,UINT32_C(0x11000002),&s->retiring,&file,&completed,error);
    if(completed)s->loop_remove_done=1;
    if(!ok)return 0;
   }
   if(s->loop){
    if(s->loop_result>=0){*error=EBUSY;return 0;}
    if(!ssx3_native_sound_sequence_player_close(s->players,&s->loop,&file,error))return 0;
   }
  }
  s->close_phase=3;
 }
 /* The lower owner retains a copied bank if no player was ever admitted;
  * it is process-owned and cannot borrow either workspace or music buffer. */
 s->bank_published=0;
 /* The pending 103480 operation is owned by the containing music context;
  * 102CD0 does not stop it.  Its buffer and callback owners outlive the
  * sequence and are joined by that context's real lifecycle. */
 *error=ssx3_native_audio_actor_lock(s->actor);if(*error)return 0;
 if(s->music->current_sequence==s)s->music->current_sequence=NULL;
 struct ssx3_audio_channel_actor *actor=s->actor;
 free(s->primary_workspace);free(s->loop_workspace);free(s);*slot=NULL;
 *error=ssx3_native_audio_actor_unlock(actor);return !*error;
}
