#include "services/errors/diagnostics.h"
#include "platform/common/install.h"
#include "services/saves/save_manager.h"
#include "replay/replay_file.h"
#include "services/saves/autoload_context.h"
#include "services/saves/save_context_base.h"
#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "frontend/ui/locale.h"
#include "frontend/ui/first_state_context.h"
#include "services/saves/save_container.h"
#include <stdio.h>
#include <errno.h>
#include <limits.h>
#include <string.h>

const uint16_t ssx3_autosave_name[]={'A','u','t','o','s','a','v','e',0};
static int local_profiles(const struct ssx3_native_save_manager *m)
{return m->kind==SSX3_SAVE_MANAGER_PROFILE&&ssx3_native_save_device_local(m->device);}
unsigned ssx3_save_manager_limit(const struct ssx3_native_save_manager *m)
{return local_profiles(m)?SSX3_PROFILE_SLOTS:SSX3_SAVE_ROWS;}
static unsigned numbered_slot(const uint16_t *s)
{
 if(s[0]!='g'||s[1]!='a'||s[2]!='m'||s[3]!='e'||s[4]!='#'||
    s[5]<'0'||s[5]>'9'||s[6]<'0'||s[6]>'9'||s[7]!=' ')return 0;
 unsigned n=10*(s[5]-'0')+s[6]-'0';
 return n<=SSX3_MANUAL_SLOTS?n:0;
}
const uint16_t *ssx3_save_profile_label(const uint16_t *s)
{
 if(numbered_slot(s))return s+8;
 if(s[0]=='g'&&s[1]=='a'&&s[2]=='m'&&s[3]=='e'&&s[4]==' ')return s+5;
 return s;
}
static int writable_slot(const struct ssx3_native_save_manager *m,unsigned slot)
{return slot<(local_profiles(m)?m->manual_slots:SSX3_SAVE_ROWS);}

static int save_error(struct ssx3_native_save_manager *m,int error)
{if(error&&!m->native_error)m->native_error=error;return error;}
static int manager_busy(const struct ssx3_native_save_manager *m)
{return m->creation_active||m->deletion_pending||ssx3_native_save_device_busy(m->device);}
static void tick_timer(struct ssx3_native_save_manager *m)
{
 uint32_t value;memcpy(&value,&m->timer,sizeof value);--value;memcpy(&m->timer,&value,sizeof value);
}
static void retain_io_error(struct ssx3_native_save_manager *m,const struct ssx3_native_save_result *result)
{
 if(result->native_error||result->short_io){
  m->device_status[m->applied_device]=2;
  memset(m->entries,0,sizeof m->entries);m->entry_count=0;
 }
}
int ssx3_native_save_manager_set_mode(struct ssx3_native_save_manager *m,unsigned mode)
{
 if(!m||!m->context)return EINVAL;
 m->mode=mode;
 if(mode==1){m->fade=1.0f;m->fade_step=0.01667f;m->timer=60;}
 return 0;
}
int ssx3_native_save_manager_select_device(struct ssx3_native_save_manager *m,unsigned slot)
{if(!m||!m->context||slot>=9)return EINVAL;m->selected_device=slot;return 0;}
int ssx3_native_save_manager_apply_device(struct ssx3_native_save_manager *m)
{
 if(!m||!m->context)return EINVAL;
 if(!m->device)return ENODEV;
 if(m->selected_device!=m->previous_device){
  m->previous_device=m->selected_device;m->device_error_flags=0;m->status_byte=0;
 }
 m->applied_device=m->selected_device;
 if(ssx3_native_save_device_mounted(m->device,m->applied_device)){
  return ssx3_native_save_manager_refresh_capacity(m,m->applied_device);
 }
 m->device_status[m->applied_device]=1;
 return 0;
}
int ssx3_native_save_manager_refresh_capacity(struct ssx3_native_save_manager *m,unsigned slot)
{
 if(!m||!m->context||slot>=9)return EINVAL;
 if(!ssx3_native_save_device_mounted(m->device,slot))return ENODEV;
 uint64_t unit=0,available=0;
 int error=ssx3_native_save_device_capacity(m->device,&unit,&available);
 if(error){
  if(error==EINVAL||error==EBUSY||error==ENODEV)return save_error(m,error);
  m->capacity_error[slot]=error;m->free_blocks[slot]=0;m->capacity_known[slot]=1;
  m->device_status[slot]=3;return 0;
 }
 m->capacity_error[slot]=0;m->device_status[slot]=0;
 m->free_blocks[slot]=ssx3_native_save_available_blocks(unit,available);m->capacity_known[slot]=1;
 return 0;
}
int ssx3_native_save_manager_free_blocks(const struct ssx3_native_save_manager *m,unsigned slot,uint64_t *blocks)
{
 if(!m||!m->context||slot>=9||!blocks)return EINVAL;
 if(!m->capacity_known[slot])return ENODATA;
 *blocks=m->free_blocks[slot];return 0;
}
int ssx3_native_save_manager_has_device_error(const struct ssx3_native_save_manager *m)
{return m&&(m->device_error_flags&UINT32_C(0xfffffe1b))!=0;}
int ssx3_native_save_manager_refresh_status(struct ssx3_native_save_manager *m)
{
 if(!m||!m->context)return EINVAL;
 if(!m->device)return ENODEV;
 if(m->applied_device!=m->selected_device)return 0;
 unsigned flags=0;int mounted=ssx3_native_save_device_mounted(m->device,m->applied_device);
 if(mounted&&!m->capacity_known[m->applied_device])return ENODATA;
 uint64_t available=mounted?m->free_blocks[m->applied_device]:0;
 if(!m->entry_count&&available<(uint64_t)ssx3_native_save_new_blocks(m->device,m->payload_size))flags|=4;
 if(!mounted)flags|=8;
 if(m->device_status[m->applied_device]==7)flags|=16;
 if(flags!=m->device_error_flags){m->device_error_flags=flags;m->status_byte=1;}
 return 0;
}
int ssx3_native_save_manager_construct(struct ssx3_native_save_manager *m,
 struct ssx3_native_first_state_process *process,struct ssx3_native_save_device *device,
 struct ssx3_save_context_base *context)
{
 if(!m||!process||!context)return EINVAL;
 if(m->context||m->creation_active||m->io_owned)return EBUSY;
 memset(m,0,sizeof *m);m->process=process;m->device=device;m->context=context;
 m->kind=SSX3_SAVE_MANAGER_SETTINGS;m->mode=1;m->fade=1.0f;m->fade_step=0.01667f;
 m->previous_device=UINT_MAX;m->selected_entry=-1;m->sweep_timer=5;m->device_filter_mask=ssx3_native_save_device_local(m->device)?0:0x000f000f;
 int error=0;if(!ssx3_autoload_context_attach_manager(context,m,&error)){
  memset(m,0,sizeof *m);return error?error:EIO;
 }
 return 0;
}
int ssx3_native_save_manager_install_context_callbacks(struct ssx3_native_save_manager *m)
{if(!m||!m->context)return EINVAL;m->callbacks_installed=1;return 0;}
int ssx3_native_save_manager_rebind(struct ssx3_native_save_manager *m,struct ssx3_save_context_base *context)
{
 if(!m||!m->process||!context)return EINVAL;
 if(m->native_error)return m->native_error;
 if(m->context||m->cancel_requested||m->retiring||m->io_owned||m->creation_active||m->deletion_pending||manager_busy(m))return EBUSY;
 m->context=context;int error=0;
 if(!ssx3_autoload_context_attach_manager(context,m,&error)){m->context=NULL;return error?error:EIO;}
 return 0;
}
int ssx3_native_save_manager_detach(struct ssx3_native_save_manager *m)
{
 if(!m||!m->context)return EINVAL;
 if(m->dispatch_depth||m->io_owned||m->creation_active||m->deletion_pending||manager_busy(m))return EBUSY;
 int error=0;if(!ssx3_autoload_context_detach_manager(m->context,m,&error))return error?error:EIO;
 m->context=NULL;return 0;
}
static int wide_copy(uint16_t *out,size_t cap,const uint16_t *in)
{
 size_t i=0;if(!in||!cap)return EINVAL;
 while(in[i]){if(i+1>=cap)return ENAMETOOLONG;out[i]=in[i];++i;}out[i]=0;return 0;
}
static const uint16_t local_replay[]={'R','e','p','l','a','y',' ',0};
static const uint16_t local_settings[]={'S','e','t','t','i','n','g','s',0};
static int refresh_name(struct ssx3_native_save_manager *m,enum ssx3_save_manager_kind kind)
{
 int error=0;
 if(kind==SSX3_SAVE_MANAGER_PROFILE){
  const char *name=NULL;if(!ssx3_game_services_profile_name(m->process->services,m->process->locale,0,&name,&error))return save_error(m,error?error:EIO);
  static const char prefix[]="game ";size_t i=0;
  for(;prefix[i];++i)m->name[i]=(unsigned char)prefix[i];
  while(*name){if(i+1>=sizeof m->name/sizeof *m->name)return save_error(m,ENAMETOOLONG);m->name[i++]=(unsigned char)*name++;}
  m->name[i]=0;
 }else{
  const uint16_t *name=NULL;const char *key=kind==SSX3_SAVE_MANAGER_REPLAY?"kT_MEMReplayFileName":"kT_OVGameOptions";
  if(ssx3_native_save_device_local(m->device))name=kind==SSX3_SAVE_MANAGER_REPLAY?local_replay:local_settings;
  else if(!ssx3_ui_locale_lookup(m->process->locale,ssx3_ui_name_id(key),&name,&error))return save_error(m,error?error:EIO);
  error=wide_copy(m->name,sizeof m->name/sizeof *m->name,name);if(error)return save_error(m,error);
 }
 return 0;
}
static int set_kind(struct ssx3_native_save_manager *m,enum ssx3_save_manager_kind kind,int saving,int32_t slot)
{
 if(!m||!m->context||(unsigned)kind>SSX3_SAVE_MANAGER_SETTINGS)return EINVAL;
 int switch_error=ssx3_native_save_device_set_replays(m->device,kind==SSX3_SAVE_MANAGER_REPLAY);
 if(switch_error)return switch_error;
 m->kind=(unsigned)kind;ssx3_native_save_manager_set_mode(m,1);
 m->creation_name[0]=0;m->write_shortfall=0;
 m->operation_active=(unsigned)saving;m->selected_entry=saving?slot:-1;
 m->payload_size=kind==SSX3_SAVE_MANAGER_REPLAY?SSX3_REPLAY_LEGACY_BYTES:kind==SSX3_SAVE_MANAGER_PROFILE?0x9b61:0xa4c;
 return refresh_name(m,kind);
}
int ssx3_native_save_manager_set_kind(struct ssx3_native_save_manager *m,enum ssx3_save_manager_kind kind)
{return set_kind(m,kind,0,-1);}
int ssx3_native_save_manager_set_save_kind(struct ssx3_native_save_manager *m,enum ssx3_save_manager_kind kind,int32_t slot)
{return set_kind(m,kind,1,slot);}
/*93040 supplies the actual name before DDF40 compares occupied entries.
 * This is separate from DC9E0's authored profile-zero generated filename. */
int ssx3_native_save_manager_set_input_name(struct ssx3_native_save_manager *m,const char *name)
{
 if(!m||!m->context||!name)return EINVAL;
 size_t count=strlen(name);if(count>=sizeof m->input_name/sizeof *m->input_name)return ENAMETOOLONG;
 for(size_t i=0;i<count;i++){int8_t byte;memcpy(&byte,name+i,1);m->input_name[i]=(uint16_t)(int16_t)byte;}
 m->input_name[count]=0;return 0;
}
static int input_name_matches(const struct ssx3_native_save_manager *m,const uint16_t *name)
{
 /* The device +34 returns the displayed profile name, omitting the
  * physical save-name prefix (the same conversion used by the list). */
 name=ssx3_save_profile_label(name);
 size_t i=0;while(m->input_name[i]&&m->input_name[i]==name[i])++i;
 return m->input_name[i]==name[i];
}
int ssx3_native_save_manager_refresh_write_name(struct ssx3_native_save_manager *m)
{
 if(!m||!m->context||m->kind>SSX3_SAVE_MANAGER_SETTINGS)return EINVAL;
 return refresh_name(m,(enum ssx3_save_manager_kind)m->kind);
}
int ssx3_native_save_manager_set_total_size(struct ssx3_native_save_manager *m,uint32_t bytes)
{
 if(!m||!m->context)return EINVAL;
 m->payload_size=bytes;m->total_size=bytes;return 0;
}
struct scan_call {struct ssx3_native_save_manager *manager;const uint16_t *filter;int replay_order;};
static uint64_t payload_length(const struct ssx3_native_save_entry_files *files)
{
 unsigned suffix=files->modern?SSX3_SAVE_TRAILER_BYTES:20;
 return files->data_size>=suffix?files->data_size-suffix:0;
}
static int complete_entry(const struct ssx3_native_save_entry_files *files,int local)
{
 if(files->modern)return files->data_present&&files->data_regular&&files->data_size>=SSX3_SAVE_TRAILER_BYTES;
 return files->metadata_present&&files->metadata_regular&&
  (local||(files->image_present&&files->image_regular&&files->image_size<=0x1000))&&
  files->data_present&&files->data_regular&&files->data_size>=20;
}
static int scan_entry(void *opaque,const uint16_t *name,const char *directory,const struct ssx3_native_save_entry_files *files)
{
 struct scan_call *call=opaque;struct ssx3_native_save_manager *m=call->manager;
 size_t a=0;
 while(ssx3_autosave_name[a]&&name[a]==ssx3_autosave_name[a])++a;
 int automatic=local_profiles(m)&&!name[a]&&!ssx3_autosave_name[a];
 size_t i=0;while(!automatic&&call->filter[i]&&(call->replay_order||(call->filter[i]!=' '&&call->filter[i]!=','))){
  if(name[i]!=call->filter[i])return 0;
  ++i;
 }
 size_t slot=m->entry_count;
 if(local_profiles(m)){
  if(automatic){
   if(!files->data_present)return 0;
   slot=SSX3_AUTOSAVE_SLOT;
  }
  else {
   if(i!=4||(name[4]!=' '&&!numbered_slot(name)))return 0;
   for(slot=0;slot<SSX3_MANUAL_SLOTS&&m->entries[slot].present;++slot){}
   if(slot==SSX3_MANUAL_SLOTS)return 0;
  }
 }
 if(call->replay_order){
  if(name[i]<'1'||name[i]>'4'||name[i+1])return 0;
  slot=(size_t)(name[i]-'1');
  if(m->entries[slot].present){m->entries[slot].valid=0;return 0;}
 }
 if(slot>=ssx3_save_manager_limit(m))return EOVERFLOW;
 struct ssx3_save_manager_entry *entry=&m->entries[slot];
 int error=wide_copy(entry->name,sizeof entry->name/sizeof *entry->name,name);if(error)return error;
 size_t n=strlen(directory);if(n>=sizeof entry->directory)return ENAMETOOLONG;
 memcpy(entry->directory,directory,n+1);entry->files=*files;entry->present=1;
 entry->valid=complete_entry(files,ssx3_native_save_device_local(m->device))&&
  (m->kind==SSX3_SAVE_MANAGER_REPLAY?ssx3_replay_payload_valid(payload_length(files)):payload_length(files)==m->payload_size);
 ++m->entry_count;return 0;
}
int ssx3_native_save_manager_scan_filter(struct ssx3_native_save_manager *m,const uint16_t *filter)
{
 if(!m||!m->context||!filter)return EINVAL;
 if(manager_busy(m))return EBUSY;
 if(!m->device)return ENODEV;
 m->entry_count=0;memset(m->entries,0,sizeof m->entries);
 if(!ssx3_native_save_device_mounted(m->device,m->applied_device))return 0;
 const uint16_t *replay=NULL;int lookup_error=0;
 if(ssx3_native_save_device_local(m->device))replay=local_replay;
 else if(!ssx3_ui_locale_lookup(m->process->locale,ssx3_ui_name_id("kT_MEMReplayFileName"),&replay,&lookup_error))
  return lookup_error?lookup_error:EIO;
 size_t i=0;while(filter[i]&&filter[i]==replay[i])++i;
 struct scan_call call={m,filter,filter[i]==replay[i]};
 int error=ssx3_native_save_device_enumerate_inspected(m->device,scan_entry,&call);
 unsigned limit=ssx3_save_manager_limit(m);
 m->entry_count=0;
 for(unsigned i=0;i<limit;i++)if(m->entries[i].present)++m->entry_count;
 m->manual_slots=SSX3_SAVE_ROWS;
 if(!call.replay_order){
  struct ssx3_save_manager_entry remaining[SSX3_MANUAL_SLOTS];
  unsigned count=local_profiles(m)?SSX3_MANUAL_SLOTS:SSX3_SAVE_ROWS;
  memcpy(remaining,m->entries,count*sizeof *remaining);
  memset(m->entries,0,count*sizeof *remaining);
  if(local_profiles(m)){
   const struct ssx3_host_install *host=ssx3_host_install_current();
   m->manual_slots=host&&host->manual_slots?host->manual_slots:SSX3_MANUAL_SLOTS;
   for(unsigned i=0;i<count;i++){
    unsigned n=numbered_slot(remaining[i].name);
    if(n&&!m->entries[n-1].present){m->entries[n-1]=remaining[i];remaining[i].present=0;}
   }
  }
  for(unsigned out=0;out<count;out++){
   if(!m->entries[out].present){
    int newest=-1;
    for(unsigned i=0;i<count;i++)if(remaining[i].present&&
      (newest<0||remaining[i].files.last_write_time>remaining[newest].files.last_write_time))newest=(int)i;
    if(newest<0)continue;
    m->entries[out]=remaining[newest];remaining[newest].present=0;
   }
   if(m->context->profile_loading&&out>=m->manual_slots)m->manual_slots=out+1;
  }
 }
 if(m->capacity_known[m->applied_device]){
  uint64_t remaining=m->free_blocks[m->applied_device];
  uint64_t required=ssx3_native_save_new_blocks(m->device,m->payload_size);
  for(size_t j=0;j<m->manual_slots;++j){
   m->entries[j].no_capacity=0;
   if(!m->entries[j].name[0]){
    if(required>remaining)m->entries[j].no_capacity=1;
    else if(!local_profiles(m))remaining-=required;
   }
  }
 }
 return error;
}
static int scan(struct ssx3_native_save_manager *m)
{return ssx3_native_save_manager_scan_filter(m,m->name);}
int ssx3_native_save_manager_format_creation_name(struct ssx3_native_save_manager *m,uint16_t *out,size_t capacity)
{
 if(!m||!m->context||!out||!capacity)return EINVAL;
 uint16_t saved[260];memcpy(saved,m->name,sizeof saved);
 int error=refresh_name(m,(enum ssx3_save_manager_kind)m->kind);
 if(!error)error=wide_copy(out,capacity,m->name);
 memcpy(m->name,saved,sizeof saved);
 if(error)return error;
 if(local_profiles(m)){
  if(!writable_slot(m,m->selected))return ERANGE;
  size_t n=0;while(out[n])++n;
  if(n<5||n+4>capacity)return ENAMETOOLONG;
  const uint16_t *old=m->entries[m->selected].name;
  if(old[0]&&!numbered_slot(old)){
   size_t i=0;while(old[i]&&old[i]==out[i])++i;
   if(!old[i]&&!out[i])return 0;
  }
  memmove(out+8,out+5,(n-4)*sizeof *out);
  unsigned number=m->selected+1;
  out[4]='#';out[5]='0'+number/10;out[6]='0'+number%10;out[7]=' ';
 }
 if(m->kind==SSX3_SAVE_MANAGER_REPLAY){
  size_t n=0;while(out[n])++n;
  if(m->selected>=4)return ERANGE;
  if(n+1>=capacity)return EOVERFLOW;
  out[n++]=(uint16_t)('1'+m->selected);out[n]=0;
 }
 return 0;
}
static int prepare_creation_name(struct ssx3_native_save_manager *m)
{
 int e=ssx3_native_save_manager_format_creation_name(m,m->creation_name,sizeof m->creation_name/sizeof *m->creation_name);
 if(!e){
  size_t n=0;while(m->creation_name[n])++n;
  if(!n)e=EINVAL;
  else if(n>=sizeof m->entries[0].name/sizeof *m->entries[0].name)e=ENAMETOOLONG;
 }
 if(e)m->creation_name[0]=0;
 return e;
}
int ssx3_native_save_manager_submit_payload(struct ssx3_native_save_manager *m,void *payload,size_t bytes)
{
 if(!m||!m->context||m->context->manager!=m||!m->creation_name[0]||!payload||!bytes||bytes!=m->payload_size)return EINVAL;
 if(m->retiring||m->io_owned||manager_busy(m))return EBUSY;
 if(m->cancel_requested)return ECANCELED;
 int e=ssx3_native_save_device_begin_data(m->device,m->creation_name,SSX3_SAVE_STORE_DATA,
  m->context->signature,payload,bytes,NULL,NULL);
 if(!e)m->creation_name[0]=0;
 return e;
}
int ssx3_native_save_manager_latest_entry(const struct ssx3_native_save_manager *m)
{
 if(!m||!m->context)return -1;
 int latest=-1;
 for(size_t i=0;i<ssx3_save_manager_limit(m);i++)
  if((!local_profiles(m)||m->entries[i].valid)&&!m->entries[i].no_capacity&&m->entries[i].name[0]&&
     (latest<0||m->entries[i].files.last_write_time>m->entries[latest].files.last_write_time))latest=(int)i;
 return latest;
}

static int begin_io(struct ssx3_native_save_manager *m,unsigned slot,unsigned profile,int write)
{
 if(!m||!m->context||(m->kind==SSX3_SAVE_MANAGER_PROFILE&&profile>=3)||slot>=ssx3_save_manager_limit(m)||(!write&&!m->entries[slot].name[0]))return EINVAL;
 if(m->retiring)return EBUSY;
 if(m->cancel_requested)return ECANCELED;
 if(m->io_owned||manager_busy(m))return EBUSY;
 if(write&&!writable_slot(m,slot))return EINVAL;
 if(write&&!m->transaction_active)return ENOTSUP;
 if(!write&&m->kind==SSX3_SAVE_MANAGER_REPLAY&&m->callbacks_installed){
  uint64_t bytes=payload_length(&m->entries[slot].files);
  if(!ssx3_replay_payload_valid(bytes))return EILSEQ;
  m->payload_size=m->total_size=(uint32_t)bytes;
 }
 m->selected=slot;m->profile=profile;m->io_write=(unsigned)write;m->io_cancelled=m->write_final_done=0;
 m->timer=ssx3_native_save_device_local(m->device)?0:write?0xb4:0x78;
 int error=0;
 if(!m->callbacks_installed){m->event=write?0x11:0x20;return 0;}
 int okay=write?ssx3_autoload_context_begin_write(m->context,m->kind,profile,&error):
  ssx3_autoload_context_begin_read(m->context,m->kind,m->read_name,profile,&error);
 /* Admission can publish an operation before a subsequent error. */
 m->io_owned=ssx3_native_save_device_busy(m->device)!=0;
 if(write&&m->io_owned)m->submitted_bytes=m->payload_size;
 if(!okay)return save_error(m,error?error:EIO);
 if(!m->io_owned)return save_error(m,EIO);
 m->event=write?0x11:0x20;return 0;
}
int ssx3_native_save_manager_read(struct ssx3_native_save_manager *m,unsigned slot,unsigned profile)
{
 if(!m||!m->context||slot>=ssx3_save_manager_limit(m)||!m->entries[slot].name[0]||
    (m->kind==SSX3_SAVE_MANAGER_PROFILE&&profile>=3))return EINVAL;
 m->selected=slot;m->profile=profile;
 return ssx3_native_save_manager_dispatch(m,0x1f);
}
int ssx3_native_save_manager_write(struct ssx3_native_save_manager *m,unsigned slot,unsigned profile)
{return begin_io(m,slot,profile,1);}
static void manager_retire_child(struct ssx3_native_save_manager *m,int operation,int cleanup)
{
 if(operation&&!m->retirement.operation_error)m->retirement.operation_error=operation;
 if(operation&&!m->native_error)m->native_error=operation;
 if(cleanup&&!m->retirement.cleanup_error)m->retirement.cleanup_error=cleanup;
}
static int manager_retire_wait(struct ssx3_native_save_manager *m,struct ssx3_native_save_retirement *out,int error,int cleanup)
{
 if(cleanup&&error!=EBUSY&&error!=EAGAIN&&error&&!m->retirement.cleanup_error)m->retirement.cleanup_error=error;
 *out=m->retirement;return error?error:EBUSY;
}
static int finish_conversion(struct ssx3_native_save_manager *m,int cancel)
{
 struct ssx3_native_save_result result={0};
 struct ssx3_native_save_retirement child={0};
 if(cancel){
  int accepted=0,e=ssx3_native_save_device_cancel(m->device,&accepted);
  if(e)return e;
 }else{
  int done=0,e=ssx3_native_save_device_poll(m->device,&done,&result);
  if(e||!done)return e;
 }
 int error=ssx3_native_save_device_retire_continue(m->device,&result,&child);
 if(!child.completed)return error?error:EBUSY;
 m->conversion_active=0;
 if(!cancel&&(result.native_error||result.short_io||!result.published||!result.signature_valid))
  fprintf(stderr,"Previous save retained. Conversion failed (error %d)\n",result.native_error?result.native_error:EIO);
 return child.cleanup_error;
}
int ssx3_native_save_manager_cancel_continue(struct ssx3_native_save_manager *m,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};if(!m||!m->context)return EINVAL;
 manager_retire_child(m,m->native_error,0);m->cancel_requested=1;m->deletion_pending=0;
 if(m->conversion_active){
  int e=finish_conversion(m,1);
  if(e)return manager_retire_wait(m,out,e,1);
 }
 if(m->creation_active){struct ssx3_native_save_creation_retirement child={0};int e=ssx3_native_save_creation_cancel_continue(&m->creation,&child);
  manager_retire_child(m,child.operation_error,child.cleanup_error);
  if(!child.completed)return manager_retire_wait(m,out,e,0);
 }
 if(m->io_owned){struct ssx3_native_save_retirement child={0};int e=0;
  if(!ssx3_native_save_device_busy(m->device)){
   struct ssx3_native_save_result result={0};e=ssx3_autoload_context_abandon_io_continue(m->context,&result,&child);
   manager_retire_child(m,child.operation_error,child.cleanup_error);
   if(!child.completed)return manager_retire_wait(m,out,e,0);
   m->io_result=result;m->io_owned=0;
   if(result.native_error&&!m->native_error)m->native_error=result.native_error;
   if(result.progress_error&&!m->native_error)m->native_error=result.progress_error;
  }else {int accepted=0;e=ssx3_autoload_context_cancel_io_continue(m->context,&accepted,&child);
   manager_retire_child(m,child.operation_error,child.cleanup_error);
   if(accepted)m->io_cancelled=1;if(!child.completed)return manager_retire_wait(m,out,e,0);
  }
 }
 *out=m->retirement;out->completed=1;return out->cleanup_error;
}
int ssx3_native_save_manager_cancel(struct ssx3_native_save_manager *m)
{
 struct ssx3_native_save_retirement out={0};int e=ssx3_native_save_manager_cancel_continue(m,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}
int ssx3_native_save_manager_retire_replay_write_continue(struct ssx3_native_save_manager *m,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};if(!m||!m->context)return EINVAL;
 struct ssx3_save_context_base *c=m->context;
 if(c->manager!=m||m->kind!=SSX3_SAVE_MANAGER_REPLAY||!m->io_owned||!m->io_write||!c->io_active||!c->io_write||c->io_kind!=SSX3_SAVE_MANAGER_REPLAY)return EINVAL;
 if(m->dispatch_depth||m->creation_active||m->deletion_pending)return EBUSY;
 manager_retire_child(m,m->native_error,0);struct ssx3_native_save_result result={0};struct ssx3_native_save_retirement child={0};
 int e=ssx3_autoload_context_abandon_io_continue(c,&result,&child);manager_retire_child(m,child.operation_error,child.cleanup_error);
 if(!child.completed)return manager_retire_wait(m,out,e,0);
 if(result.short_io&&!m->retirement.operation_error)manager_retire_child(m,EIO,0);
 m->io_result=result;m->io_owned=0;m->io_cancelled=result.consumer_cancelled;m->write_final_done=1;
 m->operation_active=m->dialog_operation=m->third_operation=0;m->transaction_active=0;m->selected_entry=-1;m->timer=0;m->mode=0;m->event=1;
 *out=m->retirement;out->completed=1;return out->cleanup_error;
}
int ssx3_native_save_manager_retire_context_continue(struct ssx3_native_save_manager *m,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};if(!m)return EINVAL;
 manager_retire_child(m,m->native_error,0);
 if(!m->context){*out=m->retirement;out->completed=1;return out->cleanup_error;}
 if(m->dispatch_depth)return manager_retire_wait(m,out,EBUSY,0);
 m->retiring=1;m->deletion_pending=0;
 if(m->conversion_active){
  int e=finish_conversion(m,1);
  if(e)return manager_retire_wait(m,out,e,1);
 }
 if(m->creation_active){struct ssx3_native_save_creation_retirement child={0};int e=ssx3_native_save_creation_retire_continue(&m->creation,&child);
  manager_retire_child(m,child.operation_error,child.cleanup_error);
  if(!child.completed)return manager_retire_wait(m,out,e,0);m->creation_active=0;
 }
 if(m->io_owned){struct ssx3_native_save_retirement child={0};struct ssx3_native_save_result result={0};
  int e=ssx3_autoload_context_abandon_io_continue(m->context,&result,&child);
  manager_retire_child(m,child.operation_error,child.cleanup_error);
  if(!child.completed)return manager_retire_wait(m,out,e,0);m->io_result=result;m->io_owned=0;
 }
 int error=0;if(!ssx3_autoload_context_detach_manager(m->context,m,&error))return manager_retire_wait(m,out,error?error:EIO,1);
 m->context=NULL;*out=m->retirement;out->completed=1;return out->cleanup_error;
}
int ssx3_native_save_manager_retire_context(struct ssx3_native_save_manager *m)
{
 struct ssx3_native_save_retirement out={0};int e=ssx3_native_save_manager_retire_context_continue(m,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}
int ssx3_native_save_manager_close_continue(struct ssx3_native_save_manager *m,struct ssx3_native_save_retirement *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_native_save_retirement){0};if(!m)return EINVAL;
 int e=ssx3_native_save_manager_retire_context_continue(m,out);if(!out->completed)return e?e:EBUSY;
 if(m->context||m->creation_active||m->io_owned||m->dispatch_depth){out->completed=0;return e?e:EBUSY;}
 memset(m,0,sizeof *m);return out->cleanup_error;
}
int ssx3_native_save_manager_close(struct ssx3_native_save_manager *m)
{
 struct ssx3_native_save_retirement out={0};int e=ssx3_native_save_manager_close_continue(m,&out);
 return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):e;
}

static int reset_runtime(struct ssx3_native_save_manager *m)
{
 if(manager_busy(m))return ENOTSUP;
 m->transaction_active=0;m->creation_name[0]=0;m->write_shortfall=0;
 m->operation_active=m->dialog_operation=m->third_operation=0;
 m->sweep_slot=-1;m->sweep_ready=1;
 m->applied_device=m->selected_device;m->device_filter_mask=ssx3_native_save_device_local(m->device)?0:0x000f000f;
 int error=0;
 if(!m->device)return ENODEV;
 if(ssx3_native_save_device_mounted(m->device,m->applied_device)){
  error=ssx3_native_save_manager_refresh_capacity(m,m->applied_device);
 }else m->device_status[m->applied_device]=1;
 if(!error)error=ssx3_native_save_manager_refresh_status(m);
 if(error)return error;
 m->event=0;return ssx3_native_save_manager_set_mode(m,1);
}
int ssx3_native_save_manager_reset(struct ssx3_native_save_manager *m)
{
 if(!m||!m->context)return EINVAL;
 if(m->retiring)return EBUSY;
 if(m->cancel_requested)return ECANCELED;
 return reset_runtime(m);
}
int ssx3_native_save_manager_start(struct ssx3_native_save_manager *m)
{
 if(!m||!m->context)return EINVAL;
 if(m->retiring)return EBUSY;
 if(m->cancel_requested)return ECANCELED;
 if(manager_busy(m))return EBUSY;
 if(!m->start_phase){
  m->write_finished=0;m->applied_device=0;m->sweep_slot=-1;m->sweep_ready=1;
  m->started=1;m->selected=0;m->selected_entry=-1;m->device_filter_mask=ssx3_native_save_device_local(m->device)?0:0x000f000f;
  m->previous_device=UINT_MAX;m->selected_device=0;m->start_phase=1;
 }
 int error=ssx3_native_save_manager_apply_device(m);if(error)return error;
 m->event=0;m->device_active=1;m->start_phase=0;return 0;
}

/* DEB01 consumes the real removable-slot change mask in source order.
 * This native provider has only the configured directory in slot zero. */
static int sweep_removable(struct ssx3_native_save_manager *m)
{
 static const uint32_t masks[8]={1u,1u<<16,2u,2u<<16,4u,4u<<16,8u,8u<<16};
 if(m->event!=7&&m->event!=0x1d&&m->event!=0x17&&m->event!=0x18&&m->event!=9&&m->event!=0x0a)return 0;
 uint32_t bits;memcpy(&bits,&m->sweep_timer,sizeof bits);--bits;memcpy(&m->sweep_timer,&bits,sizeof bits);
 if(m->device_active||m->sweep_timer>0||manager_busy(m))return 0;
 if(!m->sweep_ready)return ENOTSUP;
 for(int slot=1;slot<=8;++slot){
  if(!(m->device_filter_mask&masks[slot-1]))continue;
  if(m->sweep_slot>=slot&&m->sweep_slot!=8)continue;
  m->sweep_slot=slot;m->applied_device=(unsigned)slot;
  m->device_status[slot]=1;m->device_filter_mask&=~masks[slot-1];m->device_active=1;
  if(m->selected_device!=(unsigned)slot){
   m->applied_device=m->selected_device;
   if(ssx3_native_save_device_mounted(m->device,m->applied_device))
    return ssx3_native_save_manager_refresh_capacity(m,m->applied_device);
  }
  break;
 }
 return 0;
}
static int update_mode_one(struct ssx3_native_save_manager *m)
{
 static const uint32_t masks[8]={1u,1u<<16,2u,2u<<16,4u,4u<<16,8u,8u<<16};
 if(!m->started&&!m->navigation_busy){if(m->timer>0)--m->timer;return 0;}
 int busy=manager_busy(m),due=0;
 if(!busy){
  if(m->device_active){m->device_active=0;m->sweep_timer=5;}
  if(ssx3_autoload_context_flag_46c(m->context)){
   int error=ssx3_native_save_manager_dispatch(m,3);if(error)return error;
   return ssx3_native_save_manager_set_mode(m,0);
  }
  if(m->applied_device==m->selected_device&&m->device_status[m->selected_device]!=1)
   m->device_page_ready[m->selected_device]=1;
  if(m->selected_device!=0&&m->device_status[m->selected_device]==1&&
     !m->operation_active&&!m->dialog_operation&&
     !(m->callbacks_installed&&ssx3_autoload_context_flag_491(m->context))&&!(m->callbacks_installed&&ssx3_autoload_context_flag_497(m->context))&&
     !(m->callbacks_installed&&ssx3_autoload_context_flag_492(m->context))&&!(m->callbacks_installed&&ssx3_autoload_context_flag_494(m->context))&&
     ssx3_native_save_device_mounted(m->device,0)){
   m->selected_device=0;int error=ssx3_native_save_manager_apply_device(m);if(error)return error;
   m->navigation_busy=0;
  }
  if(m->process->save_menu_accept_pending){
   m->process->save_menu_accept_pending=0;
   int error=ssx3_native_save_manager_dispatch(m,2);if(error)return error;
   return ssx3_native_save_manager_set_mode(m,0);
  }
  if(m->process->save_menu_cancel_pending){
   m->process->save_menu_cancel_pending=0;
   return ssx3_native_save_manager_dispatch(m,1);
  }
  uint32_t bits;memcpy(&bits,&m->sweep_timer,sizeof bits);--bits;memcpy(&m->sweep_timer,&bits,sizeof bits);
  due=m->sweep_timer<=0;
 }
 if(m->timer>0){
  --m->timer;
  if((m->callbacks_installed&&ssx3_autoload_context_take_493(m->context)))m->process->save_menu_cancel_pending=1;
 }else if(ssx3_autoload_context_flag_46c(m->context)&&m->device_page_ready[m->selected_device]&&
          m->device_status[m->selected_device]!=1&&m->device_status[m->selected_device]!=7&&
          m->capacity_known[m->selected_device]&&!m->capacity_error[m->selected_device]){
  m->process->save_menu_accept_pending=1;
 }else if((m->callbacks_installed&&ssx3_autoload_context_take_493(m->context))){
  m->process->save_menu_cancel_pending=1;
 }else if((m->callbacks_installed&&ssx3_autoload_context_take_498(m->context))||(m->callbacks_installed&&ssx3_autoload_context_take_499(m->context))){
  /* Slots 1..8 are genuinely unmounted. Navigation can only return to the
   * configured slot zero; the context one-shot was consumed above. */
  if(m->selected_device!=0&&ssx3_native_save_device_mounted(m->device,0)){
   m->selected_device=0;int error=ssx3_native_save_manager_apply_device(m);if(error)return error;
  }
  m->navigation_busy=0;
 }
 if(!busy){
  if(!m->navigation_busy&&m->device_status[m->selected_device]!=1)m->navigation_busy=1;
  else if(m->navigation_busy)m->navigation_busy=0;
 }
 if(due&&!m->navigation_busy&&!busy){
  for(unsigned slot=1;slot<=8;++slot){
   if(!(m->device_filter_mask&masks[slot-1])||slot==m->applied_device)continue;
   m->applied_device=slot;m->device_status[slot]=1;m->device_active=1;
   m->device_filter_mask&=~masks[slot-1];
   if(m->selected_device!=slot){
    m->applied_device=m->selected_device;
    if(ssx3_native_save_device_mounted(m->device,m->applied_device))
     return ssx3_native_save_manager_refresh_capacity(m,m->applied_device);
   }
   break;
  }
 }
 return 0;
}

int ssx3_native_save_manager_dispatch(struct ssx3_native_save_manager *m,unsigned event)
{
 if(!m||!m->context)return EINVAL;
 if(m->retiring)return EBUSY;
 if(m->cancel_requested)return ECANCELED;
 int error=0,okay=1;int publish=1;
 ++m->dispatch_depth;
 switch(event){
 /*DCE4C..DCE54: event0 bypasses the1..56 operation table and
  * DD33B publishes0. It does not reset owners or complete any I/O. */
 case 0:break;
 case 1:
  ssx3_native_save_manager_set_mode(m,1);m->selected_entry=-1;
  error=reset_runtime(m);
  if(error)okay=0;
  break;
 case 2:
  m->timer=90;m->fade=1.0f;m->fade_step=0.01667f;
  m->applied_device=m->selected_device;
  if(!m->device){error=ENODEV;okay=0;break;}
  if(ssx3_native_save_device_mounted(m->device,m->applied_device)){
   error=ssx3_native_save_manager_refresh_capacity(m,m->applied_device);if(error)okay=0;
  }else m->device_status[m->applied_device]=1;
  break;
 case 3:
  if(!manager_busy(m)&&!m->device_active){
   m->applied_device=m->selected_device;
   if(!m->device){error=ENODEV;okay=0;break;}
   if(ssx3_native_save_device_mounted(m->device,m->applied_device)){
    error=ssx3_native_save_manager_refresh_capacity(m,m->applied_device);if(error)okay=0;
   }else m->device_status[m->applied_device]=1;
   if(okay)m->device_active=1;
  }
  break;
 case 6:
  error=scan(m);okay=!error;break;
 case 0x0d:
  m->write_shortfall=0;error=prepare_creation_name(m);if(error){okay=0;break;}
  m->progress=0.0f;m->submitted_bytes=0;m->timer=0;break;
 case 0x0e:case 0x19:
  if(manager_busy(m)||!writable_slot(m,m->selected)||!m->entries[m->selected].present){error=EINVAL;okay=0;break;}
  if(event==0x0e&&m->kind==SSX3_SAVE_MANAGER_REPLAY){
   const uint16_t *old=m->entries[m->selected].name;size_t i=0;
   while(old[i]&&old[i]==m->creation_name[i])++i;
   if(!i||old[i]!=m->creation_name[i]){error=ESTALE;okay=0;break;}
  }
  if(event==0x0e&&m->applied_device==0&&ssx3_native_save_device_mounted(m->device,0)){
   error=ssx3_native_save_device_require_integrity(m->device);if(error){okay=0;break;}}
  m->dialog_operation=1;m->deletion_error=0;m->deletion_slot=m->selected;m->deletion_pending=1;
  if(event==0x19)m->timer=ssx3_native_save_device_local(m->device)?0:60;break;
 case 0x0f:{
  if(manager_busy(m)){error=EBUSY;okay=0;break;}
  if(!m->creation_name[0]){error=EINVAL;okay=0;break;}
  m->transaction_active=1;
  error=ssx3_native_save_creation_begin(&m->creation,m->process->files,m->device,m->creation_name,m->kind);
  if(error){okay=0;break;}
  m->creation_result=(struct ssx3_native_save_result){0};m->creation_active=1;int done=0;
  error=ssx3_native_save_creation_update(&m->creation,&done);
  if(!error&&!done)error=ssx3_native_save_creation_update(&m->creation,&done);
  if(error)okay=0;
  break;
 }
 case 0x11:case 0x20:
  if(!m->callbacks_installed){m->timer=ssx3_native_save_device_local(m->device)?0:event==0x11?0xb4:0x78;break;}
  --m->dispatch_depth;return begin_io(m,m->selected,m->profile,event==0x11);
 case 0x1f:
  if(m->selected>=ssx3_save_manager_limit(m)||!m->entries[m->selected].name[0]||m->entries[m->selected].no_capacity){error=EINVAL;okay=0;break;}
  error=wide_copy(m->read_name,sizeof m->read_name/sizeof *m->read_name,m->entries[m->selected].name);
  if(error){okay=0;break;}
  m->fade=1.0f;m->fade_step=0.01667f;break;
 case 7:case 0x10:case 0x12:case 0x1d:case 0x1e:case 0x21:case 0x22:case 0x26:case 0x35:case 0x36:break;
 case 0x13:m->write_finished=1;m->selected_entry=-1;break;
 case 0x1a:break;
 case 0x1b:m->dialog_operation=0;break;
 case 0x1c:
  m->dialog_operation=0;okay=!m->callbacks_installed||ssx3_autoload_context_delete_failed(m->context,&error);break;
 case 0x23:m->timer=0;break;
 case 5:
  okay=!m->callbacks_installed||ssx3_autoload_context_invalid_device(m->context,&error);break;
 case 4:
  okay=!m->callbacks_installed||ssx3_autoload_context_device_removed(m->context,&error);break;
 case 9:
  okay=!m->callbacks_installed||ssx3_autoload_context_confirm_overwrite(m->context,&error);
  if(okay){m->fade=1.0f;m->fade_step=0.01667f;}break;
 case 0x15:
  okay=!m->callbacks_installed||ssx3_autoload_context_too_big(m->context,&error);break;
 case 0x16:
  okay=!m->callbacks_installed||ssx3_autoload_context_corrupt_save(m->context,&error);break;
 case 0x18:
  m->dialog_operation=1;m->fade=1.0f;m->fade_step=0.01667f;
  okay=!m->callbacks_installed||ssx3_autoload_context_confirm_delete(m->context,&error);break;
 case 0x25:
  okay=!m->callbacks_installed||ssx3_autoload_context_corrupt(m->context,&error);break;
 case 0x37:
  okay=!m->callbacks_installed||ssx3_autoload_context_already_exists(m->context,&error);break;
 case 0x14:
  okay=!m->callbacks_installed||ssx3_autoload_context_write_failed(m->context,&error);break;
 case 0x17:
  okay=!m->callbacks_installed||m->context->derived_ops->capacity_dialog(m->context,&error);break;
 case 0x24:
  okay=!m->callbacks_installed||ssx3_autoload_context_load_failed(m->context,&error);break;
 case 0x32:
  okay=!m->callbacks_installed||m->context->derived_ops->reset_scan(m->context,&error);publish=0;break;
 case 0x31:
  m->applied_device=m->selected_device;
  if(!m->device){error=ENODEV;okay=0;break;}
  if(ssx3_native_save_device_mounted(m->device,m->applied_device)){
   error=ssx3_native_save_manager_refresh_capacity(m,m->applied_device);
  }
  else m->device_status[m->applied_device]=1;
  if(error)okay=0;else m->device_active=1;
  break;
 case 0x33:
  if(!m->device){error=ENODEV;okay=0;break;}
  if(manager_busy(m)){
   /* A retained operation whose update event would be displaced still needs
    * its real owner to retire; that join is not yet represented here. */
   if(m->io_owned){publish=0;error=ENOTSUP;okay=0;}
   else {publish=0;error=ssx3_native_save_manager_dispatch(m,0x35);okay=!error;}
  }else {error=scan(m);okay=!error;}
  break;
 case 0x34:
  okay=!m->callbacks_installed||m->context->derived_ops->scan_complete(m->context,&error);publish=0;break;
 default:
  error=ENOTSUP;okay=0;break;
 }
 if(okay&&publish)m->event=event;
 --m->dispatch_depth;
 if(!okay)return save_error(m,error?error:EIO);
 return 0;
}
int ssx3_native_save_manager_update(struct ssx3_native_save_manager *m)
{
 if(!m||!m->context)return EINVAL;
 if(m->retiring)return EBUSY;
 if(m->cancel_requested)return ECANCELED;
 if(m->conversion_active){
  int error=finish_conversion(m,0);
  if(error)return save_error(m,error);
  if(m->conversion_active)return 0;
 }
 if(m->mode==0&&m->event==1)return 0;
 if(m->deletion_pending){
  const uint16_t *old=m->entries[m->deletion_slot].name;
  size_t i=0;while(old[i]&&old[i]==m->creation_name[i])++i;
  int same=m->event==0x0e&&ssx3_native_save_device_local(m->device)&&!old[i]&&!m->creation_name[i];
  m->deletion_error=same?0:ssx3_native_save_device_delete_profile(m->device,old);
  m->deletion_pending=0;
  if(m->deletion_error){m->device_status[m->applied_device]=2;memset(m->entries,0,sizeof m->entries);m->entry_count=0;}
 }
 if(m->creation_active){
  int done=0,error=ssx3_native_save_creation_update(&m->creation,&done);
  if(error)return save_error(m,error);
  if(done){
   m->creation_result=m->creation.result;
   error=ssx3_native_save_creation_close(&m->creation);if(error)return save_error(m,error);
   m->creation_active=0;
   if(m->creation_result.native_error==EEXIST)m->device_status[m->applied_device]=6;
   else if(m->creation_result.native_error||m->creation_result.short_io||m->creation_result.progress_error)
    m->device_status[m->applied_device]=2;
   if(m->creation_result.native_error||m->creation_result.short_io||m->creation_result.progress_error){
    memset(m->entries,0,sizeof m->entries);m->entry_count=0;
   }
  }
 }
 if(m->mode==1){
  /* DD440 admits these three transitions without entering DE700's normal
   * selection, timer and removable-slot preamble. */
  if(m->event==0x31){
   if(!manager_busy(m))return ssx3_native_save_manager_dispatch(m,0x32);
   return 0;
  }
  if(m->event==0x33){
   if(!manager_busy(m))return ssx3_native_save_manager_dispatch(m,0x34);
   return 0;
  }
  if(m->event==0x36){
   if(manager_busy(m))return 0;
   return ssx3_native_save_manager_dispatch(m,0x33);
  }
  return update_mode_one(m);
 }
 if(m->mode!=0)return 0;
 if(!manager_busy(m)&&m->device_active){m->device_active=0;m->sweep_timer=5;}
 m->selected_can_load=m->selected_can_write=m->selected_occupied=m->show_selection=0;
 if((m->event==7||m->event==0x1d)&&m->selected<ssx3_save_manager_limit(m)){
  struct ssx3_save_manager_entry *entry=&m->entries[m->selected];
  unsigned status=m->device_status[m->applied_device];
  m->show_selection=1;
  m->selected_can_load=status!=1&&(!entry->present||entry->valid)&&!entry->no_capacity;
  m->selected_can_write=status!=1&&status!=4&&status!=7&&entry->name[0]&&!entry->no_capacity;
  m->selected_occupied=m->event!=0x1d&&entry->name[0];
 }
 {int error=sweep_removable(m);if(error)return save_error(m,error);}
 if(m->event==2){
  int32_t old=m->timer;tick_timer(m);
  if(old<=0)return ssx3_native_save_manager_dispatch(m,3);
  return 0;
 }
 if(m->event==3){
  if(manager_busy(m))return 0;
  unsigned previous=m->device_error_flags;
  int error=ssx3_native_save_manager_refresh_status(m);if(error)return save_error(m,error);
  if(!m->status_byte){
   if((m->device_error_flags&9u)&&m->device_status[m->applied_device]==1)
    return ssx3_native_save_manager_dispatch(m,4);
   if(m->device_error_flags&1u)return ssx3_native_save_manager_dispatch(m,5);
   if(m->device_error_flags&9u)return ENOTSUP;
   if((previous&8u)||(!m->device_error_flags&&(previous&UINT32_C(0xfffffffb)))){
    if((m->callbacks_installed&&!m->context->derived_ops->restart_scan(m->context,&error)))return save_error(m,error?error:EIO);
    return ssx3_native_save_manager_dispatch(m,0x33);
   }
  }
  if(m->operation_active)
   return ssx3_native_save_manager_dispatch(m,m->device_status[m->applied_device]!=7?6:7);
  return ssx3_native_save_manager_dispatch(m,m->device_status[m->applied_device]!=7?6:0x1d);
 }
 if(m->event==6){
  int error=ssx3_native_save_manager_refresh_status(m);if(error)return save_error(m,error);
  int32_t old=m->timer;tick_timer(m);
  if(old>0||manager_busy(m))return 0;
  if(!m->status_byte&&(m->device_error_flags&9u)){
   if(m->device_status[m->applied_device]==1)return ssx3_native_save_manager_dispatch(m,4);
   return ENOTSUP;
  }
  if(m->operation_active&&m->device_status[m->applied_device]!=7&&!m->entry_count&&
     ssx3_native_save_new_blocks(m->device,m->payload_size)>m->free_blocks[m->applied_device])
   return ssx3_native_save_manager_dispatch(m,0x15);
  if(ssx3_native_save_device_mounted(m->device,m->applied_device)){
   error=ssx3_native_save_manager_refresh_capacity(m,m->applied_device);if(error)return error;
  }
  return ssx3_native_save_manager_dispatch(m,m->operation_active?7:0x1d);
 }
 if(m->event==7){
  if(m->device_active)return 0;
  int error=ssx3_native_save_manager_refresh_status(m);if(error)return save_error(m,error);
  if(!m->status_byte){
   if((m->device_error_flags&UINT32_C(0x1b))&&m->device_status[m->applied_device]==1)
    return ssx3_native_save_manager_dispatch(m,4);
   if(m->device_error_flags&1u)return ssx3_native_save_manager_dispatch(m,5);
   if(m->device_error_flags&UINT32_C(0x1b))return ENOTSUP;
   if(m->device_error_flags&4u)return ssx3_native_save_manager_dispatch(m,0x17);
  }
  if((m->callbacks_installed&&ssx3_autoload_context_take_493(m->context)))return reset_runtime(m);
  if((m->callbacks_installed&&ssx3_autoload_context_flag_491(m->context))){
   m->fade=1.0f;m->fade_step=0.01667f;
   if(m->selected>=ssx3_save_manager_limit(m))return EINVAL;
   if(!m->selected_can_load){
    struct ssx3_save_manager_entry *selected=&m->entries[m->selected];
    if(selected->present&&!selected->valid)return ssx3_native_save_manager_dispatch(m,0x16);
    if(selected->no_capacity)return ssx3_native_save_manager_dispatch(m,0x17);
    if(m->device_status[m->applied_device]==1)return ssx3_native_save_manager_dispatch(m,4);
    return 0;
   }
   if(m->device_status[m->applied_device]==7)return ssx3_native_save_manager_dispatch(m,0x0a);
   struct ssx3_save_manager_entry *entry=&m->entries[m->selected];
   if(!entry->name[0]&&ssx3_native_save_new_blocks(m->device,m->payload_size)>m->free_blocks[m->applied_device])
    return ssx3_native_save_manager_dispatch(m,0x15);
   /*DDF40/172330: exact unsigned UTF16 equality; the selected slot is
    * allowed to match. The real profile-keyboard producer owns input_name. */
   for(unsigned i=0;i<ssx3_save_manager_limit(m);i++)if(!local_profiles(m)&&i!=m->selected&&m->entries[i].name[0]&&
     input_name_matches(m,m->entries[i].name))return ssx3_native_save_manager_dispatch(m,0x37);
   if(entry->name[0])return ssx3_native_save_manager_dispatch(m,9);
   return ssx3_native_save_manager_dispatch(m,0x0d);
  }
  if((m->callbacks_installed&&ssx3_autoload_context_flag_492(m->context))&&m->selected_occupied)
   return ssx3_native_save_manager_dispatch(m,0x18);
  return 0;
 }
 if(m->event==0x1d){
  if(m->device_active)return 0;
  unsigned previous=m->device_error_flags;
  int error=ssx3_native_save_manager_refresh_status(m);if(error)return save_error(m,error);
  if(!m->status_byte&&!(m->callbacks_installed&&ssx3_autoload_context_flag_497(m->context))){
   if((m->device_error_flags&9u)&&m->device_status[m->applied_device]==1)
    return ssx3_native_save_manager_dispatch(m,4);
   if(m->device_error_flags&1u)return ssx3_native_save_manager_dispatch(m,5);
   if(m->device_error_flags&9u)return ENOTSUP;
   if((previous&8u)||(!m->device_error_flags&&(previous&UINT32_C(0xfffffffb)))){
    if((m->callbacks_installed&&!m->context->derived_ops->restart_scan(m->context,&error)))return save_error(m,error?error:EIO);
    return ssx3_native_save_manager_dispatch(m,0x33);
   }
  }
  if((m->callbacks_installed&&!m->context->derived_ops->check_capacity(m->context,&error)))return save_error(m,error?error:EIO);
  if(m->event!=0x1d)return 0;
  if((m->callbacks_installed&&ssx3_autoload_context_flag_497(m->context))){
   if(m->selected>=ssx3_save_manager_limit(m))return EINVAL;
   if(m->entries[m->selected].present&&!m->entries[m->selected].valid)
    return ssx3_native_save_manager_dispatch(m,0x24);
   if(m->selected_can_write){
    if(m->kind==SSX3_SAVE_MANAGER_SETTINGS)return ssx3_native_save_manager_dispatch(m,0x1e);
    return ssx3_native_save_manager_dispatch(m,0x1f);
   }
   if(m->device_status[m->applied_device]==1)return ssx3_native_save_manager_dispatch(m,4);
   if(m->device_status[m->applied_device]==7)return ssx3_native_save_manager_dispatch(m,0x24);
   if(!m->entries[m->selected].name[0])return ssx3_native_save_manager_dispatch(m,0x26);
   return 0;
  }
  if((m->callbacks_installed&&ssx3_autoload_context_flag_492(m->context)))return 0;
  if((m->callbacks_installed&&ssx3_autoload_context_take_493(m->context)))return reset_runtime(m);
  return 0;
 }
 if(m->event==0x33){
  if(!manager_busy(m))return ssx3_native_save_manager_dispatch(m,0x34);
  return 0;
 }
 if(m->event==0x31){
  if(!manager_busy(m))return ssx3_native_save_manager_dispatch(m,0x32);
  return 0;
 }
 if(m->event==0x35){
  if(!manager_busy(m))return ssx3_native_save_manager_dispatch(m,0x33);
  return 0;
 }
 if(m->event==0x36){
  if(manager_busy(m))return 0;
  return ssx3_native_save_manager_dispatch(m,0x33);
 }
 if(m->event==0x0f){
  if(manager_busy(m))return 0;
  if(m->creation_result.native_error==EEXIST)return ssx3_native_save_manager_dispatch(m,0x37);
  if(m->creation_result.native_error||m->creation_result.short_io||m->creation_result.progress_error){
   return ssx3_native_save_manager_dispatch(m,0x14);
  }
  if(m->creation_result.consumer_cancelled)return ECANCELED;
  return ssx3_native_save_manager_dispatch(m,0x10);
 }
 if(m->event==0x16){
  if(manager_busy(m))return 0;
  if(!m->device)return ENODEV;
  if(!m->status_byte&&m->device_status[m->applied_device]==1)return ssx3_native_save_manager_dispatch(m,4);
  if(m->callbacks_installed&&ssx3_autoload_context_take_493(m->context))return ssx3_native_save_manager_dispatch(m,1);
  if(m->callbacks_installed&&ssx3_autoload_context_take_495(m->context))return ssx3_native_save_manager_dispatch(m,2);
  if(m->callbacks_installed&&ssx3_autoload_context_flag_492(m->context))return ssx3_native_save_manager_dispatch(m,0x19);
  if(m->callbacks_installed&&ssx3_autoload_context_flag_496(m->context))return ssx3_native_save_manager_dispatch(m,0x0d);
  return 0;
 }
 if(m->event==9){
  if(manager_busy(m))return 0;
  if(!m->device)return ENODEV;
  if(m->device_status[m->applied_device]==1)return ssx3_native_save_manager_dispatch(m,4);
  if(m->device_status[m->applied_device]!=0)return ssx3_native_save_manager_dispatch(m,0x14);
  if(m->callbacks_installed&&ssx3_autoload_context_flag_496(m->context))return ssx3_native_save_manager_dispatch(m,0x0d);
  if(m->callbacks_installed&&ssx3_autoload_context_take_493(m->context)){
   return ssx3_native_save_manager_dispatch(m,1);}
  return 0;
 }
 if(m->event==0x0d){
  if(!writable_slot(m,m->selected))return EINVAL;
  if(m->callbacks_installed&&ssx3_native_save_device_mounted(m->device,m->applied_device)){
   if(manager_busy(m))return 0;
   int replay=m->kind==SSX3_SAVE_MANAGER_REPLAY,local=ssx3_native_save_device_local(m->device);
   if(replay){
    int rejection=0,e=ssx3_autoload_context_prepare_replay(m->context,m->profile,&rejection);
    if(e)return save_error(m,e);
    if(rejection)return ssx3_native_save_manager_dispatch(m,0x14);
   }
   if(local||(replay&&m->payload_size>SSX3_REPLAY_LEGACY_BYTES)){
    int e=ssx3_native_save_manager_refresh_capacity(m,m->applied_device);if(e)return e;
    if(m->capacity_error[m->applied_device])return ssx3_native_save_manager_dispatch(m,0x14);
    const struct ssx3_save_manager_entry *old=&m->entries[m->selected];
    uint64_t needed=0;
    e=ssx3_native_save_device_write_blocks(m->device,m->creation_name,(int32_t)m->payload_size,&needed);
    if(e)return ssx3_native_save_manager_dispatch(m,0x14);
    if(replay&&old->present&&old->valid&&old->name[0]){
     struct ssx3_native_save_entry_files actual={0};
     e=ssx3_native_save_device_inspect(m->device,old->directory,&actual);
     if(e||!complete_entry(&actual,local)||
        actual.modern!=old->files.modern||actual.data_size!=old->files.data_size||actual.last_write_time!=old->files.last_write_time||
        !ssx3_replay_payload_valid(payload_length(&actual)))
      return ssx3_native_save_manager_dispatch(m,0x14);
     if(!local){
      uint64_t released=ssx3_native_save_required_blocks((int32_t)(payload_length(&actual)));
      needed=needed>released?needed-released:0;
     }
    }
    if(needed>m->free_blocks[m->applied_device]){
     m->write_shortfall=needed-m->free_blocks[m->applied_device];
     return ssx3_native_save_manager_dispatch(m,0x17);
    }
   }
  }
  struct ssx3_save_manager_entry *entry=&m->entries[m->selected];
  return ssx3_native_save_manager_dispatch(m,
   !entry->name[0]&&(!entry->present||entry->valid)?0x0f:0x0e);
 }
 if(m->event==0x0e){
  if(manager_busy(m))return 0;
  if(m->deletion_error){
   return ssx3_native_save_manager_dispatch(m,0x14);
  }
  return ssx3_native_save_manager_dispatch(m,0x0f);
 }
 if(m->event==0x10){
  if(manager_busy(m))return 0;
  if(m->device_status[m->applied_device]==1)return ssx3_native_save_manager_dispatch(m,4);
  if(m->device_status[m->applied_device]){
   ssx3_native_save_manager_set_mode(m,0);
   return ssx3_native_save_manager_dispatch(m,0x14);
  }
  return ssx3_native_save_manager_dispatch(m,0x11);
 }
 if(m->event==0x21){
  tick_timer(m);
  if(!manager_busy(m)&&m->timer<=0)
   return ssx3_native_save_manager_dispatch(m,0x22);
  return 0;
 }
 if(m->event==0x22){
  if(m->timer>0){--m->timer;return 0;}
  if(manager_busy(m))return 0;
  int error=ssx3_native_save_manager_dispatch(m,0x23);if(error)return error;
  if((m->callbacks_installed&&!m->context->derived_ops->read_complete(m->context,&error)))return save_error(m,error?error:EIO);
  return 0;
 }
 if(m->event==0x23||m->event==0x13)return ssx3_native_save_manager_dispatch(m,1);
 if(m->event==0x26){
  if(m->operation_active){
   m->operation_active=0;
   int error=ssx3_native_save_manager_set_mode(m,0);if(error)return error;
   error=ssx3_native_save_manager_dispatch(m,0x14);if(error)return error;
  }
  m->status_byte=1;
  int error=ssx3_native_save_manager_dispatch(m,1);if(error)return error;
  error=reset_runtime(m);if(error)return save_error(m,error);
  if((m->callbacks_installed&&!m->context->derived_ops->close_dialog(m->context,&error)))return save_error(m,error?error:EIO);
  return 0;
 }
 if(m->event==0x1f){
  if(m->device_status[m->applied_device]==1)return ssx3_native_save_manager_dispatch(m,4);
  if(m->device_status[m->applied_device])return ssx3_native_save_manager_dispatch(m,0x24);
  return ssx3_native_save_manager_dispatch(m,0x20);
 }
 if(m->event==0x1e){
  if(manager_busy(m))return 0;
  if(!ssx3_native_save_device_mounted(m->device,m->applied_device))return ssx3_native_save_manager_dispatch(m,4);
  if((m->callbacks_installed&&ssx3_autoload_context_flag_497(m->context)))return ssx3_native_save_manager_dispatch(m,0x1f);
  if((m->callbacks_installed&&ssx3_autoload_context_take_493(m->context)))return ssx3_native_save_manager_dispatch(m,0x1d);
  return 0;
 }
 if(m->event==0x12){
  tick_timer(m);
  if(!m->write_final_done){
   if(!m->io_owned)return save_error(m,EIO);
   struct ssx3_native_save_result result={0};int done=0,error=0,accepted=0;
   if(!ssx3_autoload_context_poll_io(m->context,&done,&result,&error))return save_error(m,error?error:EIO);
   if(!done)return 0;
   if(!ssx3_autoload_context_retire_io(m->context,&result,&accepted,&error))return save_error(m,error?error:EIO);
   m->io_owned=0;m->io_result=result;m->write_final_done=1;
   ssx3_diagnostic("save kind=%u slot=%u profile=%u accepted=%d",m->kind,m->selected,m->profile,accepted);
   if(!accepted){
    retain_io_error(m,&result);
    ssx3_native_save_manager_set_mode(m,0);
    error=ssx3_native_save_manager_dispatch(m,0x14);if(error)return error;
    return 0;
   }
  }
  if(manager_busy(m)||m->timer>0)return 0;
  int error=0;
  if(m->callbacks_installed&&!ssx3_autoload_context_write_complete(m->context,&error))return save_error(m,error?error:EIO);
  return ssx3_native_save_manager_dispatch(m,0x13);
 }
 if(m->event==0x18){
  if(manager_busy(m))return 0;
  unsigned status=m->device_status[m->applied_device];
  if(status==1)return ssx3_native_save_manager_dispatch(m,4);
  if(status)return ssx3_native_save_manager_dispatch(m,0x1c);
  if((m->callbacks_installed&&ssx3_autoload_context_flag_492(m->context)))return ssx3_native_save_manager_dispatch(m,0x19);
  if((m->callbacks_installed&&ssx3_autoload_context_take_493(m->context))){
   int error=ssx3_native_save_manager_dispatch(m,1);if(error)return error;
   return reset_runtime(m);
  }
  return 0;
 }
 if(m->event==0x19||m->event==0x1a){
  if(manager_busy(m))return 0;
  unsigned status=m->device_status[m->applied_device];
  if(status==1)return ssx3_native_save_manager_dispatch(m,4);
  if(status)return ssx3_native_save_manager_dispatch(m,0x1c);
  if(m->event==0x19){
   if(ssx3_native_save_device_local(m->device)){
    int e=ssx3_native_save_manager_refresh_capacity(m,m->applied_device);
    if(e)return e;
   }
   return ssx3_native_save_manager_dispatch(m,0x1a);
  }
  if(m->timer>0){
   int error=ssx3_native_save_manager_refresh_capacity(m,m->applied_device);if(error)return error;
   --m->timer;return 0;
  }
  return ssx3_native_save_manager_dispatch(m,0x1b);
 }
 if(m->event==0x1b){
  if(manager_busy(m))return 0;int error=0;
  if(m->callbacks_installed&&!ssx3_autoload_context_delete_complete(m->context,&error))return save_error(m,error?error:EIO);
  error=ssx3_native_save_manager_dispatch(m,6);if(error)return error;
  return m->operation_active?0:reset_runtime(m);
 }
 if(m->event==0x1c){
  if(manager_busy(m))return 0;
  if((m->callbacks_installed&&ssx3_autoload_context_take_493(m->context))){
   int error=ssx3_native_save_manager_dispatch(m,1);if(error)return error;
   return reset_runtime(m);
  }
  return 0;
 }
 if(m->event==0x37){
  if(!manager_busy(m)&&(m->callbacks_installed&&ssx3_autoload_context_take_493(m->context)))
   return ssx3_native_save_manager_dispatch(m,3);
  return 0;
 }
 if(m->event==0x24){
  if(manager_busy(m))return 0;
  if((m->callbacks_installed&&ssx3_autoload_context_take_493(m->context))){
   int error=ssx3_native_save_manager_dispatch(m,3);if(error)return error;
   m->operation_active=m->dialog_operation=m->third_operation=0;
   error=ssx3_native_save_manager_dispatch(m,1);if(error)return error;
   return reset_runtime(m);
  }
  if((m->callbacks_installed&&ssx3_autoload_context_take_495(m->context)))return ssx3_native_save_manager_dispatch(m,6);
  return 0;
 }
 if(m->event==4||m->event==5||m->event==0x15||m->event==0x17||m->event==0x25){
  if(manager_busy(m))return 0;
  int retry=m->event==0x17?(m->callbacks_installed&&ssx3_autoload_context_take_495(m->context)):0;
  if(!retry&&(m->callbacks_installed&&ssx3_autoload_context_take_493(m->context))){
   m->operation_active=m->dialog_operation=m->third_operation=0;
   int error=ssx3_native_save_manager_dispatch(m,1);if(error)return error;
   return reset_runtime(m);
  }
  if(retry||(m->callbacks_installed&&ssx3_autoload_context_take_495(m->context))){
   if(m->operation_active)return ssx3_native_save_manager_dispatch(m,2);
   m->status_byte=0;
   if(ssx3_native_save_manager_has_device_error(m))return ssx3_native_save_manager_dispatch(m,2);
   int error=0;if((m->callbacks_installed&&!m->context->derived_ops->restart_scan(m->context,&error)))return save_error(m,error?error:EIO);
   return ssx3_native_save_manager_dispatch(m,0x33);
  }
  return 0;
 }
 if(m->event==0x14){
  if(manager_busy(m))return 0;
  if((m->callbacks_installed&&ssx3_autoload_context_take_493(m->context))){
   m->operation_active=m->dialog_operation=m->third_operation=0;m->status_byte=1;
   int error=ssx3_native_save_manager_dispatch(m,1);if(error)return error;
   return reset_runtime(m);
  }
  if((m->callbacks_installed&&ssx3_autoload_context_take_495(m->context))){
   m->operation_active=1;
   int error=ssx3_native_save_manager_dispatch(m,2);if(error)return error;
   m->status_byte=0;
  }
  return 0;
 }
 if(m->event!=0x11&&m->event!=0x20)return m->event==0?0:ENOTSUP;
 if(!m->io_owned)return save_error(m,EIO);
 tick_timer(m);
 {
  float numerator=(float)(int32_t)(m->io_write?m->submitted_bytes:m->payload_size);
  float denominator=(float)(int32_t)m->total_size;
  m->progress=numerator/denominator;
 }
 if(m->event==0x11){
  int ready=0,terminal=0,error=0;struct ssx3_native_save_result result={0};
  if(!ssx3_autoload_context_poll_write_stage(m->context,&ready,&terminal,&result,&error))return save_error(m,error?error:EIO);
  if(terminal){
   int done=0,accepted=0;
   if(!ssx3_autoload_context_poll_io(m->context,&done,&result,&error))return save_error(m,error?error:EIO);
   if(!done)return 0;
   if(!ssx3_autoload_context_retire_io(m->context,&result,&accepted,&error))return save_error(m,error?error:EIO);
   m->io_owned=0;m->io_result=result;ssx3_native_save_manager_set_mode(m,0);
   retain_io_error(m,&result);
   error=ssx3_native_save_manager_dispatch(m,0x14);if(error)return error;
   return 0;
  }
  if(!ready)return 0;
  if(!ssx3_autoload_context_finish_write(m->context,&error))return save_error(m,error?error:EIO);
  return ssx3_native_save_manager_dispatch(m,0x12);
 }
 struct ssx3_native_save_result result={0};int done=0,error=0;
 if(!ssx3_autoload_context_poll_io(m->context,&done,&result,&error))return save_error(m,error?error:EIO);
 if(!done)return 0;
 int accepted=0;
 if(!ssx3_autoload_context_retire_io(m->context,&result,&accepted,&error))return save_error(m,error?error:EIO);
 m->io_owned=0;m->io_result=result;
 if(!accepted){
  retain_io_error(m,&result);
  if(!result.native_error&&!result.progress_error&&!result.short_io&&!result.consumer_cancelled&&
     result.signature_checked&&result.signature_valid&&m->selected<ssx3_save_manager_limit(m))
   m->entries[m->selected].valid=0;
  error=ssx3_native_save_manager_dispatch(m,0x24);
  if(error)return error;
  return 0;
 }
 if(result.legacy_port&&!m->io_cancelled&&!m->cancel_requested){
  const unsigned char *token=m->kind==SSX3_SAVE_MANAGER_REPLAY?m->context->stream.signature:m->context->signature;
  int e=ssx3_native_save_device_begin_conversion(m->device,m->read_name,token,result.payload_bytes);
  if(!e)m->conversion_active=1;
  else fprintf(stderr,"Previous save retained. Conversion could not start (error %d)\n",e);
 }
 return ssx3_native_save_manager_dispatch(m,0x21);
}
