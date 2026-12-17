#include "services/game/game_services_internal.h"
#include "services/game/game_configuration.h"
#include "services/game/game_services_data.h"
#include "services/modes/game_mode.h"
#include "services/modes/game_mode_selection.h"
#include "services/process/execution_manager.h"
#include "frontend/riders/character_process.h"
#include "frontend/ui/first_state_context.h"
#include "frontend/ui/locale.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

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
 return ssx3_game_services_invoke(&call,restore_active_selection_snapshot_on_source,error);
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
 return ssx3_game_services_invoke(&call,commit_current_selection_on_source,error);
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
 uint32_t bit=UINT32_C(1)<<(song%32);
 if((s->detail[16+song/32]&bit)||(debit&&player<2&&(s->progress[0]<5000||s->progress[0]>INT32_MAX))){*error=EINVAL;return 0;}
 s->detail[16+song/32]|=bit;if(debit&&player<2)s->progress[0]-=UINT32_C(5000);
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
