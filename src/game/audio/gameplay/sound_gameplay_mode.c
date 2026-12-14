#include "audio/gameplay/sound_gameplay_mode.h"
#include "audio/process/sound_process.h"
#include "audio/music/countdown_music.h"
#include "audio/sequence/frontend_sequence.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "services/game/game_configuration.h"
#include "services/process/process_callbacks.h"
#include <errno.h>
#include <string.h>

/* 104940 -> 1030B0/104890: reset the current mask and add each actual
 * loaded music entry in order.  The configured and request masks remain
 * separate native Source fields. */
static int apply_mask(struct ssx3_native_sound_context *s,uint64_t mask)
{
 if(s->music.frontend_count>s->music.count||s->music.frontend_count>64)return ENODATA;
 s->playlist_current=0;s->playlist_song_count=0;
 memset(s->playlist_category_count,0,sizeof s->playlist_category_count);
 for(size_t i=0;i<s->music.frontend_count;i++)if(mask&(UINT64_C(1)<<i)){
  s->playlist_current|=UINT64_C(1)<<i;++s->playlist_song_count;
  for(unsigned j=0;j<5;j++)if(s->music.entries[i].categories[j])++s->playlist_category_count[j];
 }
 return 0;
}
static int current_sequence_value(const struct ssx3_native_sound_context *s)
{return s->music.playlist_enabled&&s->music.current_sequence?s->music.current_sequence->last_value:-1;}
static int in_current_mask(const struct ssx3_native_sound_context *s)
{
 /* 212D40 is x86 64-bit shift: counts >=64 yield zero. */
 int32_t n=s->music.current_song;
 return n>=0&&n<64&&(s->playlist_current&(UINT64_C(1)<<(unsigned)n))!=0;
}
static int acquire(struct ssx3_native_sound_context *s,struct ssx3_sound_gameplay_mode_op *op,int *completed)
{
 if(!s||!op||!completed||!s->process||!s->process->callbacks)return EINVAL;
 *completed=0;
 if(!ssx3_process_callbacks_is_actor(s->process->callbacks))return EPERM;
 op->music_pending=0;
 if(s->process->published!=s||s->process->retiring||s->source_stopped)return EBUSY;
 if(op->error||op->cleanup_error)return op->error?op->error:op->cleanup_error;
 return 0;
}
static int done(struct ssx3_sound_gameplay_mode_op *op,int *completed)
{memset(op,0,sizeof *op);*completed=1;return 0;}
static int failed(struct ssx3_sound_gameplay_mode_op *op,int e)
{op->error=e;return e;}
static int mode_music(struct ssx3_native_sound_context *s,struct ssx3_sound_gameplay_mode_op *op,unsigned startup,int *completed)
{
 int retained=0;struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_countdown_music_owned_continue(s,startup,0,0,op,&retained,&child);
 *completed=child.completed;op->music_owned=retained;op->music_pending=child.pending;
 if(child.operation_error&&!op->error)op->error=child.operation_error;if(child.cleanup_error&&!op->cleanup_error)op->cleanup_error=child.cleanup_error;
 if(e&&!child.pending&&!op->error&&!op->cleanup_error)op->error=e;
 return e?e:op->error?op->error:op->cleanup_error;
}
static int config_secondary(struct ssx3_native_sound_context *s,uint8_t *secondary)
{
 struct ssx3_game_configuration *c=NULL;int error=0;
 if(!ssx3_game_services_configuration(s->process->services,&c,&error))return error?error:EIO;
 if(!c)return ENODATA;*secondary=(uint8_t)((c->current.flags>>17)&1u);return 0;
}
/* 10E6B0: phase advances preserve all committed Source stores on failure.
 * Caller owns/pins Sound throughout this operation and any music child. */
int ssx3_sound_gameplay_set_output_mode(struct ssx3_native_sound_context *s,
 struct ssx3_sound_gameplay_mode_op *op,int32_t mode,int *completed)
{
 int e=acquire(s,op,completed);if(e)return e;
 if(!op->phase){if(s->settings.output_mode==mode)return done(op,completed);
  op->kind=1;op->mode=mode;s->settings.output_mode=mode;op->phase=1;
 }else if(op->kind!=1||op->mode!=mode)return EBUSY;
 if(op->phase==1){
  if(mode==0)e=apply_mask(s,s->playlist_saved);
  else if(mode==1||mode==3)e=apply_mask(s,s->request_playlist);
  if(e)return failed(op,e);op->phase=2;
 }
 if(op->phase==2){
  if((uint32_t)mode<=3){uint8_t secondary=0;
   if(mode!=2){e=config_secondary(s,&secondary);if(e)return failed(op,e);}
   e=ssx3_sound_settings_secondary(&s->settings,secondary);if(e)return failed(op,e);
  }
  op->phase=3;
 }
 if(op->phase==3){
  struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();
  if(!p)return failed(op,ENODATA);
  if(!p->gameplay||(uint32_t)mode>3)return done(op,completed);
  int value=current_sequence_value(s),replace=0;
  if(mode==0)replace=s->music.playlist_enabled&&(value==101||value==102||value==103);
  else if(mode==1||mode==3)replace=s->request_playlist&&s->music.playlist_enabled&&value!=1&&value!=2&&value!=3&&(!in_current_mask(s)||value==301);
  else if(mode==2)replace=value!=101&&value!=102&&value!=103;
  if(!replace)return done(op,completed);
  /* Mode2 needs 10DBA0 alone and its following +5BA0/+5B9C stores; do
   * not substitute the 10DE50 random selection. */
  if(mode==2){op->phase=5;}else op->phase=4;
 }
 if(op->phase==5){int child=0;e=mode_music(s,op,2,&child);
  if(e)return e;
  if(!child)return EBUSY;s->challenge_sequence_active=0;s->challenge_sequence_kind=0;return done(op,completed);}
 if(op->phase==4){int child=0;
  e=mode_music(s,op,1,&child);if(e)return e;
  if(!child)return 0;return done(op,completed);
 }
 return EINVAL;
}
/* 10E890 tests the live sequence even when the incoming mask is unchanged. */
int ssx3_sound_gameplay_set_request_list(struct ssx3_native_sound_context *s,
 struct ssx3_sound_gameplay_mode_op *op,uint64_t mask,int *completed)
{
 int e=acquire(s,op,completed);if(e)return e;
 if(!op->phase){op->kind=2;op->mask=mask;op->phase=1;}
 else if(op->kind!=2||op->mask!=mask)return EBUSY;
 if(op->phase==1){int changed=s->request_playlist!=mask;
  if(changed)s->request_playlist=mask;
  if(changed&&(s->settings.output_mode==1||s->settings.output_mode==3)){
   e=apply_mask(s,mask);if(e)return failed(op,e);
  }op->phase=2;
 }
 if(op->phase==2){
  if(s->settings.output_mode!=1&&s->settings.output_mode!=3)return done(op,completed);
  struct ssx3_native_game_process_context *p=ssx3_native_game_process_current();if(!p)return failed(op,ENODATA);
  if(!p->gameplay||!s->music.playlist_enabled)return done(op,completed);
  int v=current_sequence_value(s);
  if(v==1||v==2||v==3||(in_current_mask(s)&&v!=301))return done(op,completed);
  op->phase=3;
 }
 if(op->phase==3){int child=0;e=mode_music(s,op,1,&child);
  if(e)return e;if(!child)return 0;return done(op,completed);
 }
 return EINVAL;
}
