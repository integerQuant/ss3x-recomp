#include "replay/replay_file.h"
#include "player/manager/selection.h"
#include "services/game/game_services.h"
#include "services/modes/game_mode.h"
#include "services/process/game_process_context.h"
#include "services/process/system_manager.h"
#include "services/game/game_services_data.h"
#include "services/game/game_configuration.h"
#include "services/game/game_score_defaults.h"
#include "services/saves/game_save_restore.h"
#include "services/saves/game_save_encode.h"
#include "frontend/riders/character_process.h"
#include "player/state/owner.h"
#include "frontend/equipment/bolt_catalog.h"
#include "audio/process/sound_process.h"
#include "gameplay/awards/apply.h"
#include "gameplay/metrics/metrics.h"
#include "gameplay/session/owner.h"
#include "frontend/startup/owner.h"
#include "player/manager/manager.h"
#include "replay/replay_owner.h"
#include "replay/replay_frames.h"
#include "scripts/world/replay.h"
#include "scripts/world/process.h"
#include "gameplay/world/world.h"
#include "services/modes/mode_result_service.h"
#include "gameplay/awards/complete.h"
#include "frontend/mountain/map.h"
#include "rendering/textures/map_textures.h"
#include "gameplay/awards/notices.h"
#include "gameplay/awards/career.h"
#include <errno.h>
#include <pthread.h>
#include "services/process/execution_manager.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/first_state_context.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The original service objects' common mutable member is permission to store
 * their live game values. Their data lives in the actual process owners below,
 * not an address arena or a copied representation of their vtables. */
struct service { unsigned char writable; };
struct award_service {struct service common;struct ssx3_mode_award_words words;};
struct kind10_service {struct service common;int32_t flag8;unsigned flag8_initialized;};
struct provider {
 struct ssx3_game_configuration *configuration;
 struct ssx3_character_process *characters;
};
struct ssx3_game_services_owner {
 pthread_t source_thread;
 struct ssx3_native_execution_manager **execution_slot;
 struct ssx3_native_file_channel *files;
 const int *live_priority;
 struct ssx3_native_game_process_context *process;
 struct ssx3_game_mode_process *mode;
 struct ssx3_game_configuration *configuration;
 struct ssx3_game_services_data *data;
 struct ssx3_bolt_catalog catalog;
 struct ssx3_character_process *characters;
 const struct ssx3_game_score_defaults *score_defaults;
 const struct ssx3_map_texture_catalog *map_catalog;
 struct ssx3_game_score_entry scores[26][5];
 struct service *services[14];
 struct provider *providers[3],*current;
 unsigned constructing,ready,active_calls,closing,state_load_loan;const void *replay_file_borrower;
 struct ssx3_game_save_stream *declined_stream;
 struct ssx3_native_file_result file_failure;
 int error;
};

int ssx3_game_services_restore_settings(struct ssx3_game_services_owner *owner,
 const void *bytes,size_t length,int *accepted,int *error)
{
 if(!accepted||!error)return 0;*accepted=0;*error=0;
 if(!owner||!bytes){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!owner->ready||owner->closing||!owner->characters){*error=EBUSY;return 0;}
 ++owner->active_calls;
 int okay=ssx3_game_save_restore_settings(owner->configuration,owner->scores,
  owner->characters,owner->data,bytes,length,accepted,error);
 --owner->active_calls;return okay;
}
int ssx3_game_services_restore_profile(struct ssx3_game_services_owner *owner,
 unsigned profile,const void *bytes,size_t length,int *accepted,int *error)
{
 if(!accepted||!error)return 0;*accepted=0;*error=0;
 if(!owner||!bytes||profile>=3){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!owner->ready||owner->closing||!owner->characters){*error=EBUSY;return 0;}
 ++owner->active_calls;
 int okay=ssx3_game_save_restore_profile(owner->characters,owner->data,profile,bytes,length,accepted,error);
 --owner->active_calls;return okay;
}
int ssx3_game_services_restore_state(struct ssx3_game_services_owner *owner,
 struct ssx3_frontend_rules *rules,const void *bytes,size_t length,int *accepted,int *error)
{
 if(!accepted||!error)return 0;*accepted=0;*error=0;
 if(!owner||!rules||!bytes){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!owner->ready||owner->closing||!owner->characters){*error=EBUSY;return 0;}
 ++owner->active_calls;
 int okay=ssx3_game_save_restore_state(owner->characters,owner->data,rules,bytes,length,accepted,error);
 --owner->active_calls;return okay;
}
int ssx3_game_services_state_buffer_open(struct ssx3_game_services_owner *owner,size_t size,uint8_t **bytes,int *error)
{
 if(!error||!bytes)return 0;*error=0;*bytes=NULL;
 if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!owner->ready||owner->closing){*error=EBUSY;return 0;}
 if(owner->state_load_loan||owner->replay_file_borrower){*error=EBUSY;return 0;}
 if(!ssx3_replay_payload_valid(size)){*error=EINVAL;return 0;}
 if(!ssx3_game_services_data_stream_open(owner->data,size,bytes)){*error=ENOMEM;return 0;}
 owner->state_load_loan=1;++owner->active_calls;
 return 1;
}
int ssx3_game_services_state_buffer_release(struct ssx3_game_services_owner *owner,int discard,int *error)
{
 if(!error)return 0;*error=0;
 if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!owner->ready||owner->closing){*error=EBUSY;return 0;}
 if(!owner->state_load_loan){*error=EINVAL;return 0;}
 free(owner->declined_stream);owner->declined_stream=NULL;
 if(discard)ssx3_game_services_data_stream_close(owner->data);
 owner->state_load_loan=0;--owner->active_calls;return 1;
}
int ssx3_game_services_state_buffer_decline(struct ssx3_game_services_owner *owner,int *error)
{
 if(!error)return 0;*error=0;
 if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!owner->ready||owner->closing||!owner->state_load_loan||owner->declined_stream){*error=EBUSY;return 0;}
 owner->declined_stream=ssx3_game_services_data_stream_unpublish(owner->data);
 if(!owner->declined_stream){*error=EINVAL;return 0;}return 1;
}
int ssx3_game_services_save_context_close(struct ssx3_game_services_owner *owner,int discard_replay,int *error)
{
 if(!error)return 0;*error=0;
 if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!owner->ready||owner->closing||owner->state_load_loan||owner->active_calls){*error=EBUSY;return 0;}
 if(discard_replay&&owner->replay_file_borrower){*error=EBUSY;return 0;}
 if(discard_replay)ssx3_game_services_data_stream_close(owner->data);
 ssx3_game_services_data_snapshot_close(owner->data);return 1;
}
int ssx3_game_services_encode_settings(struct ssx3_game_services_owner *owner,
 const void **bytes,size_t *length,int *error)
{
 if(!error||!bytes||!length)return 0;*error=0;*bytes=NULL;*length=0;
 if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!owner->ready||owner->closing||!owner->characters){*error=EBUSY;return 0;}
 ++owner->active_calls;
 int okay=ssx3_game_save_encode_settings(owner->configuration,owner->scores,
  owner->characters,owner->data,bytes,length,error);
 --owner->active_calls;return okay;
}
int ssx3_game_services_encode_profile(struct ssx3_game_services_owner *owner,unsigned profile,
 const void **bytes,size_t *length,int *error)
{
 if(!error||!bytes||!length)return 0;*error=0;*bytes=NULL;*length=0;
 if(!owner||profile>=3){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!owner->ready||owner->closing||!owner->characters){*error=EBUSY;return 0;}
 ++owner->active_calls;
 int okay=ssx3_game_save_encode_profile(owner->characters,owner->data,profile,bytes,length,error);
 --owner->active_calls;return okay;
}

static int fail(struct ssx3_game_services_owner *owner,int error)
{ owner->error=error?error:EIO;return 0; }
static int bolt_error(enum ssx3_bolt_result result,
 const struct ssx3_native_file_result *file)
{
 if(result==SSX3_BOLT_NOMEM)return ENOMEM;
 if(result==SSX3_BOLT_BUSY)return EBUSY;
 if(result==SSX3_BOLT_FILE) {
  if(file->native_error)return file->native_error;
  switch(file->status) {
  case SSX3_NATIVE_FILE_NOT_FOUND:return ENOENT;
  case SSX3_NATIVE_FILE_RESOURCE:return ENOMEM;
  case SSX3_NATIVE_FILE_UNSUPPORTED:return ENOTSUP;
  case SSX3_NATIVE_FILE_STOPPED:return ECANCELED;
  case SSX3_NATIVE_FILE_PRIORITY:return EAGAIN;
  default:return EIO;
  }
 }
 return EINVAL;
}
int ssx3_game_services_create(struct ssx3_game_services_owner **slot,
 struct ssx3_native_file_channel *files,const int *priority,struct ssx3_native_game_process_context *process,
 struct ssx3_game_configuration *configuration,struct ssx3_game_services_data *data,
 const struct ssx3_game_score_defaults *defaults,const struct ssx3_map_texture_catalog *catalog,int *error)
{
 if(error)*error=0;
 if(!slot||*slot||!files||!priority||!process||!configuration||!data||!defaults||!catalog){if(error)*error=EINVAL;return 0;}
 if(data->owner){if(error)*error=EBUSY;return 0;}
 struct ssx3_game_services_owner *owner=calloc(1,sizeof *owner);
 if(!owner){if(error)*error=ENOMEM;return 0;}
 owner->source_thread=pthread_self();owner->files=files;owner->live_priority=priority;owner->process=process;process->system_manager_borrowers++;owner->mode=&process->game_mode;data->mode_selection=&owner->mode->selection;owner->mode->service_borrowers++;
 owner->configuration=configuration;owner->score_defaults=defaults;owner->map_catalog=catalog;owner->data=data;data->owner=owner;*slot=owner;return 1;
}
static int initialize(struct ssx3_game_services_owner *owner)
{
 static const unsigned constructor_order[14]={0,1,2,3,4,5,6,7,8,9,10,11,12,13};
 if(!owner||owner->closing)return 0;
 if(owner->ready)return 1;
 if(owner->error)return 0;
 if(owner->constructing)return fail(owner,EBUSY);
 owner->constructing=1;
 /* 4B000 first performs 4A5A0, including 57C80's actual catalog loading. */
 enum ssx3_bolt_result result=ssx3_bolt_catalog_load(&owner->catalog,owner->files,owner->live_priority);
 if(result!=SSX3_BOLT_OK){
  if(result==SSX3_BOLT_FILE)owner->file_failure=owner->catalog.last_failure;
  return fail(owner,bolt_error(result,&owner->catalog.last_failure));
 }
 if(owner->error)return 0;
 owner->characters=malloc(sizeof *owner->characters);
 if(!owner->characters)return fail(owner,ENOMEM);
 ssx3_character_process_construct(owner->characters);
 result=ssx3_character_process_open(owner->characters,&owner->catalog,owner->files,*owner->live_priority);
 if(result!=SSX3_BOLT_OK) {
  const struct ssx3_native_file_result *file=&owner->characters->database_file.result;
  if(!file->status&&!file->native_error)file=&owner->characters->rewards.result;
  if(result==SSX3_BOLT_FILE)owner->file_failure=*file;
  return fail(owner,bolt_error(result,file));
 }
 if(owner->error)return 0;
 memcpy(owner->scores,owner->score_defaults->entries,sizeof owner->scores);
 /* These are actual service allocations, in the game's constructor order.
  * The effectful constructors use the same native profile/control data later
  * consumed by their typed service callers. A failure never publishes ready. */
 for(unsigned i=0;i<14;i++) {
  unsigned kind=constructor_order[i];
  /*52390 initializes the common flag but leaves amount/medal untouched;
   *their real producers are52EC0 and54490. */
  if(kind==13){
   struct award_service *award=malloc(sizeof *award);
   if(award){award->common.writable=0;award->words.initialized=0;}
   owner->services[kind]=award?&award->common:NULL;
  }else if(kind==10){
   struct kind10_service *profile=malloc(sizeof *profile);
   if(profile){profile->common.writable=0;profile->flag8_initialized=0;}
   owner->services[kind]=profile?&profile->common:NULL;
  }else owner->services[kind]=calloc(1,sizeof *owner->services[kind]);
  if(!owner->services[kind])return fail(owner,ENOMEM);
  if(kind==4){
   if(!owner->process->system_manager)return fail(owner,EFAULT);
   ssx3_game_configuration_defaults(owner->configuration,owner->process->system_manager->video_mode);
  }
  else if(!ssx3_game_services_data_initialize(owner->data,owner->characters,kind))
   return fail(owner,EINVAL);
 }
 for(unsigned i=0;i<3;i++) {
  owner->providers[i]=malloc(sizeof *owner->providers[i]);
  if(!owner->providers[i])return fail(owner,ENOMEM);
  owner->providers[i]->configuration=owner->configuration;
  owner->providers[i]->characters=owner->characters;
 }
 owner->current=owner->providers[0];
 /* 4B8E0 enables the twelve actual library service owners. */
 static const unsigned library_writable[]={0,1,2,3,4,5,7,9,6,11,12,13};
 for(unsigned i=0;i<sizeof library_writable/sizeof *library_writable;i++)
  owner->services[library_writable[i]]->writable=1;
 owner->constructing=0;owner->ready=1;return 1;
}
static int ensure_source(struct ssx3_game_services_owner *owner)
{return initialize(owner);}

/* 58AB0 follows the actual catalog parent identifiers in the record's mode. */
static int cheat_group_matches(const struct ssx3_bolt_catalog *catalog,size_t index,int *matches)
{
 for(size_t visited=0;visited<=catalog->record_count;visited++){
  const struct ssx3_bolt_detail *detail=&catalog->details[index];
  int parent=detail->group;if(parent==3){*matches=1;return 1;}
  if(parent==-1){*matches=0;return 1;}
  if(detail->mode<0||(unsigned)detail->mode>=SSX3_BOLT_MODES)return 0;
  struct ssx3_bolt_span span=catalog->primary[(unsigned)detail->mode];
  if(span.first>catalog->record_count||span.count>catalog->record_count-span.first)return 0;
  size_t next=span.first;
  while(next<span.first+span.count&&catalog->records[next].equipment_id!=parent)++next;
  if(next==span.first+span.count){*matches=0;return 1;}
  index=next;
 }
 return 0;
}
static void cheat_detail_bit(struct ssx3_character_settings *profile,unsigned bit)
{if(bit<640)profile->detail[bit/32]|=UINT32_C(1)<<(bit%32);
 else profile->detail_count|=UINT32_C(1)<<(bit-640);}
static int cheat_detail_test(const struct ssx3_character_settings *profile,unsigned bit)
{return bit<640?(profile->detail[bit/32]>>(bit%32))&1u:(profile->detail_count>>(bit-640))&1u;}

int ssx3_game_services_apply_cheat(struct ssx3_game_services_owner *owner,
 const struct ssx3_native_sound_context *sound,const char *text,int *recognized,int *error)
{
 if(!error||!recognized)return 0;*error=0;*recognized=0;
 if(!owner||!text){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 ++owner->active_calls;
 if(!initialize(owner)){*error=owner->closing?EBUSY:owner->error?owner->error:EIO;goto fail_cheat;}
 size_t length=strlen(text);if(length>=128){*error=ERANGE;goto fail_cheat;}
 char lower[128];for(size_t i=0;i<=length;i++){
  unsigned char c=(unsigned char)text[i];lower[i]=(char)(c>='A'&&c<='Z'?c+('a'-'A'):c);
 }
 uint32_t hash=ssx3_ui_name_id(lower);
 struct ssx3_character_process *characters=owner->current->characters;
 if(!characters){*error=EINVAL;goto fail_cheat;}
 static const struct {uint32_t hash;unsigned id;} unlocks[]={
  {0x0007e68d,11},{0x0699649f,13},{0x080c4f45,15},{0x0fa26044,17},
  {0x0539ab42,10},{0x061c8197,18},{0x064694e5,19},{0x03f22e2b,20},
  {0x0cd28689,21},{0x0b582d1c,22},{0x01cb90e5,23},{0x0715e0e4,24},
  {0x00f3223e,25},{0x0eafc69e,27},{0x0dd36d88,28},{0x00de3475,26}};
 for(size_t i=0;i<sizeof unlocks/sizeof *unlocks;i++)if(hash==unlocks[i].hash){
  for(unsigned mode=0;mode<10;mode++)cheat_detail_bit(&characters->profiles[0][mode],39*8+unlocks[i].id-10);
  *recognized=1;goto done_cheat;
 }
 if(hash==0x082de683||hash==0x04b1ff67){
  uint32_t mask=hash==0x082de683?0x1000u:0x3000u;
  for(unsigned mode=0;mode<10;mode++)characters->profiles[0][mode].selection_flags&=~mask;
  *recognized=1;goto done_cheat;
 }
 if(hash==0x061f9f02){
  if(!sound){*error=EINVAL;goto fail_cheat;}
  int32_t count;uint32_t count_bits=sound->music.frontend_count;
  memcpy(&count,&count_bits,sizeof count);
  for(unsigned mode=0;mode<10;mode++){
   struct ssx3_character_settings *p=&characters->profiles[0][mode];uint64_t mask=0;
   for(int32_t song=0;song<count;song++)if((unsigned)song<64){
    uint64_t bit=UINT64_C(1)<<(unsigned)song;mask|=bit;
    p->detail[16]|=(uint32_t)bit;p->detail[17]|=(uint32_t)(bit>>32);
   }
   p->detail[18]=(uint32_t)mask;p->detail[19]=(uint32_t)(mask>>32);
  }
  *recognized=1;goto done_cheat;
 }
 static const struct {uint32_t hash;unsigned category,offset,unlock;} rewards[]={
  {0x05b65653,3,0,20},{0x0a0cf7c4,4,6,17},{0x0b5d8914,5,21,22},
  {0x0717257d,6,34,0},{0x074f6cf4,7,35,19}};
 for(size_t r=0;r<sizeof rewards/sizeof *rewards;r++)if(hash==rewards[r].hash){
  size_t count=characters->rewards.categories[rewards[r].category].count;
  if(count>672u-rewards[r].offset*8u){*error=ERANGE;goto fail_cheat;}
  for(size_t item=0;item<count;item++)for(unsigned mode=0;mode<10;mode++){
   struct ssx3_character_settings *p=&characters->profiles[0][mode];
   cheat_detail_bit(p,rewards[r].offset*8u+(unsigned)item);
   if(rewards[r].unlock){size_t j=0;for(;j<count;j++){
     unsigned bit=rewards[r].offset*8u+(unsigned)j;
     if(!cheat_detail_test(p,bit))break;
    }
    if(j==count)cheat_detail_bit(p,39*8u+rewards[r].unlock-10u);
   }
  }
  *recognized=1;goto done_cheat;
 }
 if(hash==0x0bcf3974||hash==0x070694d5){
  struct ssx3_bolt_catalog *catalog=&owner->catalog;
  for(unsigned profile=0;profile<3;profile++)for(unsigned mode=0;mode<10;mode++){
   struct ssx3_bolt_span span=catalog->primary[mode];
   if(span.first>catalog->record_count||span.count>catalog->record_count-span.first){*error=EINVAL;goto fail_cheat;}
   struct ssx3_bolt_equipment *equipment=&characters->profiles[profile][mode].equipment;
   for(size_t i=span.first;i<span.first+span.count;i++){
    int type=catalog->details[i].type;
    if(type!=1&&(hash==0x070694d5||(type!=2&&type!=3)))continue;
    if(hash==0x0bcf3974){int match=0;if(!cheat_group_matches(catalog,i,&match)){*error=EINVAL;goto fail_cheat;}if(!match)continue;}
    int id=catalog->records[i].equipment_id;
    if(id<0||(size_t)id>=equipment->reverse_count||!equipment->reverse){*error=EINVAL;goto fail_cheat;}
    int entry=equipment->reverse[id];if(entry<0||(size_t)entry>=equipment->count){*error=EINVAL;goto fail_cheat;}
    equipment->entries[entry].attributes|=2u;
   }
  }
  *recognized=1;
 }
done_cheat:
 --owner->active_calls;return 1;
fail_cheat:
 --owner->active_calls;return 0;
}
static int configuration_source(struct ssx3_game_services_owner *owner,
 struct ssx3_game_configuration **out)
{
 if(!out)return owner?fail(owner,EINVAL):0;
 if(!initialize(owner))return 0;
 *out=owner->current->configuration;return 1;
}
static int characters_source(struct ssx3_game_services_owner *owner,
 struct ssx3_character_process **out)
{
 if(!out)return owner?fail(owner,EINVAL):0;
 if(!initialize(owner))return 0;
 *out=owner->current->characters;return 1;
}
int ssx3_game_services_bind_execution(struct ssx3_game_services_owner *owner,
 struct ssx3_native_execution_manager **slot)
{
 if(!owner||!slot||!*slot)return EINVAL;
 if(!pthread_equal(owner->source_thread,pthread_self()))return EPERM;
 if(owner->execution_slot&&owner->execution_slot!=slot)return EBUSY;
 owner->execution_slot=slot;return 0;
}
struct services_call {
 struct ssx3_game_services_owner *owner;
 struct ssx3_game_configuration **configuration;
 struct ssx3_character_process **characters;
 int result,native_error;
 int32_t mode_value;int32_t *flag8_value;int *game_result,*kind0_present;
 uint8_t *playback;
 const char *track_text;
};
static void finish_service_call(struct services_call *call)
{
 if(!call->result)call->native_error=call->owner->closing?EBUSY:
  call->owner->error?call->owner->error:EIO;
 --call->owner->active_calls;
}
static void ensure_on_source(void *context)
{struct services_call *call=context;++call->owner->active_calls;call->result=ensure_source(call->owner);finish_service_call(call);}
static void configuration_on_source(void *context)
{struct services_call *call=context;++call->owner->active_calls;call->result=configuration_source(call->owner,call->configuration);finish_service_call(call);}
static void characters_on_source(void *context)
{struct services_call *call=context;++call->owner->active_calls;call->result=characters_source(call->owner,call->characters);finish_service_call(call);}
/* 57D2F/4BD20(1)/4BB70, followed by 51040 and conditional 51000.
 * These existing getters read the current kind-1 snapshot at the supplied
 * source player index, rather than the separate active-selection mapping. */
static int equipment_selectors_open(void *context)
{
 struct ssx3_game_services_owner *owner=context;
 return owner->current&&owner->services[1]&&owner->data?0:ENODATA;
}
static int equipment_selector_variant(void *context,unsigned player,int32_t *value)
{
 int error=0;return ssx3_game_services_character_variant(context,player,value,&error)?0:error?error:EIO;
}
static int equipment_selector_character(void *context,unsigned player,int32_t *value)
{
 int error=0;return ssx3_game_services_current_character(context,player,value,&error)?0:error?error:EIO;
}
static void equipment_prepare_on_source(void *context)
{
 struct services_call *call=context;struct ssx3_game_services_owner *owner=call->owner;
 ++owner->active_calls;
 if(!initialize(owner)){finish_service_call(call);return;}
 if(!owner->current||!owner->services[9]||!owner->current->characters){
  call->native_error=ENODATA;--owner->active_calls;return;
 }
 struct ssx3_character_equipment_selectors selectors={owner,equipment_selectors_open,
  equipment_selector_variant,equipment_selector_character};
 int selector_error=0;
 enum ssx3_bolt_result result=ssx3_character_prepare_game_equipment(owner->current->characters,&selectors,&selector_error);
 if(result!=SSX3_BOLT_OK){
  call->native_error=selector_error?selector_error:result==SSX3_BOLT_NOMEM?ENOMEM:result==SSX3_BOLT_BUSY?EBUSY:EINVAL;
  --owner->active_calls;return;
 }
 call->result=1;--owner->active_calls;
}
static void kind0_present_on_source(void *context)
{
 struct services_call *call=context;struct ssx3_game_services_owner *owner=call->owner;
 ++owner->active_calls;call->result=ensure_source(owner);
 if(call->result)*call->kind0_present=owner->current&&owner->services[0];
 finish_service_call(call);
}
/* 4BBD0 calls the outgoing provider's +8 before publishing the new
 * provider, then its +C. Lists reflect each actual ordered byte store. */
static void provider_writable(struct ssx3_game_services_owner *owner,unsigned provider,int active)
{
 static const unsigned library[]={0,1,2,3,4,5,7,9,6,11,12,13};
 static const unsigned race_leave[]={4,8,9,1,0,10,11,12,13,5};
 static const unsigned race_enter[]={4,8,9,10,11,12,13,5};
 static const unsigned prerace[]={1,2,3,4,5,7,9,6,11,12,13};
 const unsigned *list=library;size_t count=sizeof library/sizeof *library;
 if(provider==1){list=active?race_enter:race_leave;count=active?sizeof race_enter/sizeof *race_enter:sizeof race_leave/sizeof *race_leave;}
 else if(provider==2){list=prerace;count=sizeof prerace/sizeof *prerace;}
 for(size_t i=0;i<count;i++)owner->services[list[i]]->writable=(unsigned char)active;
}
static void select_provider_on_source(void *context)
{
 struct services_call *call=context;struct ssx3_game_services_owner *owner=call->owner;
 ++owner->active_calls;
 if(!initialize(owner)){finish_service_call(call);return;}
 unsigned selected=(unsigned)call->mode_value,old=0;
 while(old<3&&owner->providers[old]!=owner->current)++old;
 if(selected>=3||old>=3){call->native_error=EINVAL;--owner->active_calls;return;}
 if(old!=selected){provider_writable(owner,old,0);owner->current=owner->providers[selected];provider_writable(owner,selected,1);}
 call->result=1;--owner->active_calls;
}
static void override_track_on_source(void *context)
{
 struct services_call *call=context;struct ssx3_game_services_owner *owner=call->owner;
 ++owner->active_calls;
 if(initialize(owner)){
  call->native_error=ssx3_game_mode_set_track(owner->mode,call->track_text);
  call->result=call->native_error==0;
  --owner->active_calls;
 }else finish_service_call(call);
}
static int invoke_service(struct services_call *call,void (*operation)(void *),int *error)
{
 if(!error)return 0;*error=0;
 struct ssx3_game_services_owner *owner=call->owner;if(!owner){*error=EINVAL;return 0;}
 if(pthread_equal(owner->source_thread,pthread_self())){operation(call);*error=call->native_error;return call->result;}
 struct ssx3_native_execution_manager **slot=owner->execution_slot;
 if(!slot||!*slot){*error=EPERM;return 0;}
 if(!ssx3_native_execution_manager_call_source(*slot,operation,call,error))return 0;
 *error=call->native_error;return call->result;
}
struct course_descriptor_call {struct services_call base;int32_t key;int32_t *count;struct ssx3_course_descriptor *descriptor;};
static void course_descriptor_on_source(void *context)
{
 struct course_descriptor_call *call=context;struct ssx3_game_services_owner *owner=call->base.owner;
 ++owner->active_calls;
 if(!initialize(owner)){finish_service_call(&call->base);return;}
 if(!owner->current||!owner->services[10]){call->base.native_error=ENODATA;--owner->active_calls;return;}
 unsigned i=0;while(i<22&&owner->map_catalog->maps[i].key!=call->key)++i;
 if(call->count){uint32_t bits=i<22?owner->map_catalog->maps[i].tail[0]:0;memcpy(call->count,&bits,4);}
 if(call->descriptor)*call->descriptor=owner->map_catalog->maps[i<22?i:0];
 call->base.result=1;--owner->active_calls;
}
int ssx3_game_services_course_count(struct ssx3_game_services_owner *owner,int32_t key,int32_t *out)
{
 if(!out)return EINVAL;int error=0;struct course_descriptor_call call={.base={.owner=owner},.key=key,.count=out};
 return invoke_service(&call.base,course_descriptor_on_source,&error)?0:error;
}
int ssx3_game_services_course_descriptor(struct ssx3_game_services_owner *owner,int32_t key,struct ssx3_course_descriptor *out)
{
 if(!out)return EINVAL;int error=0;struct course_descriptor_call call={.base={.owner=owner},.key=key,.descriptor=out};
 return invoke_service(&call.base,course_descriptor_on_source,&error)?0:error;
}
static void kind10_flag8_set_on_source(void *context)
{
 struct services_call *call=context;struct ssx3_game_services_owner *owner=call->owner;
 ++owner->active_calls;
 if(!initialize(owner)){finish_service_call(call);return;}
 if(!owner->current||!owner->services[10]){call->native_error=ENODATA;--owner->active_calls;return;}
 struct kind10_service *profile=(struct kind10_service *)owner->services[10];
 profile->flag8=call->mode_value;profile->flag8_initialized=1;
 call->result=1;--owner->active_calls;
}
static void kind10_flag8_get_on_source(void *context)
{
 struct services_call *call=context;struct ssx3_game_services_owner *owner=call->owner;
 ++owner->active_calls;
 if(!initialize(owner)){finish_service_call(call);return;}
 if(!owner->current||!owner->services[10]){call->native_error=ENODATA;--owner->active_calls;return;}
 struct kind10_service *profile=(struct kind10_service *)owner->services[10];
 if(!profile->flag8_initialized){call->native_error=ENODATA;--owner->active_calls;return;}
 *call->flag8_value=profile->flag8;call->result=1;--owner->active_calls;
}
int ssx3_game_services_kind10_set_flag8(struct ssx3_game_services_owner *owner,int32_t value)
{
 int error=0;struct services_call call={.owner=owner,.mode_value=value};
 return invoke_service(&call,kind10_flag8_set_on_source,&error)?0:error;
}
int ssx3_game_services_kind10_get_flag8(struct ssx3_game_services_owner *owner,int32_t *value)
{
 if(!value)return EINVAL;
 int error=0;struct services_call call={.owner=owner,.flag8_value=value};
 return invoke_service(&call,kind10_flag8_get_on_source,&error)?0:error;
}
static void mode_on_source(void *context,int operation)
{
 struct services_call *call=context;struct ssx3_game_services_owner *owner=call->owner;
 ++owner->active_calls;
 if(initialize(owner)){
  int result=0;
  if(!owner->mode->prepared){call->native_error=ENOTSUP;--owner->active_calls;return;}
  if(operation==0)result=ssx3_game_mode_selection_session(&owner->mode->selection,call->mode_value);
  else if(operation==1)result=ssx3_game_mode_selection_category(&owner->mode->selection,call->mode_value,
    owner->data,owner->characters,&owner->services[1]->writable,call->game_result);
  else if(operation==2)result=ssx3_game_mode_selection_event(&owner->mode->selection,call->mode_value,call->game_result);
  else {result=ssx3_game_mode_selection_set_variant(&owner->mode->selection,call->mode_value);
   if(result==ERANGE){*call->game_result=0;result=0;}else if(!result)*call->game_result=1;}
  if(result)call->native_error=result;else call->result=1;
 }else call->native_error=owner->error?owner->error:EIO;
 --owner->active_calls;
}
int ssx3_game_services_override_track(struct ssx3_game_services_owner *owner,const char *text,int *error)
{struct services_call call={.owner=owner,.track_text=text};return invoke_service(&call,override_track_on_source,error);}
static void mode_session_on_source(void *p){mode_on_source(p,0);}
static void mode_category_on_source(void *p){mode_on_source(p,1);}
static void mode_event_on_source(void *p){mode_on_source(p,2);}
static void mode_variant_on_source(void *p){mode_on_source(p,3);}
int ssx3_game_services_mode_session(struct ssx3_game_services_owner *owner,int32_t value,int *error)
{struct services_call call={.owner=owner,.mode_value=value};return invoke_service(&call,mode_session_on_source,error);}
int ssx3_game_services_mode_category(struct ssx3_game_services_owner *owner,int32_t value,int *result,int *error)
{if(!result){if(error)*error=EINVAL;return 0;}struct services_call call={.owner=owner,.mode_value=value,.game_result=result};return invoke_service(&call,mode_category_on_source,error);}
int ssx3_game_services_mode_event(struct ssx3_game_services_owner *owner,int32_t value,int *result,int *error)
{if(!result){if(error)*error=EINVAL;return 0;}struct services_call call={.owner=owner,.mode_value=value,.game_result=result};return invoke_service(&call,mode_event_on_source,error);}
int ssx3_game_services_mode_variant(struct ssx3_game_services_owner *owner,int32_t value,int *result,int *error)
{if(!result){if(error)*error=EINVAL;return 0;}struct services_call call={.owner=owner,.mode_value=value,.game_result=result};return invoke_service(&call,mode_variant_on_source,error);}
int ssx3_game_services_ensure(struct ssx3_game_services_owner *owner,int *error)
{struct services_call call={.owner=owner};return invoke_service(&call,ensure_on_source,error);}
int ssx3_game_services_select_provider(struct ssx3_game_services_owner *owner,unsigned index,int *error)
{struct services_call call={.owner=owner,.mode_value=(int32_t)index};return invoke_service(&call,select_provider_on_source,error);}
int ssx3_game_services_configuration(struct ssx3_game_services_owner *owner,struct ssx3_game_configuration **out,int *error)
{
 if(!out){if(error)*error=EINVAL;return 0;}
 struct services_call call={.owner=owner,.configuration=out};return invoke_service(&call,configuration_on_source,error);
}
int ssx3_game_services_characters(struct ssx3_game_services_owner *owner,struct ssx3_character_process **out,int *error)
{
 if(!out){if(error)*error=EINVAL;return 0;}
 struct services_call call={.owner=owner,.characters=out};return invoke_service(&call,characters_on_source,error);
}
int ssx3_game_services_prepare_game_equipment(struct ssx3_game_services_owner *owner,int *error)
{
 struct services_call call={.owner=owner};return invoke_service(&call,equipment_prepare_on_source,error);
}
int ssx3_game_services_kind0_present(struct ssx3_game_services_owner *owner,int *present,int *error)
{
 if(!present){if(error)*error=EINVAL;return 0;}*present=0;
 struct services_call call={.owner=owner,.kind0_present=present};
 return invoke_service(&call,kind0_present_on_source,error);
}
/* The original212D5F caller supplies one promoted integer. Admit its
 * actual format at this operation boundary, before a host variadic call can
 * interpret a missing argument or a pointer. Constant-width integer formats
 * and escaped percents preserve native CRT semantics for the title's text. */
static int profile_format(const uint16_t *wide,char format[48],int *unsigned_argument)
{
 *unsigned_argument=0;size_t n=0;
 while(wide[n]){if(n==47)return EOVERFLOW;format[n]=(char)(uint8_t)wide[n];++n;}
 format[n]=0;unsigned arguments=0;
 for(size_t i=0;format[i];i++)if(format[i]=='%'){
  ++i;if(format[i]=='%')continue;
  while(format[i]&&strchr("-+ #0",format[i]))++i;
  while(format[i]>='0'&&format[i]<='9')++i;
  if(format[i]=='.'){++i;while(format[i]>='0'&&format[i]<='9')++i;}
  if(!format[i]||!strchr("diuoxXc",format[i])||++arguments>1)return ENOTSUP;
  *unsigned_argument=strchr("uoxX",format[i])!=NULL;
 }
 return 0;
}
/*93040's empty keyboard branch formats into its real100-byte local before
 *50F70 truncates only the selection's12-byte field. */
int ssx3_game_services_default_profile_name(struct ssx3_game_services_owner *owner,
 struct ssx3_ui_locale *locale,unsigned profile,char *out,size_t capacity,int *error)
{
 if(!error)return 0;*error=0;
 if(!owner||!locale||!out||!capacity||profile>=3){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 const uint16_t *wide=NULL;
 if(!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id("kT_MEMPlayerName"),&wide,error))return 0;
 char format[48];int unsigned_argument=0;*error=profile_format(wide,format,&unsigned_argument);if(*error)return 0;
 int n=unsigned_argument?snprintf(out,capacity,format,profile+1u):snprintf(out,capacity,format,(int)profile+1);
 if(n<0||(size_t)n>=capacity){*error=EOVERFLOW;return 0;}return 1;
}
static int restore_active_selection_snapshot_source(struct ssx3_game_services_owner *owner,int *error)
{
 if(!error)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(owner->closing||owner->state_load_loan||owner->active_calls){*error=EBUSY;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 ssx3_game_mode_selection_restore(owner->data->mode_selection,characters);
 return 1;
}
static void restore_active_selection_snapshot_on_source(void *context)
{
 struct services_call *call=context;
 call->result=restore_active_selection_snapshot_source(call->owner,&call->native_error);
}
int ssx3_game_services_restore_active_selection_snapshot(struct ssx3_game_services_owner *owner,int *error)
{
 struct services_call call={.owner=owner};
 return invoke_service(&call,restore_active_selection_snapshot_on_source,error);
}
/* Kind1 virtual+4 /509D0 copies the six authoritative selections into
 * the separate live service snapshot; it does not reset flags or defaults. */
int ssx3_game_services_capture_current_selection(struct ssx3_game_services_owner *owner,int *error)
{
 if(!error)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 for(unsigned i=0;i<6;i++)owner->data->current_selections[i]=characters->selections[i];
 return 1;
}
int ssx3_game_services_current_character(struct ssx3_game_services_owner *owner,
 unsigned player,int32_t *out,int *error)
{
 if(!error||!out)return 0;*error=0;
 if(!owner||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 *out=owner->data->current_selections[player].character;return 1;
}
int ssx3_game_services_current_values(struct ssx3_game_services_owner *owner,
 unsigned profile,unsigned character,int32_t out[7],int *error)
{
 if(!error||!out)return 0;*error=0;
 if(!owner||profile>=3||character>=10){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 static const uint8_t order[7]={1,3,0,4,6,5,2};
 for(unsigned i=0;i<7;i++){
  int8_t value;memcpy(&value,&owner->data->current_values[profile][character][order[i]],1);out[i]=value;
 }
 return 1;
}
static void character_controller(struct ssx3_character_selection *selection,unsigned player,int32_t controller)
{
 selection->identity=controller;
 if(controller>-1)selection->flags=(selection->flags&~UINT32_C(5))|(player&1u);
}
int ssx3_game_services_selection_controller(struct ssx3_game_services_owner *owner,
 unsigned player,int32_t *out,int *error)
{
 if(!error||!out)return 0;*error=0;if(!owner||player>=6){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 if(!characters||!owner->data){*error=EINVAL;return 0;}
 *out=owner->data->current_selections[player].identity;return 1;
}
int ssx3_game_services_active_controller(struct ssx3_game_services_owner *owner,
 unsigned player,int32_t *out,int *error)
{
 if(!error||!out)return 0;*error=0;if(!owner||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 uint32_t selection=characters->active_selections[player];
 if(selection>=6){*error=ERANGE;return 0;}
 *out=owner->data->current_selections[selection].identity;return 1;
}
static void commit_character_selections(struct ssx3_game_services_owner *owner,struct ssx3_character_process *characters)
{
 for(unsigned i=0;i<6;i++){
  struct ssx3_character_selection *to=&characters->selections[i];
  const struct ssx3_character_selection *from=&owner->data->current_selections[i];
  if(owner->services[1]->writable)*to=*from;
  else {to->flags=(to->flags&~2u)|(from->flags&2u);memcpy(to->name,from->name,sizeof to->name);}
 }
}
int ssx3_game_services_character_variant(struct ssx3_game_services_owner *owner,unsigned player,int32_t *out,int *error)
{
 if(!error||!out)return 0;*error=0;if(!owner||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 *out=owner->data->current_selections[player].variant;return 1;
}
int ssx3_game_services_character_variant_commit(struct ssx3_game_services_owner *owner,unsigned player,int32_t variant,int *error)
{
 if(!error)return 0;*error=0;if(!owner||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 uint8_t bits=(uint8_t)variant;memcpy(&owner->data->current_selections[player].variant,&bits,1);
 commit_character_selections(owner,characters);return 1;
}
static int controller_selection(struct ssx3_game_services_owner *owner,unsigned player,struct ssx3_character_process **characters,struct ssx3_character_selection **selection,int *error)
{
 if(!error)return 0;*error=0;if(!owner||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_characters(owner,characters,error))return 0;
 uint32_t slot=(*characters)->active_selections[player];if(slot>=6){*error=ERANGE;return 0;}
 *selection=&owner->data->current_selections[slot];return 1;
}
int ssx3_game_services_selection_rumble(struct ssx3_game_services_owner *owner,unsigned selection,int *rumble,int *error)
{
 if(!error)return 0;*error=0;if(!owner||!rumble||selection>=6){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 if(!owner->data){*error=ENODATA;return 0;}
 uint32_t slot=characters->active_selections[selection];if(slot>=6){*error=ERANGE;return 0;}
 *rumble=(owner->data->current_selections[slot].flags&2u)!=0;return 1;
}
int ssx3_game_services_controller_options_get(struct ssx3_game_services_owner *owner,unsigned player,int *rumble,int32_t *scheme,int *error)
{
 if(!rumble||!scheme){if(error)*error=EINVAL;return 0;}struct ssx3_character_process *characters;struct ssx3_character_selection *selection;
 if(!controller_selection(owner,player,&characters,&selection,error))return 0;
 *rumble=(selection->flags&2u)!=0;int8_t value;memcpy(&value,&selection->values[0],1);*scheme=value;return 1;
}
int ssx3_game_services_controller_options_set(struct ssx3_game_services_owner *owner,unsigned player,int is_scheme,int32_t value,int *error)
{
 struct ssx3_character_process *characters;struct ssx3_character_selection *selection;
 if(!controller_selection(owner,player,&characters,&selection,error))return 0;
 if(is_scheme)selection->values[0]=(uint8_t)value;else selection->flags=(selection->flags&~2u)|(value?2u:0u);return 1;
}
static int commit_current_selection_source(struct ssx3_game_services_owner *owner,int *error)
{
 if(!error)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 commit_character_selections(owner,characters);return 1;
}
static void commit_current_selection_on_source(void *context)
{
 struct services_call *call=context;
 call->result=commit_current_selection_source(call->owner,&call->native_error);
}
int ssx3_game_services_commit_current_selection(struct ssx3_game_services_owner *owner,int *error)
{
 struct services_call call={.owner=owner};
 return invoke_service(&call,commit_current_selection_on_source,error);
}
int ssx3_game_services_controller_options_reset(struct ssx3_game_services_owner *owner,int *error)
{
 if(!error)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 for(unsigned i=0;i<6;i++){characters->selections[i].flags|=2u;characters->selections[i].values[0]=0;}
 for(unsigned i=0;i<6;i++)owner->data->current_selections[i]=characters->selections[i];return 1;
}
static int song_profile(struct ssx3_game_services_owner *owner,unsigned player,unsigned character,struct ssx3_character_settings **out,int *error)
{
 if(!error)return 0;*error=0;if(!owner||!out||player>=3||character>=10){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 *out=&characters->profiles[player][character];return 1;
}
int ssx3_game_services_song_profile(struct ssx3_game_services_owner *owner,unsigned player,unsigned character,struct ssx3_game_song_profile *out,int *error)
{
 if(!out){if(error)*error=EINVAL;return 0;}struct ssx3_character_settings *s;if(!song_profile(owner,player,character,&s,error))return 0;
 memcpy(&out->mode,&s->detail_count,4);uint32_t credit=player<2?s->progress[0]:0;memcpy(&out->credit,&credit,4);
 out->unlocked=(uint64_t)s->detail[16]|((uint64_t)s->detail[17]<<32);
 out->enabled=(uint64_t)s->detail[18]|((uint64_t)s->detail[19]<<32);return 1;
}
int ssx3_game_services_song_profile_mode(struct ssx3_game_services_owner *owner,unsigned player,unsigned character,int32_t mode,int *error)
{struct ssx3_character_settings *s;if(!song_profile(owner,player,character,&s,error))return 0;memcpy(&s->detail_count,&mode,4);return 1;}
int ssx3_game_services_song_profile_enabled(struct ssx3_game_services_owner *owner,unsigned player,unsigned character,uint64_t value,int *error)
{struct ssx3_character_settings *s;if(!song_profile(owner,player,character,&s,error))return 0;s->detail[18]=(uint32_t)value;s->detail[19]=(uint32_t)(value>>32);return 1;}
int ssx3_game_services_song_profile_unlocked(struct ssx3_game_services_owner *owner,unsigned player,unsigned character,uint64_t value,int *error)
{struct ssx3_character_settings *s;if(!song_profile(owner,player,character,&s,error))return 0;s->detail[16]=(uint32_t)value;s->detail[17]=(uint32_t)(value>>32);return 1;}
/* 52980 publishes the unlocked bit before the optional wrapping debit. */
int ssx3_game_services_song_purchase(struct ssx3_game_services_owner *owner,unsigned player,unsigned character,unsigned song,int debit,int32_t *credit,int *error)
{
 if(!credit||song>=64){if(error)*error=EINVAL;return 0;}struct ssx3_character_settings *s;if(!song_profile(owner,player,character,&s,error))return 0;
 s->detail[16+song/32]|=UINT32_C(1)<<(song%32);if(debit&&player<2)s->progress[0]-=UINT32_C(5000);
 uint32_t result=player<2?s->progress[0]:0;memcpy(credit,&result,4);return 1;
}
int ssx3_game_services_rider_name(struct ssx3_game_services_owner *owner,unsigned player,const char *name,int *error)
{
 if(!error)return 0;*error=0;if(!owner||!name||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 strncpy(owner->data->current_selections[player].name,name,12);
 commit_character_selections(owner,characters);return 1;
}
int ssx3_game_services_character_controller(struct ssx3_game_services_owner *owner,
 unsigned player,int32_t controller,int *error)
{
 if(!error)return 0;*error=0;if(!owner||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 character_controller(&owner->data->current_selections[player],player,controller);
 commit_character_selections(owner,characters);return 1;
}
int ssx3_game_services_character_choice(struct ssx3_game_services_owner *owner,
 unsigned player,int32_t controller,int32_t character,int32_t variant,int *error)
{
 if(!error)return 0;*error=0;if(!owner||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 struct ssx3_character_selection *selection=&owner->data->current_selections[player];
 character_controller(selection,player,controller);
 uint8_t character_byte=(uint8_t)character,variant_byte=(uint8_t)variant;
 if(selection->flags&4u)selection->character=owner->data->current_selections[0].character;
 else memcpy(&selection->character,&character_byte,1);
 memcpy(&selection->variant,&variant_byte,1);
 commit_character_selections(owner,characters);return 1;
}
int ssx3_game_services_profile_name(struct ssx3_game_services_owner *owner,
 struct ssx3_ui_locale *locale,unsigned profile,const char **out,int *error)
{
 if(!error||!out)return 0;*error=0;*out=NULL;
 if(!owner||!locale||profile>=6){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 struct ssx3_character_selection *selection=&owner->data->current_selections[profile];
 if(!selection->name[0]){
  const uint16_t *wide=NULL;
  if(!ssx3_ui_locale_lookup(locale,ssx3_ui_name_id("kT_MEMPlayerName"),&wide,error))return 0;
  char format[48];int unsigned_argument=0;
  *error=profile_format(wide,format,&unsigned_argument);if(*error)return 0;
  int count=unsigned_argument?snprintf(selection->name,sizeof selection->name,format,profile+1u):
   snprintf(selection->name,sizeof selection->name,format,(int)profile+1);
  if(count<0||(size_t)count>=sizeof selection->name){*error=EOVERFLOW;return 0;}
 }
 *out=selection->name;return 1;
}
struct profile_reset_call {
 struct ssx3_game_services_owner *owner;struct ssx3_ui_locale *locale;
 unsigned profile;int native_error;
};
static void profile_reset_source(void *context)
{
 struct profile_reset_call *call=context;struct ssx3_game_services_owner *owner=call->owner;
 if(!owner->ready||owner->closing||!owner->characters){call->native_error=EBUSY;return;}
 ++owner->active_calls;
 struct ssx3_character_process *characters=owner->characters;
 struct ssx3_character_selection *selection=&characters->selections[call->profile];
 /*4B194 clears the full32-byte selection; +10 flags=2 and +14 char=4. */
 memset(selection,0,sizeof *selection);selection->flags=2;selection->character=4;
 const uint16_t *wide=NULL;
 if(!ssx3_ui_locale_lookup(call->locale,ssx3_ui_name_id("kT_MEMPlayerName"),&wide,&call->native_error))goto done;
 char format[48];int unsigned_argument=0;
 call->native_error=profile_format(wide,format,&unsigned_argument);if(call->native_error)goto done;
 int count=unsigned_argument?snprintf(selection->name,sizeof selection->name,format,call->profile+1u):
  snprintf(selection->name,sizeof selection->name,format,(int)call->profile+1);
 if(count<0||(size_t)count>=sizeof selection->name){call->native_error=EOVERFLOW;goto done;}
 enum ssx3_bolt_result result=ssx3_character_profile_reset(characters,call->profile,1);
 if(result!=SSX3_BOLT_OK){call->native_error=result==SSX3_BOLT_NOMEM?ENOMEM:result==SSX3_BOLT_BUSY?EBUSY:EINVAL;goto done;}
 /*51490/+4→509D0 copies all six selections; it does not repeat509F0's
  * constructor mutations.57310/+4→56160 and4CC70/+4→4C400 then
  * refresh all30 live profiles, in that exact order. */
 memcpy(owner->data->current_selections,characters->selections,sizeof characters->selections);
 ssx3_game_services_values_construct(owner->data,characters);
 ssx3_game_services_options_construct(owner->data,characters);
 /*4BBA0's unconditional4C440 then copies only this profile's ten modes. */
 for(unsigned mode=0;mode<10;mode++)
  memcpy(owner->data->current_options[call->profile][mode],
   characters->profiles[call->profile][mode].options,
   sizeof owner->data->current_options[call->profile][mode]);
 done:--owner->active_calls;
}
/*90CCB..90CE6:50F70(empty), actual kind1 +0 commit, then4BBA0. */
static void new_profile_source(void *context)
{
 struct profile_reset_call *call=context;struct ssx3_game_services_owner *owner=call->owner;
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,&call->native_error))return;
 memset(owner->data->current_selections[call->profile].name,0,12);
 commit_character_selections(owner,characters);
 profile_reset_source(call);
}
int ssx3_game_services_new_profile(struct ssx3_game_services_owner *owner,
 struct ssx3_ui_locale *locale,unsigned profile,int *error)
{
 if(!error)return 0;*error=0;if(!owner||!locale||profile>=3){*error=EINVAL;return 0;}
 struct profile_reset_call call={.owner=owner,.locale=locale,.profile=profile};int okay;
 if(pthread_equal(owner->source_thread,pthread_self())){new_profile_source(&call);okay=1;}
 else {struct ssx3_native_execution_manager **slot=owner->execution_slot;
  if(!slot||!*slot){*error=EPERM;return 0;}
  okay=ssx3_native_execution_manager_call_source(*slot,new_profile_source,&call,error);}
 if(call.native_error){*error=call.native_error;return 0;}return okay;
}
int ssx3_game_services_reset_profile(struct ssx3_game_services_owner *owner,
 struct ssx3_ui_locale *locale,unsigned profile,int *error)
{
 if(!error)return 0;*error=0;
 if(!owner||!locale||profile>=3){*error=EINVAL;return 0;}
 struct profile_reset_call call={.owner=owner,.locale=locale,.profile=profile};
 int success;
 if(pthread_equal(owner->source_thread,pthread_self())){profile_reset_source(&call);success=1;}
 else{
  struct ssx3_native_execution_manager **slot=owner->execution_slot;
  if(!slot||!*slot){*error=EPERM;return 0;}
  success=ssx3_native_execution_manager_call_source(*slot,profile_reset_source,&call,error);
 }
 if(call.native_error){*error=call.native_error;return 0;}return success;
}
const struct ssx3_native_file_result *ssx3_game_services_file_failure(
 const struct ssx3_game_services_owner *owner)
{ return owner?&owner->file_failure:NULL; }
static int close_members(struct ssx3_game_services_owner *owner,int *error)
{
 if(owner->catalog.borrowers){*error=EBUSY;return 0;}
 owner->ready=0;owner->current=NULL;
 /* All real borrowers are joined. Each consumed child slot is cleared so a
  * failed native file close preserves only the owners still needing cleanup. */
 for(unsigned i=0;i<14;i++) {
  if(i==5&&owner->services[i])ssx3_game_services_data_snapshot_close(owner->data);
  free(owner->services[i]);owner->services[i]=NULL;
 }
 ssx3_game_services_data_stream_close(owner->data);
 if(owner->characters) {
  if(!ssx3_character_process_close_result(owner->characters,&owner->file_failure)){
   *error=bolt_error(SSX3_BOLT_FILE,&owner->file_failure);return 0;
  }
  free(owner->characters);owner->characters=NULL;
 }
 enum ssx3_bolt_result result=ssx3_bolt_catalog_close(&owner->catalog,owner->files);
 if(result!=SSX3_BOLT_OK){
  if(result==SSX3_BOLT_FILE)owner->file_failure=owner->catalog.last_failure;
  *error=bolt_error(result,&owner->catalog.last_failure);return 0;
 }
 for(unsigned i=0;i<3;i++)free(owner->providers[i]);
 owner->data->owner=NULL;owner->data->mode_selection=NULL;return 1;
}
int ssx3_game_services_close(struct ssx3_game_services_owner **slot,int *error)
{
 if(!error)return 0;*error=0;if(!slot){*error=EINVAL;return 0;}
 struct ssx3_game_services_owner *owner=*slot;if(!owner)return 1;
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(owner->active_calls||owner->replay_file_borrower||owner->catalog.borrowers||owner->process->module_owner||owner->process->gameplay){*error=EBUSY;return 0;}
 /* The enclosing actual task loan covers callback completion through the
  * worker's return and error propagation. Source cannot retire this owner
  * merely because its immediate callback body has ended. */
 struct ssx3_native_execution_manager **execution=owner->execution_slot;
 if(execution&&*execution&&ssx3_native_execution_manager_pending(*execution)){
  *error=EBUSY;return 0;
 }
 owner->closing=1;++owner->active_calls;
 int result=close_members(owner,error);--owner->active_calls;
 if(!result)return 0;
 owner->process->system_manager_borrowers--;owner->mode->service_borrowers--;
 free(owner);*slot=NULL;return 1;
}

/* 4C630's authored six group tables. The second and third words are retained
 * because other real trick consumers use them. */
static const struct ssx3_game_uber_choice uber0[]={{119,169,47,0},{122,172,48,0},{120,170,49,10000},{123,173,50,10000},{121,171,51,15000},{124,174,52,15000}};
static const struct ssx3_game_uber_choice uber1[]={{125,175,53,0},{128,178,54,0},{126,176,55,10000},{129,179,56,10000},{127,177,57,15000},{130,180,58,15000}};
static const struct ssx3_game_uber_choice uber2[]={{131,181,35,0},{134,184,36,0},{132,182,37,10000},{135,185,38,10000},{133,183,39,15000},{136,186,40,15000}};
static const struct ssx3_game_uber_choice uber3[]={{113,163,41,0},{116,166,42,0},{114,164,43,10000},{117,167,44,10000},{115,165,45,15000},{118,168,46,15000}};
static const struct ssx3_game_uber_choice uber4[]={{137,187,65,0},{140,190,66,0},{138,188,67,10000},{141,191,68,10000},{139,189,69,15000},{142,192,70,15000},{154,204,71,30000},{155,205,72,30000},{156,206,73,30000},{157,207,74,30000},{158,208,75,30000}};
static const struct ssx3_game_uber_choice uber9[]={{143,193,59,0},{146,196,60,0},{144,194,61,10000},{147,197,62,10000},{145,195,63,15000},{148,198,64,15000},{149,199,76,30000},{150,200,77,30000},{151,201,78,30000},{152,202,79,30000},{153,203,80,30000}};
/* 27FD98: one shared authored row for 4C630 and all trick consumers. */
static const struct ssx3_game_trick_group trick_groups[15]={
 {{75,87,4,96,108,20},6,uber0},
 {{76,88,5,97,109,21},6,uber1},
 {{81,89,6,102,110,22},6,uber2},
 {{72,86,3,93,107,19},6,uber3},
 {{77,90,7,98,111,23},11,uber4},
 {{74,438,12,95,438,28},0,NULL},
 {{83,438,9,104,438,25},0,NULL},
 {{73,438,11,94,438,27},0,NULL},
 {{84,438,17,105,438,33},0,NULL},
 {{85,91,8,106,112,24},11,uber9},
 {{82,438,16,103,438,32},0,NULL},
 {{78,438,13,99,438,29},0,NULL},
 {{71,438,10,92,438,26},0,NULL},
 {{80,438,15,101,438,31},0,NULL},
 {{79,438,14,100,438,30},0,NULL},
};
const struct ssx3_game_trick_group *ssx3_game_services_trick_group(unsigned group)
{return group<15?&trick_groups[group]:NULL;}
int ssx3_game_services_uber_options(struct ssx3_game_services_owner *owner,unsigned player,unsigned group,
 const struct ssx3_game_uber_choice **choices,unsigned *count,struct ssx3_character_option **option,int *error)
{
 if(!error)return 0;*error=0;if(!owner||!choices||!count||!option||player>=2||group>=15){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *c=NULL;if(!ssx3_game_services_characters(owner,&c,error))return 0;
 int32_t category=-1;if(!ssx3_character_selected_category(c,player,&category)){*error=EINVAL;return 0;}
 unsigned active=c->active_selections[player];if(active>=6||category<0||category>=3){*error=EINVAL;return 0;}
 int character=c->selections[active].character;if(character<0||character>=10){*error=EINVAL;return 0;}
 const struct ssx3_game_trick_group *row=&trick_groups[group];
 *choices=row->choices;*count=row->count;*option=&owner->data->current_options[category][character][group];return 1;
}
/* 31BD0's original strings for the six admitted trick groups. */
const char *ssx3_game_services_uber_name(unsigned name)
{
 static const char *const names[]={"Springer ","Tricky Flicky ","G-Money ","Superman ","Smithereen ","Torpedo ","Extended Play ","Can Opener ","Mattrickulater ","Karolicker ","Judo ","dnL BOOST ","Reach Around ","Mahogany ","jib O ","Indian ","Hand in Hand ","Kort Martial ","Clean Sweep ","Counter Point ","Bar Hop ","SSXorcist ","dnL FlipIt ","Katana ","Amazing Spenco ","Jay Tear ","Morgan Grinder ","Slinger ","Svelton ","Lukeloo ","Big Unit ","Kickin A ","Madonna ","Vacation ","Footloose ","Trickitello ","Acrobat ","Superman Barspin ","Capo ","Banger ","Pommel Me ","Walking the Dog ","Sugar Rush ","LaLaLa Lock Step ","Pirouette Grind ","Guillotine "};
 return name>=35&&name<=80?names[name-35]:NULL;
}
/* 4C3C0 is kind-6 virtual +0: commit every live 85-entry snapshot. */
int ssx3_game_services_uber_commit(struct ssx3_game_services_owner *owner,int *error)
{if(!error)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *c=NULL;if(!ssx3_game_services_characters(owner,&c,error))return 0;
 for(unsigned profile=0;profile<3;profile++)for(unsigned mode=0;mode<10;mode++)memcpy(c->profiles[profile][mode].options,owner->data->current_options[profile][mode],sizeof c->profiles[profile][mode].options);return 1;}
/* 4E120 debit precedes 4C570 snapshot-bit removal in 8AE80. */
int ssx3_game_services_uber_purchase(struct ssx3_game_services_owner *owner,unsigned player,unsigned character,
 unsigned group,unsigned choice,uint16_t price,int32_t *remaining,int *error)
{
 if(!remaining||!error)return 0;const struct ssx3_game_uber_choice *table=NULL;unsigned count=0;struct ssx3_character_option *option=NULL;
 if(!ssx3_game_services_uber_options(owner,player,group,&table,&count,&option,error))return 0;
 if(character>=10||choice>=count){*error=EINVAL;return 0;}
 struct ssx3_character_process *c=NULL;if(!ssx3_game_services_characters(owner,&c,error))return 0;
 uint32_t *credit=&c->profiles[player][character].progress[0];*credit-=price;memcpy(remaining,credit,sizeof *remaining);
 option->available&=(uint16_t)~(UINT32_C(1)<<(choice&31));return 1;
}

/* 4AB70 searches the six actual mapped entries by the player flag. It does
 * not assume that a player number is itself a selection slot or require an
 * assigned controller;4AB40 applies that latter distinction afterward. */
int ssx3_game_services_player_selection_slot(struct ssx3_game_services_owner *owner,unsigned player,int32_t *slot,int *error)
{
 if(!error)return 0;*error=0;if(!owner||!slot||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 *slot=-1;
 for(unsigned i=0;i<6;i++){
  uint32_t entry=characters->active_selections[i];if(entry>=6){*error=EINVAL;return 0;}
  if((characters->selections[entry].flags&1u)==player){*slot=(int32_t)i;break;}
 }
 return 1;
}

int ssx3_game_services_equipment_filter_value(struct ssx3_game_services_owner *owner,unsigned player,uint32_t *value,int *error)
{
 if(!error)return 0;*error=0;if(!owner||!value||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 int32_t slot=-1;if(!ssx3_game_services_player_selection_slot(owner,player,&slot,error))return 0;
 if(slot<0){*error=ENODATA;return 0;}
 int32_t category;if(!ssx3_character_selected_category(characters,(unsigned)slot,&category)){*error=EINVAL;return 0;}
 uint32_t selection=characters->active_selections[slot];if(selection>=6){*error=EINVAL;return 0;}
 int32_t character=owner->data->current_selections[selection].character;
 if(category<0||category>=3||character<0||character>=10){*error=EINVAL;return 0;}
 *value=characters->profiles[category][character].selection_count;return 1;
}

int ssx3_game_services_peak_available(struct ssx3_game_services_owner *owner,unsigned profile,unsigned character,int32_t peak,int *available,int *error)
{
 if(!error||!available)return 0;*error=0;
 if(!owner||profile>=3||character>=10){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 uint32_t flags=characters->profiles[profile][character].selection_flags;
 *available=peak==0?0:(int)((flags>>(peak==1?12:13))&1u);return 1;
}
int ssx3_game_services_mode_course(struct ssx3_game_services_owner *owner,int32_t value,int *error)
{
 if(!error)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 if(!owner->data||!owner->data->mode_selection){*error=EINVAL;return 0;}
 owner->data->mode_selection->course=value;return 1;
}
/* B6620/B5ED0: borrow the live mapped player-zero profile from the same
 * provider which owns kinds 0, 1 and 13. Flag checks use the 4AB40 mapped
 * profile; the 52C00 score query uses raw player zero. UI retains services. */
/* BA300 accesses the live kind 0,13,10,11 service owners, in order. */
/* B6FF0 acquires kinds 13,10,11,8 and resolves live player zero. */
int ssx3_game_services_map_highscore(struct ssx3_game_services_owner *owner,
 struct ssx3_character_settings *raw,int32_t event,int32_t variant,int32_t *score,int *error)
{
 if(!error||!score)return 0;*error=0;if(!owner||!raw){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 if(!owner->current||!owner->services[13]){*error=EINVAL;return 0;}
 struct ssx3_character_score *entry=ssx3_character_score_for_event(raw,event,variant);
 *score=entry?owner->scores[(size_t)(entry-raw->scores)][0].score:0;return 1;
}
int ssx3_game_services_map_peak_inputs(struct ssx3_game_services_owner *owner,
 struct ssx3_character_process **characters,unsigned *character,
 struct ssx3_native_gameplay_state **gameplay,int *error)
{
 if(!error||!characters||!character||!gameplay)return 0;*error=0;
 *characters=NULL;*gameplay=NULL;
 if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 static const unsigned kinds[]={13,10,11,8};
 if(!owner->current||!owner->current->characters||!owner->process){*error=EINVAL;return 0;}
 for(unsigned i=0;i<4;i++)if(!owner->services[kinds[i]]){*error=EINVAL;return 0;}
 struct ssx3_character_process *c=owner->current->characters;
 if(c->active_selections[0]>=6){*error=EINVAL;return 0;}
 int32_t selected=c->selections[c->active_selections[0]].character;
 if(selected<0||selected>=10){*error=EINVAL;return 0;}
 *characters=c;*character=(unsigned)selected;*gameplay=owner->process->gameplay;return 1;
}
int ssx3_game_services_map_group_inputs(struct ssx3_game_services_owner *owner,
 struct ssx3_character_process **characters,unsigned *character,
 struct ssx3_native_gameplay_state **gameplay,int *error)
{
 if(!error||!characters||!character||!gameplay)return 0;*error=0;*characters=NULL;*gameplay=NULL;
 if(!owner){*error=EINVAL;return 0;}if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;static const unsigned kinds[]={0,13,10,11};
 if(!owner->current||!owner->current->characters||!owner->process){*error=EINVAL;return 0;}
 for(unsigned i=0;i<4;i++)if(!owner->services[kinds[i]]){*error=EINVAL;return 0;}
 struct ssx3_character_process *c=owner->current->characters;if(c->active_selections[0]>=6){*error=EINVAL;return 0;}
 int32_t selected=c->selections[c->active_selections[0]].character;if(selected<0||selected>=10){*error=EINVAL;return 0;}
 *characters=c;*character=(unsigned)selected;*gameplay=owner->process->gameplay;return 1;
}
int ssx3_game_services_map_group_access(struct ssx3_game_services_owner *owner,int *error)
{
 if(!error)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 static const unsigned kinds[]={0,13,10,11};
 if(!owner->current){*error=EINVAL;return 0;}
 for(unsigned i=0;i<4;i++)if(!owner->services[kinds[i]]){*error=EINVAL;return 0;}
 struct ssx3_character_process *c=owner->current->characters;
 if(!c||c->active_selections[0]>=6){*error=EINVAL;return 0;}
 (void)c->selections[c->active_selections[0]].character;
 return 1;
}
/* B6CF0 performs the actual kind-0 lazy service access before reading the
 * image owner. No unrelated selection value is sampled here. */
int ssx3_game_services_map_image_access(struct ssx3_game_services_owner *owner,int *error)
{
 if(!error)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 if(!owner->current||!owner->services[0]){*error=EINVAL;return 0;}return 1;
}
/* BCB80 gets kind 0 and then kind 1 before dispatching any notice. */
int ssx3_game_services_map_notice_access(struct ssx3_game_services_owner *owner,int *error)
{
 if(!ssx3_game_services_map_image_access(owner,error))return 0;
 if(!owner->services[1]){*error=EINVAL;return 0;}return 1;
}
int ssx3_game_services_map_profile(struct ssx3_game_services_owner *owner,
 struct ssx3_character_settings **out,struct ssx3_character_settings **scores,int *error)
{
 if(!error||!out||!scores)return 0;*error=0;*out=NULL;*scores=NULL;
 if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 if(!owner->current||!owner->services[0]||!owner->services[1]||!owner->services[13]||!owner->current->characters){*error=EINVAL;return 0;}
 struct ssx3_character_process *c=owner->current->characters;int32_t profile;
 if(!ssx3_character_selected_category(c,0,&profile)||profile<0||profile>=3||c->active_selections[0]>=6){*error=EINVAL;return 0;}
 int32_t character=c->selections[c->active_selections[0]].character;
 if(character<0||character>=10){*error=EINVAL;return 0;}
 *out=&c->profiles[profile][character];*scores=&c->profiles[0][character];return 1;
}
/* B8A20 obtains kinds 10, 0, 13, 8 and then 4AB00's player-zero
 * character. The profile mapping is the actual 4AB40 selection owner. */
int ssx3_game_services_map_location_inputs(struct ssx3_game_services_owner *owner,
 struct ssx3_character_settings **out,struct ssx3_character_settings **scores,int *error)
{
 if(!error||!out||!scores)return 0;*error=0;*out=NULL;*scores=NULL;
 if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 static const unsigned kinds[]={10,0,13,8};
 if(!owner->current||!owner->current->characters){*error=EINVAL;return 0;}
 for(unsigned i=0;i<4;i++)if(!owner->services[kinds[i]]){*error=EINVAL;return 0;}
 struct ssx3_character_process *c=owner->current->characters;int32_t profile;
 if(!ssx3_character_selected_category(c,0,&profile)||profile<0||profile>=3||c->active_selections[0]>=6){*error=EINVAL;return 0;}
 int32_t character=c->selections[c->active_selections[0]].character;
 if(character<0||character>=10){*error=EINVAL;return 0;}
 *out=&c->profiles[profile][character];*scores=&c->profiles[0][character];return 1;
}
int ssx3_game_services_mode_current_event(struct ssx3_game_services_owner *owner,int8_t *event,int *error)
{
 if(!error||!event)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 if(!owner->current||!owner->services[0]||!owner->data||!owner->data->mode_selection){*error=EINVAL;return 0;}
 *event=owner->data->mode_selection->event;return 1;
}
int ssx3_game_services_player_peak_available(struct ssx3_game_services_owner *owner,unsigned player,int32_t peak,int *available,int *error)
{
 if(!error||!available)return 0;*error=0;
 if(!owner||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 int32_t profile;if(!ssx3_character_selected_category(characters,player,&profile)){*error=EINVAL;return 0;}
 uint32_t selection=characters->active_selections[player];if(selection>=6){*error=EINVAL;return 0;}
 int32_t character=characters->selections[selection].character;
 if(profile<0||profile>=3||character<0||character>=10){*error=EINVAL;return 0;}
 return ssx3_game_services_peak_available(owner,(unsigned)profile,(unsigned)character,peak,available,error);
}

#include "frontend/lodge/attributes.h"
static int lodge_profile(struct ssx3_game_services_owner *owner,struct ssx3_character_settings **profile,int *error)
{
 if(!owner||!profile){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 if(!owner->current||!owner->current->characters||!owner->services[3]||!owner->services[11]||!owner->data){*error=EINVAL;return 0;}
 struct ssx3_character_process *c=owner->current->characters;
 unsigned selected=c->active_selections[0];if(selected>=6){*error=EINVAL;return 0;}
 int character=c->selections[selected].character;if(character<0||character>=10){*error=EINVAL;return 0;}
 *profile=&c->profiles[0][character];return 1;
}
int ssx3_game_services_lodge_attributes_open(struct ssx3_game_services_owner *owner,struct ssx3_lodge_attributes *s,int *error)
{
 if(!error)return 0;*error=0;if(!s){*error=EINVAL;return 0;}struct ssx3_character_settings *p;
 if(!lodge_profile(owner,&p,error))return 0;
 static const unsigned order[7]={1,3,0,4,6,5,2};int32_t values[7],credit;
 for(unsigned i=0;i<7;i++){int8_t value;memcpy(&value,&p->values[order[i]],1);values[i]=value;}
 memcpy(&credit,&p->progress[0],4);return ssx3_lodge_attributes_open(s,values,credit,error);
}
int ssx3_game_services_lodge_attributes_commit(struct ssx3_game_services_owner *owner,struct ssx3_lodge_attributes *s,int *error)
{
 if(!error)return 0;*error=0;if(!s){*error=EINVAL;return 0;}struct ssx3_character_settings *p;
 if(!lodge_profile(owner,&p,error))return 0;
 static const unsigned order[7]={1,3,0,4,6,5,2};static const int32_t price[12]={0,250,500,750,1000,1250,1500,1750,2000,2500,5000,250};
 /* Admit all actual index reads before applying any point. Original 4E540
  * performs one signed-price comparison, optional byte increment, and 56160
  * snapshot refresh per point; its false return is ignored by B53B0. */
 int32_t trial_credit;memcpy(&trial_credit,&p->progress[0],4);
 for(unsigned row=0;row<7;row++){int8_t raw;memcpy(&raw,&p->values[order[row]],1);int value=raw;
  for(int n=0;n<s->pending[row];n++){int index=value/5-1;if(index< -1||index>10){*error=ERANGE;return 0;}
   if(price[index+1]<=trial_credit&&value!=55){trial_credit-=price[index+1];value++;}}}
 for(unsigned row=0;row<7;row++)for(int n=0;n<s->pending[row];n++){
  int8_t raw;memcpy(&raw,&p->values[order[row]],1);int index=raw/5-1;int32_t credit;memcpy(&credit,&p->progress[0],4);
  if(price[index+1]<=credit&&raw!=55){p->progress[0]-=(uint32_t)price[index+1];p->values[order[row]]++;
   ssx3_game_services_values_construct(owner->data,owner->current->characters);}}
 uint32_t difference=(uint32_t)s->credit-(uint32_t)s->cost;memcpy(&s->credit,&difference,4);s->cost=0;
 for(unsigned row=0;row<7;row++){uint32_t next=(uint32_t)s->original[row]+(uint32_t)s->pending[row];memcpy(&s->original[row],&next,4);
  s->pending[row]=0;if(s->tier[row]<s->original[row]/5)s->tier[row]=s->original[row]/5;}
 return 1;
}

int ssx3_game_services_encode_state(struct ssx3_game_services_owner *owner,const struct ssx3_frontend_rules *rules,const void **bytes,size_t *size,int *error)
{
 if(!error||!bytes||!size)return 0;*error=0;*bytes=NULL;*size=0;
 if(!owner||!rules){*error=EINVAL;return 0;}if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;if(owner->closing||owner->state_load_loan||owner->active_calls){*error=EBUSY;return 0;}
 ++owner->active_calls;int okay=ssx3_game_save_encode_state(owner->characters,rules,owner->data,bytes,size,error);--owner->active_calls;return okay;
}

int ssx3_game_services_lodge_stats_inputs(struct ssx3_game_services_owner *owner,struct ssx3_character_settings **mapped,struct ssx3_character_settings **raw,struct ssx3_character_settings **live,int *error)
{
 if(!error||!mapped||!raw||!live)return 0;*error=0;*mapped=*raw=*live=NULL;
 if(!owner){*error=EINVAL;return 0;}if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 if(!owner->current||!owner->current->characters||!owner->data||!owner->services[13]||!owner->services[1]||!owner->services[0]){*error=EINVAL;return 0;}
 struct ssx3_character_process *c=owner->current->characters;int32_t category;
 if(!ssx3_character_selected_category(c,0,&category)||category<0||category>=3||c->active_selections[0]>=6){*error=EINVAL;return 0;}
 int active=c->selections[c->active_selections[0]].character,selected=owner->data->current_selections[0].character;
 if(active<0||active>=10||selected<0||selected>=10){*error=EINVAL;return 0;}
 *mapped=&c->profiles[category][active];*raw=&c->profiles[0][selected];*live=&c->profiles[0][active];return 1;
}

int ssx3_game_services_selection_filter_value(struct ssx3_game_services_owner *owner,unsigned slot,uint32_t *value,int *error)
{
 if(!error||!value)return 0;*error=0;if(!owner||slot>=6){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *c=NULL;if(!ssx3_game_services_characters(owner,&c,error))return 0;
 int32_t profile;if(!ssx3_character_selected_category(c,slot,&profile)||profile<0||profile>=3||c->active_selections[slot]>=6){*error=EINVAL;return 0;}
 int32_t ch=owner->data->current_selections[c->active_selections[slot]].character;
 if(ch<0||ch>=10){*error=EINVAL;return 0;}*value=c->profiles[profile][ch].selection_count;return 1;
}

int ssx3_game_services_peak_room_inputs(struct ssx3_game_services_owner *owner,unsigned player,
 struct ssx3_character_process **characters,unsigned *character,
 struct ssx3_native_gameplay_state **gameplay,int *error)
{
 if(!error||!characters||!character||!gameplay)return 0;*error=0;*characters=NULL;*gameplay=NULL;
 if(!owner||player>=2){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 static const unsigned kinds[]={1,13,10,11,8};
 if(!owner->current||!owner->current->characters||!owner->data||!owner->process){*error=EINVAL;return 0;}
 for(unsigned i=0;i<sizeof kinds/sizeof kinds[0];i++)if(!owner->services[kinds[i]]){*error=EINVAL;return 0;}
 int32_t selected=owner->data->current_selections[player].character;
 if(selected<0||selected>=10){*error=EINVAL;return 0;}
 *characters=owner->current->characters;*character=(unsigned)selected;*gameplay=owner->process->gameplay;return 1;
}

/* 4AB70 -> 569A0 reads the seven live kind-3 signed attributes. Divide
 * each by five before averaging; C signed division has the original truncation. */
int ssx3_game_services_mountain_rider_level(struct ssx3_game_services_owner *owner,unsigned player,int32_t *level,int *error)
{
 if(!error||!level)return 0;*error=0;if(!owner||player>=2){*error=EINVAL;return 0;}
 int32_t slot=-1;if(!ssx3_game_services_player_selection_slot(owner,player,&slot,error))return 0;
 if(slot<0||slot>=6){*error=ENODATA;return 0;}
 struct ssx3_character_process *c=NULL;if(!ssx3_game_services_characters(owner,&c,error))return 0;
 int32_t profile=-1;if(!ssx3_character_selected_category(c,(unsigned)slot,&profile)||profile<0||profile>=3||c->active_selections[slot]>=6){*error=EINVAL;return 0;}
 int32_t character=owner->data->current_selections[c->active_selections[slot]].character;
 if(character<0||character>=10){*error=EINVAL;return 0;}
 int32_t values[7];if(!ssx3_game_services_current_values(owner,(unsigned)profile,(unsigned)character,values,error))return 0;
 int32_t sum=0;for(unsigned i=0;i<7;i++)sum+=values[i]/5;
 *level=sum/7;if(*level<1)*level=1;return 1;
}

/* 70450: the debug-menu constructor mutates both direct kind-1 selection
 * cells, picks authored character 2, reads 51E80 from the active kind-0
 * ordering. The caller performs the intervening playlist operation before
 * the real kind1 and kind0 commits, as the original does. */
int ssx3_game_services_debug_menu_selection(struct ssx3_game_services_owner *owner,int32_t *value,int *error)
{
 if(!error||!value)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(owner->closing||owner->state_load_loan||owner->active_calls){*error=EBUSY;return 0;}
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 if(!owner->data||!owner->data->mode_selection){*error=EINVAL;return 0;}
 int32_t index=owner->data->mode_selection->order[0];if(index<0||index>=6){*error=ERANGE;return 0;}
 character_controller(&owner->data->current_selections[0],0,0);
 character_controller(&owner->data->current_selections[1],1,1);
 struct ssx3_character_selection *first=&owner->data->current_selections[0];
 if(!(first->flags&4u))first->character=2;
 *value=(int8_t)owner->data->current_selections[index].values[0];
 return 1;
}

/* Bind the actual 4BD20 word once on Source. The process-owned data
 * outlives its state/menu borrowers, including lazy-service recreation. */
int ssx3_game_services_bind_shared_word(struct ssx3_game_services_owner *owner,uint32_t **word,int *error)
{
 if(!error||!word)return 0;*error=0;*word=NULL;if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(!ssx3_game_services_ensure(owner,error))return 0;
 *word=&owner->data->shared_word;return 1;
}
int ssx3_game_services_profile_enabled(struct ssx3_game_services_owner *owner,unsigned selection,uint8_t *enabled,int *error)
{
 if(!error)return 0;*error=0;if(!owner||!enabled||selection>=19){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(owner->closing||owner->state_load_loan||owner->active_calls){*error=EBUSY;return 0;}
 if(!owner->ready||!owner->data||!owner->characters){*error=ENODATA;return 0;}
 struct ssx3_character_process *c=owner->characters;int32_t profile=-1;
 if(!ssx3_character_selected_category(c,selection,&profile)||profile<0||profile>=3){*error=ERANGE;return 0;}
 unsigned index=c->active_selections[selection];
 int32_t character=owner->data->current_selections[index].character;
 if(character<0||character>=10){*error=ERANGE;return 0;}
 *enabled=c->profiles[profile][character].enabled;return 1;
}
/* 51540. 4AB40 uses authoritative selections; 51060 and the character byte
 * use the separate live kind1 snapshot. No kind1 virtual-zero call follows. */
int ssx3_game_services_profile_set_enabled(struct ssx3_game_services_owner *owner,unsigned selection,uint8_t enabled,int *error)
{
 if(!error)return 0;*error=0;if(!owner||selection>=19){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 if(owner->closing||owner->state_load_loan||owner->active_calls){*error=EBUSY;return 0;}
 if(!owner->ready||!owner->data||!owner->characters){*error=ENODATA;return 0;}
 struct ssx3_character_process *c=owner->characters;int32_t profile=-1;
 if(!ssx3_character_selected_category(c,selection,&profile)||profile<0||profile>=3){*error=ERANGE;return 0;}
 unsigned index=c->active_selections[selection];
 int32_t character=owner->data->current_selections[index].character;
 if(character<0||character>=10){*error=ERANGE;return 0;}
 c->profiles[profile][character].enabled=enabled;return 1;
}
/* 51540/515D0 called by DebugMenu row 3: resolve the actual authoritative
 * profile mapping and the live kind1 character, then write the source byte
 * and inverse bit 14 before the original kind1 commit. */
int ssx3_game_services_debug_profile_enabled(struct ssx3_game_services_owner *owner,int write,int *enabled,int *error)
{
 if(!error||!enabled)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 if(!owner->data||!owner->data->mode_selection){*error=EINVAL;return 0;}
 int32_t index=owner->data->mode_selection->order[0],profile=-1;
 if(index<0||index>=6||!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>=3){*error=EINVAL;return 0;}
 int32_t character=owner->data->current_selections[index].character;
 if(character<0||character>=10){*error=EINVAL;return 0;}
 struct ssx3_character_settings *settings=&characters->profiles[profile][character];
 if(write){settings->enabled=(uint8_t)(*enabled!=0);
  ssx3_character_progress_set(settings,14,!*enabled);
  commit_character_selections(owner,characters);}
 else *enabled=settings->enabled;return 1;
}
/* 50FD0 followed by kind1 virtual-zero; DebugMenu row 5 writes only this
 * direct cell and does not change controller, variant, or mapping. */
int ssx3_game_services_debug_character(struct ssx3_game_services_owner *owner,int32_t character,int *error)
{
 if(!error)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 struct ssx3_character_selection *selection=&owner->data->current_selections[0];
 if(!(selection->flags&4u)){uint8_t v=(uint8_t)character;memcpy(&selection->character,&v,1);}
 commit_character_selections(owner,characters);return 1;
}
/* 51EA0 writes the byte in the live kind1 cell selected by kind0's active
 * ordering, followed by kind1 virtual-zero. */
int ssx3_game_services_debug_control_map(struct ssx3_game_services_owner *owner,int write,int32_t *value,int *error)
{
 if(!error||!value)return 0;*error=0;if(!owner){*error=EINVAL;return 0;}
 if(!pthread_equal(owner->source_thread,pthread_self())){*error=EPERM;return 0;}
 struct ssx3_character_process *characters=NULL;if(!ssx3_game_services_characters(owner,&characters,error))return 0;
 if(!owner->data||!owner->data->mode_selection){*error=EINVAL;return 0;}
 int32_t index=owner->data->mode_selection->order[0];if(index<0||index>=6){*error=ERANGE;return 0;}
 if(write){owner->data->current_selections[index].values[0]=(uint8_t)*value;commit_character_selections(owner,characters);}
 else {int8_t current;memcpy(&current,&owner->data->current_selections[index].values[0],1);*value=current;}return 1;
}

#include "gameplay/awards/apply.h"
/* All award callbacks are synchronous on Source. The only external callback,
 * HUD event8, writes notice timing alone; it cannot switch these mappings. */
static int kind_existing_source(struct ssx3_game_services_owner *o,unsigned kind,int *present)
{
 if(!o||!present||kind>=14)return EINVAL;*present=0;
 if(!pthread_equal(o->source_thread,pthread_self()))return EPERM;
 if(!o->ready||o->closing||!o->current)return EBUSY;
 *present=o->services[kind]!=NULL;return 0;
}
static void kind_existing_on_source(void *context)
{
 struct services_call *call=context;
 call->native_error=kind_existing_source(call->owner,(unsigned)call->mode_value,call->kind0_present);
 call->result=!call->native_error;
}
int ssx3_game_services_kind_existing(struct ssx3_game_services_owner *o,unsigned kind,int *present)
{
 if(!o||!present||kind>=14)return EINVAL;*present=0;
 struct services_call call={.owner=o,.mode_value=(int32_t)kind,.kind0_present=present};int native=0;
 if(!invoke_service(&call,kind_existing_on_source,&native))return native?native:EIO;
 return 0;
}
static void kind_access_on_source(void *context)
{
 struct services_call *call=context;struct ssx3_game_services_owner *o=call->owner;
 ++o->active_calls;
 if(!ensure_source(o)){finish_service_call(call);return;}
 *call->kind0_present=o->current&&o->services[(unsigned)call->mode_value];
 call->result=1;--o->active_calls;
}
int ssx3_game_services_kind_access(struct ssx3_game_services_owner *o,unsigned kind,int *present)
{
 if(!o||!present||kind>=14)return EINVAL;*present=0;
 struct services_call call={.owner=o,.mode_value=(int32_t)kind,.kind0_present=present};int error=0;
 if(!invoke_service(&call,kind_access_on_source,&error))return error?error:EIO;
 return 0;
}
struct wscript_replay_service_call {struct services_call base;struct ssx3_wscript_process *script;struct ssx3_replay_frame *frame;int restore;};
static void wscript_replay_service_on_source(void *context)
{
 struct wscript_replay_service_call *call=context;struct ssx3_game_services_owner *owner=call->base.owner;
 if(!owner->ready||owner->closing||owner->state_load_loan||owner->active_calls){call->base.native_error=EBUSY;return;}
 if(!owner->process||!owner->process->gameplay||!owner->process->gameplay->world||!call->script->map_process||call->script->map_process->parent!=&owner->process->gameplay->world->parent){call->base.native_error=EINVAL;return;}
 ++owner->active_calls;
 call->base.native_error=call->restore?ssx3_wscript_replay_restore(call->script,call->frame):ssx3_wscript_replay_write(call->script,call->frame);
 call->base.result=call->base.native_error==0;--owner->active_calls;
}
static int wscript_replay_service_run(struct ssx3_game_services_owner *owner,struct ssx3_wscript_process *script,struct ssx3_replay_frame *frame,int restore)
{
 if(!owner||!script||!frame)return EINVAL;struct wscript_replay_service_call call={.base={.owner=owner},.script=script,.frame=frame,.restore=restore};int error=0;
 return invoke_service(&call.base,wscript_replay_service_on_source,&error)?0:error?error:EIO;
}
int ssx3_game_services_wscript_replay_write(struct ssx3_game_services_owner *owner,struct ssx3_wscript_process *script,struct ssx3_replay_frame *frame)
{return wscript_replay_service_run(owner,script,frame,0);}
int ssx3_game_services_wscript_replay_restore(struct ssx3_game_services_owner *owner,struct ssx3_wscript_process *script,struct ssx3_replay_frame *frame)
{return wscript_replay_service_run(owner,script,frame,1);}

_Static_assert(sizeof(struct ssx3_character_record)==12, "record layout");
_Static_assert(offsetof(struct ssx3_character_record,value)==4, "record values");
_Static_assert(sizeof(struct ssx3_character_mode_slot)==3, "mode slot layout");
struct replay_service_call {struct services_call base;struct ssx3_replay_frame *frame;int restore;};
static int replay_service_transfer(struct replay_service_call *call,void *bytes,uint32_t count)
{
 return call->restore?ssx3_replay_frame_read(call->frame,bytes,count):ssx3_replay_frame_write(call->frame,bytes,count);
}
_Static_assert(sizeof(struct ssx3_game_random)==24,"game random size");
_Static_assert(offsetof(struct ssx3_game_random,accumulator)==0,"game random accumulator");
_Static_assert(offsetof(struct ssx3_game_random,sum1)==4,"game random sum1");
_Static_assert(offsetof(struct ssx3_game_random,sum2)==8,"game random sum2");
_Static_assert(offsetof(struct ssx3_game_random,sum3)==12,"game random sum3");
_Static_assert(offsetof(struct ssx3_game_random,sum4)==16,"game random sum4");
_Static_assert(offsetof(struct ssx3_game_random,counter)==20,"game random counter");
static void replay_process_on_source(void *context)
{
 struct replay_service_call *call=context;struct ssx3_game_services_owner *owner=call->base.owner;
 if(!owner->ready||owner->closing||owner->state_load_loan||owner->active_calls){call->base.native_error=EBUSY;return;}
 if(!owner->process){call->base.native_error=ENODATA;return;}++owner->active_calls;
 struct ssx3_native_game_process_context *process=owner->process;struct ssx3_game_random random=process->gameplay_random;
 uint32_t class6=process->actor_counters.next_class6_id,id=process->actor_counters.next_id;
 int e=replay_service_transfer(call,&random,24);if(e)goto done;if(call->restore)process->gameplay_random=random;
 e=replay_service_transfer(call,&class6,4);if(e)goto done;if(call->restore)process->actor_counters.next_class6_id=class6;
 e=replay_service_transfer(call,&id,4);if(e)goto done;if(call->restore)process->actor_counters.next_id=id;
 done:call->base.native_error=e;call->base.result=e==0;--owner->active_calls;
}
static int replay_process_run(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame,int restore)
{
 if(!owner||!frame)return EINVAL;struct replay_service_call call={.base={.owner=owner},.frame=frame,.restore=restore};int error=0;
 return invoke_service(&call.base,replay_process_on_source,&error)?0:error?error:EIO;
}
int ssx3_game_services_replay_process_write(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame)
{return replay_process_run(owner,frame,0);}
int ssx3_game_services_replay_process_restore(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame)
{return replay_process_run(owner,frame,1);}
static int replay_service_profile(struct ssx3_character_process *characters,unsigned selection,unsigned *profile,unsigned *character)
{
 if(selection>=19||characters->active_selections[selection]>=6)return ERANGE;
 const struct ssx3_character_selection *item=&characters->selections[characters->active_selections[selection]];
 int32_t category=item->identity==-1?2:(int32_t)(item->flags&1u);
 if(item->character<0||item->character>=10)return ERANGE;
 *profile=(unsigned)category;*character=(unsigned)item->character;return 0;
}
static void replay_service_on_source(void *context)
{
 struct replay_service_call *call=context;struct ssx3_game_services_owner *owner=call->base.owner;
 ++owner->active_calls;
 if(!ensure_source(owner)){finish_service_call(&call->base);return;}
 int error=0;uint32_t provider=0;
 while(provider<3&&owner->providers[provider]!=owner->current)++provider;
 if(provider>=3){error=EINVAL;goto done;}
 error=replay_service_transfer(call,&provider,4);if(error)goto done;
 if(provider>=3){error=ERANGE;goto done;}
 if(call->restore)owner->current=owner->providers[provider];
 struct ssx3_character_process *characters=owner->current->characters;
 if(!characters){error=ENODATA;goto done;}
 for(unsigned kind=0;kind<14;kind++){
  int present=0;error=kind_existing_source(owner,kind,&present);if(error)goto done;
  if(!present)continue;
  if(kind==10){
   unsigned category,character;error=replay_service_profile(characters,0,&category,&character);if(error)goto done;
   struct ssx3_character_settings *settings=&characters->profiles[0][character];
   error=replay_service_transfer(call,settings->records,0x114);if(error)goto done;
   error=replay_service_transfer(call,settings->descriptors,0x160);if(error)goto done;
   error=replay_service_transfer(call,&owner->services[10]->writable,1);if(error)goto done;
  }else if(kind==12){
   int32_t count=(int32_t)characters->active_selections[12];
   error=replay_service_transfer(call,&count,4);if(error)goto done;
   if(count>19){error=ERANGE;goto done;}
   for(int32_t i=0;i<count;i++){
    unsigned category,character;error=replay_service_profile(characters,(unsigned)i,&category,&character);if(error)goto done;
    struct ssx3_character_settings *settings=&characters->profiles[category][character];
    for(unsigned j=0;j<10;j++){
     error=replay_service_transfer(call,&settings->mode_slots[j],3);if(error)goto done;
    }
   }
  }
 }
done:
 call->base.native_error=error;call->base.result=error==0;--owner->active_calls;
}
static int replay_service_run(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame,int restore)
{
 if(!owner||!frame)return EINVAL;
 struct replay_service_call call={.base={.owner=owner},.frame=frame,.restore=restore};int error=0;
 return invoke_service(&call.base,replay_service_on_source,&error)?0:error?error:EIO;
}
static void replay_scan_on_source(void *context)
{
 struct replay_service_call *call=context;struct ssx3_game_services_owner *owner=call->base.owner;
 if(!owner->ready||owner->closing||owner->state_load_loan||owner->active_calls){call->base.native_error=EBUSY;return;}
 if(!owner->process||!owner->current){call->base.native_error=ENODATA;return;}
 ++owner->active_calls;
 unsigned char bytes[0x160];uint32_t provider;int32_t count=0;int e=ssx3_replay_frame_read(call->frame,bytes,32);
 if(!e)e=ssx3_replay_frame_read(call->frame,&provider,4);
 if(!e&&provider>=3)e=ERANGE;
 struct ssx3_character_process *characters=!e&&owner->providers[provider]?owner->providers[provider]->characters:NULL;
 if(!e&&!characters)e=ENODATA;
 if(!e&&owner->services[10]){
  unsigned profile,character;e=replay_service_profile(characters,0,&profile,&character);
  if(!e)e=ssx3_replay_frame_read(call->frame,bytes,0x114);
  if(!e)e=ssx3_replay_frame_read(call->frame,bytes,0x160);
  if(!e)e=ssx3_replay_frame_read(call->frame,bytes,1);
 }
 if(!e&&owner->services[12]){
  e=ssx3_replay_frame_read(call->frame,&count,4);if(!e&&count>19)e=ERANGE;
  for(int32_t i=0;!e&&i<count;i++){
   unsigned profile,character;e=replay_service_profile(characters,(unsigned)i,&profile,&character);
   if(!e)e=ssx3_replay_frame_read(call->frame,bytes,30);
  }
 }
 call->base.native_error=e;call->base.result=!e;--owner->active_calls;
}
int ssx3_game_services_replay_scan(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame)
{
 if(!owner||!frame)return EINVAL;
 struct replay_service_call call={.base={.owner=owner},.frame=frame};int error=0;
 return invoke_service(&call.base,replay_scan_on_source,&error)?0:error?error:EIO;
}
int ssx3_game_services_replay_write(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame)
{return replay_service_run(owner,frame,0);}
int ssx3_game_services_replay_restore(struct ssx3_game_services_owner *owner,struct ssx3_replay_frame *frame)
{return replay_service_run(owner,frame,1);}

static void message_center_set_open_on_source(void *context)
{
 struct services_call *call=context;struct ssx3_game_services_owner *o=call->owner;
 ++o->active_calls;if(!ensure_source(o)){finish_service_call(call);return;}
 if(!o->characters||!o->data){call->native_error=ENODATA;goto done;}
 unsigned index=o->characters->active_selections[0];int32_t profile=-1;
 if(index>=6||!ssx3_character_selected_category(o->characters,0,&profile)||profile<0||profile>=3){call->native_error=ERANGE;goto done;}
 int32_t character=o->data->current_selections[index].character;
 if(character<0||character>=10){call->native_error=ERANGE;goto done;}
 struct ssx3_character_settings *settings=&o->characters->profiles[profile][character];
 if(call->mode_value)settings->result_flags[0]|=UINT32_C(1)<<7;else settings->result_flags[0]&=~(UINT32_C(1)<<7);
 done:
 call->result=!call->native_error;--o->active_calls;
}
int ssx3_game_services_message_center_set_open(struct ssx3_game_services_owner *o,int open)
{
 if(!o)return EINVAL;struct services_call call={.owner=o,.mode_value=open!=0};int error=0;
 return invoke_service(&call,message_center_set_open_on_source,&error)?0:error?error:EIO;
}
struct message_center_constructor_call {struct services_call base;struct ssx3_native_game_process_context *process;int32_t *mode;};
static void message_center_constructor_on_source(void *context)
{
 struct message_center_constructor_call *call=context;struct ssx3_game_services_owner *o=call->base.owner;
 if(o->process!=call->process){call->base.native_error=ENODATA;return;}
 if(call->process->message_center_request==-1){*call->mode=2;call->base.result=1;return;}
 ++o->active_calls;
 if(!ensure_source(o)){finish_service_call(&call->base);return;}
 if(!o->characters||!o->data){call->base.native_error=ENODATA;goto done;}
 unsigned index=o->characters->active_selections[0];int32_t profile=-1;
 if(index>=6||!ssx3_character_selected_category(o->characters,0,&profile)||profile<0||profile>=3){call->base.native_error=ERANGE;goto done;}
 int32_t character=o->data->current_selections[index].character;
 if(character<0||character>=10){call->base.native_error=ERANGE;goto done;}
 struct ssx3_character_settings *settings=&o->characters->profiles[profile][character];
 *call->mode=(settings->result_flags[0]&(UINT32_C(1)<<7))?0:1;
 if(!ensure_source(o)){finish_service_call(&call->base);return;}
 settings->result_flags[0]|=UINT32_C(1)<<7;
 done:
 call->base.result=!call->base.native_error;--o->active_calls;
}
int ssx3_game_services_message_center_constructor(struct ssx3_game_services_owner *o,struct ssx3_native_game_process_context *process,int32_t *mode)
{
 if(!o||!process||!mode)return EINVAL;
 struct message_center_constructor_call call={.base={.owner=o},.process=process,.mode=mode};int error=0;
 return invoke_service(&call.base,message_center_constructor_on_source,&error)?0:error?error:EIO;
}
struct overlay_request_call {struct services_call base;struct ssx3_native_game_process_context *process;};
static void overlay_request_on_source(void *context)
{
 struct overlay_request_call *call=context;struct ssx3_game_services_owner *o=call->base.owner;
 ++o->active_calls;
 if(!ensure_source(o)){finish_service_call(&call->base);return;}
 if(o->process!=call->process||!o->mode){call->base.native_error=ENODATA;goto done;}
 if(!o->mode->replay_active){
  if(!ensure_source(o)){finish_service_call(&call->base);return;}
  if((uint8_t)o->mode->selection.session==0){
   call->process->message_center_request=0;
   if(!ensure_source(o)){finish_service_call(&call->base);return;}
   if(!o->characters||!o->data)call->base.native_error=ENODATA;
   else {unsigned index=o->characters->active_selections[0];
    if(index>=6)call->base.native_error=ERANGE;
    else o->data->current_selections[index].flags|=UINT32_C(8);
   }
  }
 }
 done:
 call->base.result=!call->base.native_error;--o->active_calls;
}
int ssx3_game_services_overlay_request(struct ssx3_game_services_owner *o,struct ssx3_native_game_process_context *process)
{
 if(!o||!process)return EINVAL;
 struct overlay_request_call call={.base={.owner=o},.process=process};int error=0;
 return invoke_service(&call.base,overlay_request_on_source,&error)?0:error?error:EIO;
}
struct hud_selection_call {struct services_call base;unsigned player;int32_t *out;};
static void hud_selection_on_source(void *context)
{
 struct hud_selection_call *call=context;struct ssx3_game_services_owner *o=call->base.owner;
 ++o->active_calls;
 if(!ensure_source(o)){finish_service_call(&call->base);return;}
 if(!o->characters||!o->data)call->base.native_error=ENODATA;
 else call->base.native_error=ssx3_player_manager_selection_value(o->characters,o->data,call->player,call->out);
 call->base.result=!call->base.native_error;--o->active_calls;
}
int ssx3_game_services_hud_selection_value(struct ssx3_game_services_owner *o,unsigned player,int32_t *out)
{
 if(!o||!out)return EINVAL;
 struct hud_selection_call call={.base={.owner=o},.player=player,.out=out};int error=0;
 return invoke_service(&call.base,hud_selection_on_source,&error)?0:error?error:EIO;
}
struct hud_collectible_call {struct services_call base;unsigned player,course;int32_t *out;};
static void hud_collectible_on_source(void *context)
{
 struct hud_collectible_call *call=context;struct ssx3_game_services_owner *o=call->base.owner;
 if(!o->ready||o->closing||o->state_load_loan||o->active_calls||!o->characters){call->base.native_error=EBUSY;return;}
 ++o->active_calls;struct ssx3_character_process *c=o->characters;int32_t profile;
 if(call->player>=6||call->course>=23||c->active_selections[call->player]>=6||
    !ssx3_character_selected_category(c,call->player,&profile)||profile<0||profile>=3)call->base.native_error=ERANGE;
 else {int32_t character=c->selections[c->active_selections[call->player]].character;
  if(character<0||character>=10)call->base.native_error=ERANGE;
  else {int8_t count;memcpy(&count,&c->profiles[profile][character].records[call->course].enabled,1);*call->out=count;}}
 call->base.result=!call->base.native_error;--o->active_calls;
}
int ssx3_game_services_hud_collectible_count(struct ssx3_game_services_owner *o,unsigned player,unsigned course,int32_t *out)
{
 if(!o||!out)return EINVAL;
 struct hud_collectible_call call={.base={.owner=o},.player=player,.course=course,.out=out};int error=0;
 return invoke_service(&call.base,hud_collectible_on_source,&error)?0:error?error:EIO;
}
struct hud_name_call {struct services_call base;unsigned player;char *out;};
static void hud_name_on_source(void *context)
{
 struct hud_name_call *call=context;struct ssx3_game_services_owner *o=call->base.owner;++o->active_calls;
 if(!ensure_source(o)){finish_service_call(&call->base);return;}
 if(!o->services[2]||!o->characters||call->player>=19||o->characters->active_selections[call->player]>=6)call->base.native_error=ENODATA;
 else {struct ssx3_character_process *c=o->characters;const struct ssx3_character_selection *selection=&c->selections[c->active_selections[call->player]];
  int32_t variant=selection->variant,character=selection->character;const char *source;size_t capacity;
  if(variant>=10&&variant<30){source=c->variant_names[variant-10];capacity=sizeof c->variant_names[0];}
  else if(character>=0&&character<10){source=c->characters[character].primary;capacity=sizeof c->characters[0].primary;}
  else {call->base.native_error=ERANGE;source=NULL;capacity=0;}
  if(source){size_t n=0;while(n<capacity&&source[n])++n;if(n==capacity)call->base.native_error=ENODATA;
   else {size_t count=n<3?n:3;memcpy(call->out,source,count);call->out[count]=0;}}
 }
 call->base.result=!call->base.native_error;--o->active_calls;
}
int ssx3_game_services_hud_player_name(struct ssx3_game_services_owner *o,unsigned player,char out[4])
{
 if(!o||!out)return EINVAL;int present=0,error=ssx3_game_services_kind_access(o,2,&present);if(error)return error;
 struct hud_name_call call={.base={.owner=o},.player=player,.out=out};
 return invoke_service(&call.base,hud_name_on_source,&error)?0:error?error:EIO;
}
struct hud_event_call {struct services_call base;int32_t id,*index;int *marked;};
static void hud_event_on_source(void *context)
{
 struct hud_event_call *call=context;struct ssx3_game_services_owner *o=call->base.owner;++o->active_calls;
 if(!ensure_source(o)){finish_service_call(&call->base);return;}
 if(!o->services[10]||!o->characters||!o->mode||!o->mode->prepared){call->base.native_error=ENODATA;}
 else {struct ssx3_character_process *c=o->characters;int32_t index=-1;
  for(int32_t i=0;i<88;i++)if(o->mode->map_catalog.descriptor_ids[i]==call->id){index=i;break;}
  if(c->active_selections[0]>=6)call->base.native_error=ENODATA;
  else {int32_t character=c->selections[c->active_selections[0]].character;
   if(character<0||character>=10)call->base.native_error=ERANGE;
   else {const struct ssx3_character_settings *raw=&c->profiles[0][character];
    uint32_t word=index<0?raw->records[22].value[1]:raw->descriptors[index];
    *call->index=index;*call->marked=(word>>3)&1u;}}
 }
 call->base.result=!call->base.native_error;--o->active_calls;
}
int ssx3_game_services_hud_event_status(struct ssx3_game_services_owner *o,int32_t id,int32_t *index,int *marked)
{
 if(!o||!index||!marked)return EINVAL;int present=0,error=ssx3_game_services_kind_access(o,10,&present);if(error)return error;
 struct hud_event_call call={.base={.owner=o},.id=id,.index=index,.marked=marked};
 return invoke_service(&call.base,hud_event_on_source,&error)?0:error?error:EIO;
}
static void gameplay_playback_on_source(void *context)
{
 struct services_call *call=context;struct ssx3_game_services_owner *o=call->owner;
 int present=0,e=ssx3_game_services_kind_existing(o,5,&present);
 if(e){call->native_error=e;return;}
 /* CCD74 retains the returned service for the Playback arm. The normal
  * arm does not dereference it; its presence does not select the branch. */
 if(!o->data){call->native_error=ENODATA;return;}
 *call->playback=o->data->save_status;call->result=1;
}
int ssx3_game_services_gameplay_playback(struct ssx3_game_services_owner *o,uint8_t *playback)
{
 if(!o||!playback)return EINVAL;
 struct services_call call={.owner=o,.playback=playback};int native=0;
 if(!invoke_service(&call,gameplay_playback_on_source,&native))return native?native:EIO;
 return 0;
}
int ssx3_game_services_hud_progress(struct ssx3_game_services_owner *o,const struct ssx3_player *p,int32_t *value)
{
 if(!o||!p||!value)return EINVAL;
 int present=0,e=ssx3_game_services_kind_access(o,11,&present);if(e)return e;
 if(!present||!o->characters)return ENODATA;
 int32_t selection=p->selection_index;if(selection<0||selection>=19)return ERANGE;
 unsigned index=o->characters->active_selections[selection];if(index>=6)return ERANGE;
 int32_t profile;if(!ssx3_character_selected_category(o->characters,(unsigned)selection,&profile))return ENODATA;
 int32_t character=o->characters->selections[index].character;
 if(profile<0||profile>=3||character<0||character>=10)return ERANGE;
 uint32_t bits=o->characters->profiles[profile][character].progress[0];memcpy(value,&bits,4);return 0;
}
int ssx3_game_services_rider_award_access(struct ssx3_game_services_owner *o,unsigned kind)
{
 int present=0,e=ssx3_game_services_kind_access(o,kind,&present);
 return e?e:present?0:ENODATA;
}
struct award_initialize_call {struct services_call base;struct ssx3_native_game_process_context *process;};
static void award_initialize_on_source(void *context)
{
 struct award_initialize_call *call=context;
 if(call->base.owner->process!=call->process)call->base.native_error=EINVAL;
 else if(!ensure_source(call->base.owner))call->base.native_error=call->base.owner->closing?EBUSY:call->base.owner->error?call->base.owner->error:EIO;
 else if(!call->base.owner->current||!call->base.owner->services[13])call->base.native_error=ENODATA;
 else call->base.native_error=ssx3_rider_award_career_initialize(call->process,call->base.owner);
 call->base.result=call->base.native_error==0;
}
int ssx3_game_services_award_initialize(struct ssx3_game_services_owner *o,struct ssx3_native_game_process_context *p)
{
 if(!o||!p)return EINVAL;struct award_initialize_call call={.base={.owner=o},.process=p};int error=0;
 return invoke_service(&call.base,award_initialize_on_source,&error)?0:error?error:EIO;
}
struct award_equipment_call {struct services_call base;uint16_t identifier;const char *name;int boardgraphic;};
static void award_equipment_on_source(void *context)
{
 struct award_equipment_call *call=context;struct ssx3_game_services_owner *o=call->base.owner;
 if(!ensure_source(o)){call->base.native_error=o->closing?EBUSY:o->error?o->error:EIO;return;}
 if(!o->current||!o->current->characters||!o->services[9]||!o->catalog.loaded){call->base.native_error=ENODATA;return;}
 struct ssx3_character_process *c=o->current->characters;int32_t selection=-1;
 if(!ssx3_character_find_selection(c,0,&selection)||selection<0||selection>=6){call->base.native_error=ENODATA;return;}
 unsigned slot=c->active_selections[selection];if(slot>=6){call->base.native_error=ERANGE;return;}
 int mode=c->selections[slot].character;if(mode<0||(unsigned)mode>=SSX3_BOLT_MODES){call->base.native_error=ERANGE;return;}
 struct ssx3_bolt_span span=o->catalog.primary[mode];
 if(span.first>o->catalog.record_count||span.count>o->catalog.record_count-span.first||
    (span.count&&(!o->catalog.records||!o->catalog.details))){call->base.native_error=EINVAL;return;}
 int16_t id;memcpy(&id,&call->identifier,sizeof id);size_t i=span.first;
 while(i<span.first+span.count&&o->catalog.records[i].equipment_id!=id)++i;
 if(i==span.first+span.count){call->base.native_error=ENOENT;return;}
 call->name=o->catalog.details[i].names[0];call->boardgraphic=(o->catalog.details[i].flags&0x800u)!=0;
 if(!call->name){call->base.native_error=ENODATA;return;}call->base.result=1;
}
int ssx3_game_services_award_equipment(struct ssx3_game_services_owner *o,uint16_t id,const char **name,int *boardgraphic)
{
 if(!o||!name||!boardgraphic)return EINVAL;*name=NULL;*boardgraphic=0;
 struct award_equipment_call call={.base={.owner=o},.identifier=id};int error=0;
 if(!invoke_service(&call.base,award_equipment_on_source,&error))return error?error:EIO;
 *name=call.name;*boardgraphic=call.boardgraphic;return 0;
}
int ssx3_game_services_rider_award_profiles(struct ssx3_game_services_owner *o,struct ssx3_rider_award_services *s)
{
 if(!o||!s)return EINVAL;
 if(!pthread_equal(o->source_thread,pthread_self()))return EPERM;
 if(!o->ready||o->closing||!o->current||!o->current->characters||!o->data)return EBUSY;
 struct ssx3_character_process *c=o->current->characters;
 s->services=o;s->characters=c;
 uint32_t index=c->active_selections[0];if(index>=6)return ERANGE;
 int32_t profile,character=c->selections[index].character;
 if(!ssx3_character_selected_category(c,0,&profile)||profile<0||profile>=3||character<0||character>=10)return ERANGE;
 s->notice_profile=&c->profiles[profile][character];
 s->raw_zero=&c->profiles[0][character];
 /*51140/51F40 use the current service snapshot's character, while4AB40
  * still supplies the authoritative selected profile. */
 int32_t snapshot=o->data->current_selections[index].character;
 if(snapshot<0||snapshot>=10)return ERANGE;
 s->notices=s->flag_settings=&c->profiles[profile][snapshot];
 for(unsigned p=0;p<3;p++){
  s->mapped_by_profile[p]=NULL;int32_t slot=-1;
  if(!ssx3_character_find_selection(c,(int32_t)p,&slot))return ERANGE;
  if(slot<0)continue;
  uint32_t mapped=c->active_selections[slot];if(mapped>=6)return ERANGE;
  int32_t selected,who=c->selections[mapped].character;
  if(!ssx3_character_selected_category(c,(unsigned)slot,&selected)||selected<0||selected>=3||who<0||who>=10)return ERANGE;
  s->mapped_by_profile[p]=&c->profiles[selected][who];
 }
 return 0;
}

struct rider_award_profiles_call {struct ssx3_game_services_owner *owner;struct ssx3_rider_award_services *services;int error;};
static void rider_award_profiles_on_source(void *context)
{struct rider_award_profiles_call *call=context;call->error=ssx3_game_services_rider_award_profiles(call->owner,call->services);}
int ssx3_game_services_rider_award_profiles_marshaled(struct ssx3_game_services_owner *o,struct ssx3_rider_award_services *s)
{
 if(!o||!s)return EINVAL;struct rider_award_profiles_call call={o,s,0};
 if(pthread_equal(o->source_thread,pthread_self()))rider_award_profiles_on_source(&call);
 else {int error=0;struct ssx3_native_execution_manager **slot=o->execution_slot;if(!slot||!*slot)return EPERM;
  if(!ssx3_native_execution_manager_call_source(*slot,rider_award_profiles_on_source,&call,&error))return error?error:EIO;}
 return call.error;
}

int ssx3_game_services_scores_borrow(struct ssx3_game_services_owner *o,struct ssx3_game_score_entry (**out)[5])
{
 if(!o||!out)return EINVAL;*out=NULL;
 if(!pthread_equal(o->source_thread,pthread_self()))return EPERM;
 if(!o->ready||o->closing||!o->services[8])return EBUSY;
 *out=o->scores;return 0;
}
int ssx3_game_services_award_words_borrow(struct ssx3_game_services_owner *o,struct ssx3_mode_award_words **out)
{
 if(!o||!out)return EINVAL;*out=NULL;
 if(!pthread_equal(o->source_thread,pthread_self()))return EPERM;
 if(!o->ready||o->closing||!o->services[13])return EBUSY;
 *out=&((struct award_service *)o->services[13])->words;return 0;
}


struct score_borrow_call {struct ssx3_game_services_owner *owner;struct ssx3_game_score_entry (*scores)[5];struct ssx3_mode_award_words *words;unsigned kind;int error;};
static void score_borrow_on_source(void *context)
{struct score_borrow_call *call=context;call->error=call->kind?ssx3_game_services_award_words_borrow(call->owner,&call->words):ssx3_game_services_scores_borrow(call->owner,&call->scores);}
static int score_borrow_marshaled(struct score_borrow_call *call)
{
 if(pthread_equal(call->owner->source_thread,pthread_self()))score_borrow_on_source(call);
 else {int error=0;struct ssx3_native_execution_manager **slot=call->owner->execution_slot;if(!slot||!*slot)return EPERM;
  if(!ssx3_native_execution_manager_call_source(*slot,score_borrow_on_source,call,&error))return error?error:EIO;}
 return call->error;
}
int ssx3_game_services_scores_borrow_marshaled(struct ssx3_game_services_owner *owner,struct ssx3_game_score_entry (**out)[5])
{if(!owner||!out)return EINVAL;*out=NULL;struct score_borrow_call call={.owner=owner};int e=score_borrow_marshaled(&call);if(!e)*out=call.scores;return e;}
int ssx3_game_services_award_words_borrow_marshaled(struct ssx3_game_services_owner *owner,struct ssx3_mode_award_words **out)
{if(!owner||!out)return EINVAL;*out=NULL;struct score_borrow_call call={.owner=owner,.kind=1};int e=score_borrow_marshaled(&call);if(!e)*out=call.words;return e;}

int ssx3_game_services_player_state_borrow(struct ssx3_game_services_owner *owner,struct ssx3_character_process **characters,struct ssx3_game_services_data **data)
{
 if(!owner||!characters||!data)return EINVAL;
 if(!pthread_equal(owner->source_thread,pthread_self()))return EPERM;
 if(owner->closing||owner->state_load_loan||owner->active_calls)return EBUSY;
 if(!owner->ready||!owner->characters||!owner->data)return ENODATA;
 *characters=owner->characters;*data=owner->data;return 0;
}
/* A synchronous typed rendezvous for a worker borrowing already-loaded
 * Player state. It performs no lazy construction or provider access. */
struct player_state_borrow_call {
 struct ssx3_game_services_owner *owner;
 struct ssx3_character_process *characters;
 struct ssx3_game_services_data *data;
 int error;
};
static void player_state_borrow_on_source(void *context)
{
 struct player_state_borrow_call *call=context;
 call->error=ssx3_game_services_player_state_borrow(call->owner,&call->characters,&call->data);
}
int ssx3_game_services_player_state_borrow_marshaled(struct ssx3_game_services_owner *owner,
 struct ssx3_character_process **characters,struct ssx3_game_services_data **data)
{
 if(!owner||!characters||!data)return EINVAL;
 *characters=NULL;*data=NULL;
 struct player_state_borrow_call call={.owner=owner};
 if(pthread_equal(owner->source_thread,pthread_self()))player_state_borrow_on_source(&call);
 else {
  struct ssx3_native_execution_manager **slot=owner->execution_slot;int error=0;
  if(!slot||!*slot)return EPERM;
  if(!ssx3_native_execution_manager_call_source(*slot,player_state_borrow_on_source,&call,&error))return error?error:EIO;
 }
 if(call.error)return call.error;
 *characters=call.characters;*data=call.data;return 0;
}
/* 4EF70: write and recount the actual player-zero selection on Source.
 * The 166410 caller has already acquired kind10 at the original call site. */
struct collectible_record_call {struct services_call base;int32_t identifier;unsigned bit;};
static void collectible_record_on_source(void *context)
{
 struct collectible_record_call *call=context;struct ssx3_game_services_owner *o=call->base.owner;
 if(!o->ready||o->closing||o->state_load_loan||o->active_calls||!o->characters||!o->data){call->base.native_error=EBUSY;return;}
 ++o->active_calls;struct ssx3_character_process *c=o->characters;unsigned active=c->active_selections[0];int32_t profile;
 if(active>=6||!ssx3_character_selected_category(c,0,&profile)||profile<0||profile>=3)call->base.native_error=ERANGE;
 else {int32_t character=c->selections[active].character;uint32_t row=c->active_selections[16]+(uint32_t)call->identifier;
  if(character<0||character>=10||row>=23||!ssx3_character_record_set_bit(&c->profiles[profile][character].records[row],call->bit))call->base.native_error=ERANGE;}
 call->base.result=!call->base.native_error;--o->active_calls;
}
int ssx3_game_services_collectible_record(struct ssx3_game_services_owner *owner,int32_t identifier,unsigned bit)
{
 if(!owner||bit>=64)return EINVAL;
 struct collectible_record_call call={.base={.owner=owner},.identifier=identifier,.bit=bit};int error=0;
 return invoke_service(&call.base,collectible_record_on_source,&error)?0:error?error:EIO;
}
struct transition_selection_call {struct services_call base;unsigned index;int32_t character,variant;};
static void transition_selection_on_source(void *context)
{
 struct transition_selection_call *call=context;
 struct ssx3_character_process *c;struct ssx3_game_services_data *d;
 int e=ssx3_game_services_player_state_borrow(call->base.owner,&c,&d);
 if(e){call->base.native_error=e;return;}
 /* Both setters use one admitted mapping with no callback between stores. */
 if(call->index>=6||c->active_selections[call->index]>=6){call->base.native_error=ERANGE;return;}
 e=ssx3_player_manager_computer_selection(c,d,call->index,call->character);
 if(!e)e=ssx3_player_manager_set_variant(c,d,call->index,call->variant);
 call->base.native_error=e;call->base.result=!e;
}
int ssx3_game_services_transition_selection(struct ssx3_game_services_owner *owner,unsigned index,int32_t character,int32_t variant)
{
 struct transition_selection_call call={.base={.owner=owner},.index=index,.character=character,.variant=variant};int native=0;
 if(!invoke_service(&call.base,transition_selection_on_source,&native))return native?native:EIO;
 return 0;
}

/* 55830/4B240: source's shared score table, not a profile snapshot. */
int ssx3_game_services_hud_top_score(struct ssx3_game_services_owner *o,int32_t *out)
{
 if(!o||!out)return EINVAL;int present=0,e=ssx3_game_services_kind_access(o,0,&present);
 if(e)return e;if(!present||!o->characters||!o->mode)return ENODATA;
 int32_t group;uint32_t bits=o->characters->active_selections[16];memcpy(&group,&bits,4);
 int32_t event=o->mode->selection.event;
 if(group<0)return ERANGE;
 struct ssx3_character_settings *raw=&o->characters->profiles[0][0];
 struct ssx3_character_score *mapped=ssx3_character_score_for_event(raw,group,event);
 *out=mapped?o->scores[(size_t)(mapped-raw->scores)][0].score:0;return 0;
}

int ssx3_rider_award_grant_other(struct ssx3_rider_award_services *,int32_t,int32_t,unsigned);
/* A0340/A0370/A0320 each obtain kind1 before resolving player zero's
 * current snapshot. Do not resolve other identities on their behalf. */
int ssx3_game_services_finish_notice_profile(struct ssx3_game_services_owner *o,struct ssx3_character_settings **out)
{
 if(!o||!out)return EINVAL;*out=NULL;int present,e=ssx3_game_services_kind_access(o,1,&present);
 if(e)return e;if(!present||!o->current||!o->current->characters||!o->data)return ENODATA;
 struct ssx3_character_process *c=o->current->characters;unsigned index=c->active_selections[0];
 if(index>=6)return ERANGE;int32_t profile,character=o->data->current_selections[index].character;
 if(!ssx3_character_selected_category(c,0,&profile)||profile<0||profile>=3||character<0||character>=10)return ERANGE;
 *out=&c->profiles[profile][character];return 0;
}
static int finish_world_completion(struct ssx3_game_services_owner *o,
 const struct ssx3_frontend_map_catalog *cat,struct ssx3_character_process *c,
 int32_t profile,unsigned peak,int perfect,int *complete)
{
 *complete=0;
  int present,e=ssx3_game_services_kind_access(o,10,&present);if(e)return e;if(!present)return ENODATA;
  int32_t slot=-1;if(!ssx3_character_find_selection(c,profile,&slot))return ERANGE;
  if(slot<0||slot>=6||c->active_selections[slot]>=6)return ENODATA;
  int32_t mapped_profile,who=c->selections[c->active_selections[slot]].character;
  if(!ssx3_character_selected_category(c,(unsigned)slot,&mapped_profile)||mapped_profile<0||mapped_profile>=3||who<0||who>=10)return ERANGE;
  int32_t items=0;struct ssx3_character_settings *mapped=&c->profiles[mapped_profile][who];
  for(unsigned j=0;j<22;j++)if(cat->course_peak[j]==(int32_t)peak){
   int8_t value;memcpy(&value,&mapped->records[j].enabled,1);items+=value;
  }
  int found=0;for(unsigned j=0;j<(perfect?1u:4u);j++)if(items>=cat->group_thresholds[peak][j])found=1;
  if(!found)return 0;
  e=ssx3_game_services_kind_access(o,10,&present);if(e)return e;if(!present)return ENODATA;
  unsigned active=c->active_selections[0];if(active>=6)return ERANGE;
  int raw_character=c->selections[active].character;if(raw_character<0||raw_character>=10)return ERANGE;
  struct ssx3_character_settings *raw=&c->profiles[0][raw_character];int32_t marked=0;
  for(unsigned j=0;j<88;j++)if(cat->descriptor_groups[j]==(int32_t)peak&&(raw->descriptors[j]&8u))++marked;
  found=0;for(unsigned j=0;j<(perfect?1u:4u);j++)if(marked>=cat->marked_thresholds[peak][j])found=1;
  *complete=found;return 0;
}
/* 53970/534F0: short circuit before acquiring kind 10 or kind 8.  The
 * aggregate award binding also resolves unrelated profiles and is therefore
 * unsuitable for this query. */
int ssx3_game_services_finish_all_perfect(struct ssx3_game_services_owner *o,
 const struct ssx3_frontend_map_catalog *cat,struct ssx3_character_process *c,
 int32_t profile,int32_t character,int *complete)
{
 if(!o||!cat||!c||!complete||profile<0||profile>=3||character<0||character>=10)return EINVAL;
 if(!pthread_equal(o->source_thread,pthread_self()))return EPERM;
 struct ssx3_character_settings *selected=&c->profiles[profile][character];
 *complete=0;
 for(unsigned peak=0;peak<3;peak++)for(unsigned kind=0;kind<4;kind++)for(unsigned i=0;i<5;i++){
  int event=cat->score_requirements[peak][kind][i][0];
  int course=cat->score_requirements[peak][kind][i][1];
  if(event<0)break;
  if(kind==3)continue;
  if(kind!=2){
   struct ssx3_character_score *score=ssx3_character_score_for_event(selected,course,event);
   int rank=score?score->selection:-1;
   if((event>=4&&event<=11)?rank==-1:(rank!=0&&rank!=1))return 0;
   continue;
  }
  int yes,e=finish_world_completion(o,cat,c,profile,peak,1,&yes);if(e)return e;if(!yes)return 0;
 }
 int present,e=ssx3_game_services_kind_access(o,8,&present);if(e)return e;if(!present)return ENODATA;
 unsigned active=c->active_selections[0];if(active>=6)return ERANGE;
 int who=c->selections[active].character;if(who<0||who>=10)return ERANGE;
 struct ssx3_character_settings *raw=&c->profiles[0][who];int sum=0;
 for(unsigned i=0;i<8;i++){uint8_t b=(uint8_t)(raw->secondary_counters[i/4]>>(8*(i%4)));int8_t v;memcpy(&v,&b,1);sum+=v;}
 *complete=sum>=24;return 0;
}
/* 53620: the progress and world branches acquire their own services only
 * when selected. Score-only branches do not borrow unrelated profiles. */
int ssx3_game_services_finish_completion(struct ssx3_game_services_owner *o,
 const struct ssx3_frontend_map_catalog *cat,struct ssx3_character_process *c,
 int32_t profile,int32_t character,unsigned peak,unsigned kind,int *complete)
{
 if(!o||!cat||!c||!complete||profile<0||profile>=3||character<0||character>=10||peak>=3||kind>3)return EINVAL;
 if(!pthread_equal(o->source_thread,pthread_self()))return EPERM;
 if(kind==2)return finish_world_completion(o,cat,c,profile,peak,0,complete);
 if(kind==3){int present,e=ssx3_game_services_kind_access(o,11,&present);if(e)return e;if(!present)return ENODATA;}
 struct ssx3_character_settings *v=&c->profiles[profile][character];
 return ssx3_rider_award_completion(cat,v,v,v,profile,peak,kind,complete);
}
/* A1BF0, reached by reward 11/12 after item grants. */
int ssx3_game_services_finish_world_notices(struct ssx3_rider_award_services *s,int32_t profile)
{
 if(profile!=0)return 0;
 if(!s||!s->services||!s->catalog||!s->characters)return EINVAL;
 struct ssx3_game_services_owner *o=s->services;int present,e;
 e=ssx3_game_services_kind_access(o,13,&present);if(e)return e;if(!present)return ENODATA;
 e=ssx3_game_services_kind_access(o,1,&present);if(e)return e;if(!present)return ENODATA;
 if(!o->data)return ENODATA;struct ssx3_character_process *c=s->characters;
 int selected=-1;for(unsigned i=0;i<6;i++){
  unsigned index=c->active_selections[i];if(index>=6)return ERANGE;
  if(o->data->current_selections[index].identity>-1){selected=(int)index;break;}
 }
 if(selected<0)return ENODATA;
 int32_t character=o->data->current_selections[selected].character;
 if(character<0||character>=10)return ERANGE;
 unsigned active=c->active_selections[0];if(active>=6)return ERANGE;
 int32_t gate_profile,gate_character=c->selections[active].character;
 if(!ssx3_character_selected_category(c,0,&gate_profile)||gate_profile<0||gate_profile>=3||gate_character<0||gate_character>=10)return ERANGE;
 struct ssx3_character_settings *gate=&c->profiles[gate_profile][gate_character];
 for(unsigned peak=0;peak<2;peak++){
  if(!(gate->selection_flags&(UINT32_C(1)<<(12+peak))))continue;
  int yes;e=ssx3_game_services_finish_completion(o,s->catalog,c,0,character,peak,2,&yes);if(e)return e;if(!yes)continue;
  struct ssx3_character_settings *flags=NULL;
  e=ssx3_game_services_finish_notice_profile(o,&flags);if(e)return e;
  uint32_t mask=UINT32_C(1)<<(22+peak);if(flags->result_flags[1]&mask)continue;
  e=ssx3_game_services_finish_notice_profile(o,&flags);if(e)return e;flags->result_flags[1]|=mask;
  struct ssx3_character_settings *notices=NULL;e=ssx3_game_services_finish_notice_profile(o,&notices);if(e)return e;
  e=ssx3_rider_award_notice_enqueue(notices,s->random,s->ui,0xf9+peak);if(e)return e;
 }
 return 0;
}
/* D54A4 -> 515D0(0,0,course-id), on the real profile owner. */
static void state10_visit_on_source(void *context)
{
 struct services_call *call=context;struct ssx3_game_services_owner *o=call->owner;
 if(o->closing||o->state_load_loan||o->active_calls){call->native_error=EBUSY;return;}
 ++o->active_calls;
 if(!o->ready||!o->characters||!o->data){call->native_error=ENODATA;goto done;}
 struct ssx3_character_process *c=o->characters;int32_t profile;
 if(!ssx3_character_selected_category(c,0,&profile)||profile<0||profile>=3||c->active_selections[0]>=6){call->native_error=ERANGE;goto done;}
 int ch=o->data->current_selections[c->active_selections[0]].character;
 if(ch<0||ch>=10){call->native_error=ERANGE;goto done;}
 c->profiles[profile][ch].progress[2]|=UINT32_C(1)<<((uint32_t)call->mode_value&31u);call->result=1;
done:--o->active_calls;
}
int ssx3_game_services_state10_visit(struct ssx3_game_services_owner *o,int32_t course)
{
 if(!o)return EINVAL;struct services_call call={.owner=o,.mode_value=course};int error=0;
 if(!invoke_service(&call,state10_visit_on_source,&error))return error?error:EIO;return 0;
}
/* CD9F0: keep the actual provider and award profiles on their Source actor. */
struct finish_result_call {struct services_call base;struct ssx3_player *player;};
static void finish_result_on_source(void *context)
{
 struct finish_result_call *call=context;struct ssx3_game_services_owner *owner=call->base.owner;
 int e=0;const char *stage="admission";int32_t selected=-1;struct ssx3_player *p=call->player;
 /* The external borrow rejects active calls. Acquire the Source actor loan
  * before marking this invocation active; nested service operations stay
  * protected from retirement until the bridge returns. */
 if(owner->closing||owner->state_load_loan||owner->active_calls){call->base.native_error=EBUSY;call->base.result=0;return;}
 ++owner->active_calls;
 struct ssx3_native_game_process_context *process=owner->process;
 struct ssx3_native_gameplay_state *g=process?process->gameplay:NULL;
 if(!p||!p->metrics||!g||!g->players){e=ENODATA;goto done;}
 if(p->manager_owner!=g->players||p->metrics->player!=p){e=EINVAL;goto done;}
 stage="selected handler";e=ssx3_game_mode_selected_handler(&process->game_mode,&selected);if(e)goto done;
 if(selected!=0&&selected!=1&&selected!=2&&selected!=4&&selected!=5&&selected!=6&&selected!=7&&selected!=8&&selected!=9){e=ENOTSUP;goto done;}
 if(selected==2&&!process->game_mode.h2){e=ENODATA;goto done;}
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 struct ssx3_rider_award_services awards={.services=owner,.catalog=&process->game_mode.map_catalog,
  .results=&process->rider_awards,.ui=g->ui,
  .next_threshold=&process->rider_award_next_threshold};
 if(p->selection_index<0||p->selection_index>=10){e=ERANGE;goto done;}
 if(selected==0||selected==1||selected==5||selected==6){if(!owner->ready||!owner->characters||!owner->data){e=ENODATA;goto done;}
  characters=owner->characters;data=owner->data;
  stage="handler result";e=(selected>=4&&selected<=7)?ssx3_game_mode_challenge_result(&process->game_mode,g->players,owner,characters,data,(unsigned)p->selection_index):selected==0?ssx3_game_mode_handler0_result(&process->game_mode,g->players,owner,characters,data,(unsigned)p->selection_index):ssx3_game_mode_handler1_result(&process->game_mode,g->players,owner,characters,data,(unsigned)p->selection_index);if(e)goto done;}
 if(selected==4||selected==7){stage="challenge result";e=ssx3_game_mode_challenge_result(&process->game_mode,g->players,owner,NULL,NULL,(unsigned)p->selection_index);if(e)goto done;}
 if(selected==8){stage="multiplayer race result";e=ssx3_game_mode_multiplayer_race_result(&process->game_mode,g->players,(unsigned)p->selection_index);if(e)goto done;}
 if(selected==9){stage="multiplayer competition result";e=ssx3_game_mode_multiplayer_competition_result(&process->game_mode,g->players,(unsigned)p->selection_index);if(e)goto done;}
 /* Handler 2 virtual +1C is CD740, an actual RET4. */
 stage="course/replay";int present=0;e=ssx3_game_services_kind_access(owner,0,&present);if(e)goto done;
 int32_t course=process->game_mode.selection.course;if(course<0||course>=23){e=ERANGE;goto done;}
 if(process->game_mode.map_catalog.course_id[course]>=17)goto done;
 if(!g->replay){e=ENODATA;goto done;}awards.live_phase=&g->replay->state;
 if(g->replay->state!=0&&g->replay->state<10)goto done;
 if(!process->frontend){e=ENODATA;goto done;}
 stage="score owner";e=ssx3_game_services_kind_access(owner,8,&present);if(e)goto done;
 if(!characters){if(!owner->ready||!owner->characters||!owner->data){e=ENODATA;goto done;}
  characters=owner->characters;data=owner->data;}
 struct ssx3_game_score_entry (*scores)[5]=NULL;e=ssx3_game_services_scores_borrow(owner,&scores);if(e||!scores){if(!e)e=ENODATA;goto done;}
 int32_t score=process->game_mode.results[p->selection_index];
 stage="score submission";e=ssx3_mode_result_submit(owner,data,characters,scores,&process->game_mode.selection,&process->game_mode.map_catalog,
  &process->frontend->frontend_rules,process->frontend->locale,(unsigned)p->selection_index,&p->metrics->statistics,(uint32_t)score);if(e)goto done;
 uint8_t flag,rank_dirty;e=ssx3_game_mode_script_gates(&process->game_mode,&flag,&rank_dirty);if(e)goto done;
 if(p->selection_index==0||rank_dirty){
  if(process->frontend->audio&&process->frontend->audio->owner&&process->frontend->audio->owner->process)
   awards.random=process->frontend->audio->owner->process->random;
 }
 if(p->selection_index==0){
  int32_t profile;if(!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>=3||characters->active_selections[0]>=6){e=ERANGE;goto done;}
  int character=characters->selections[characters->active_selections[0]].character;if(character<0||character>=10){e=ERANGE;goto done;}
  e=ssx3_game_services_kind_access(owner,13,&present);if(e)goto done;
  awards.characters=characters;int complete;
  stage="all-perfect query";e=ssx3_game_services_finish_all_perfect(owner,awards.catalog,characters,profile,character,&complete);if(e)goto done;
  if(complete&&!(characters->profiles[profile][profile].summary&1)){
   stage="all-perfect reward";e=ssx3_rider_award_grant_other(&awards,profile,character,0);if(e)goto done;
  }
 }
 if(rank_dirty){
  awards.characters=characters;
  stage="rank publication";e=ssx3_mode_result_publish_rank(&awards,data,&process->game_mode.selection,g->replay,
   (unsigned)p->selection_index,process->game_mode.ranks[p->selection_index],score);
 }

done:if(e)fprintf(stderr,"FINISH_RESULT_FAILURE stage=%s handler=%d player=%d error=%d\n",stage,selected,p?p->selection_index:-1,e);
 call->base.native_error=e;call->base.result=!e;--owner->active_calls;
}
int ssx3_game_services_finish_result(struct ssx3_game_services_owner *owner,struct ssx3_player *player)
{
 struct finish_result_call call={.base={.owner=owner},.player=player};int error=0;
 return invoke_service(&call.base,finish_result_on_source,&error)?0:error?error:EIO;
}

int ssx3_game_services_state_buffer_delivered(struct ssx3_game_services_owner *o,size_t size)
{
 if(!o||!pthread_equal(o->source_thread,pthread_self()))return EPERM;
 if(!o->ready||o->closing||!o->state_load_loan||!o->data||!o->data->save_stream)return EBUSY;
 if(size>ssx3_game_services_data_stream_capacity(o->data)||size<o->data->save_stream_bytes)return ERANGE;o->data->save_stream_bytes=size;return 0;
}
struct replay_file_service_call {struct services_call base;const void *borrower;const void **bytes;size_t *size;int release;};
static void replay_file_on_source(void *context)
{
 struct replay_file_service_call *c=context;struct ssx3_game_services_owner *o=c->base.owner;
 if(!o->ready||o->closing||o->state_load_loan){c->base.native_error=EBUSY;return;}
 if(c->release){if(o->replay_file_borrower!=c->borrower){c->base.native_error=EINVAL;return;}if(!o->data){c->base.native_error=ENODATA;return;}
  ssx3_game_services_data_stream_close(o->data);o->replay_file_borrower=NULL;c->base.result=1;return;}
 if(o->replay_file_borrower&&o->replay_file_borrower!=c->borrower){c->base.native_error=EBUSY;return;}
 if(!o->data||(!o->replay_file_borrower&&!o->data->save_status)){c->base.native_error=ENODATA;return;}
 if(!ssx3_game_services_data_stream_view(o->data,c->bytes,c->size)){c->base.native_error=ENODATA;return;}o->replay_file_borrower=c->borrower;c->base.result=1;
}
int ssx3_game_services_state_buffer_view(struct ssx3_game_services_owner *o,const void *borrower,const void **bytes,size_t *size)
{
 if(!o||!borrower||!bytes||!size)return EINVAL;*bytes=NULL;*size=0;struct replay_file_service_call c={.base={.owner=o},.borrower=borrower,.bytes=bytes,.size=size};int e=0;
 return invoke_service(&c.base,replay_file_on_source,&e)?0:e?e:EIO;
}
int ssx3_game_services_replay_file_release(struct ssx3_game_services_owner *o,const void *borrower)
{
 if(!o||!borrower)return EINVAL;struct replay_file_service_call c={.base={.owner=o},.borrower=borrower,.release=1};int e=0;
 return invoke_service(&c.base,replay_file_on_source,&e)?0:e?e:EIO;
}
