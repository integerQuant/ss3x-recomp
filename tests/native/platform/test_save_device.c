/* Private helper for the renderer-process fixture. No game state is mocked. */
#include "../lifecycle/lifecycle_host.h"
#include "services/saves/save_device.h"
#include "platform/common/install.h"
#include "services/saves/save_manager.h"
#include "services/saves/save_container.h"
#include "services/saves/save_context_base.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/locale.h"
#include "services/saves/game_save_restore.h"
#include "replay/replay_file.h"
#include "replay/replay_file_codec.h"
#include "scene/assets/refpack.h"
#include "replay/replay_timing.h"
#include "replay/player_ai_timing.h"
#include "replay/player_impact_replay.h"
#include "grid/actors/actor_timing.h"
#include "grid/actors/actor_process.h"
#include "grid/actors/actor_snapshot.h"
#include "grid/actors/disabled_actor.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "scene/assets/world_resource_slots.h"
#include "grid/motion/path.h"
#include "replay/player_causal_replay.h"
#include "services/process/fixed_clock.h"
#include "scripts/actions/map.h"
#include "services/saves/save_creation.h"
#include "services/io/file_channel.h"
#include <openssl/sha.h>
#include <errno.h>
#include <openssl/hmac.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(c) do { if(!(c)){error=__LINE__;goto cleanup;} } while(0)
struct fixture_progress {
 struct ssx3_native_save_device *device;
 const unsigned char *expected;
 size_t delivered,calls,total;
 int bad,reentry;
};
static int profile_seen(void *opaque,const uint16_t *name,const char *directory)
{
 unsigned *count=opaque;
 if(name[0]!='A'||name[1]!=0||!directory[0])return EILSEQ;
 ++*count;return 0;
}
static int progress(void *opaque,size_t offset,const void *bytes,size_t count)
{
 struct fixture_progress *p=opaque;int accepted=0;
 size_t expected=p->calls?(p->total>SSX3_REPLAY_LEGACY_BYTES?0x10000:0x4000):0xbb90;
 if(expected>p->total-p->delivered)expected=p->total-p->delivered;
 if(offset!=p->delivered||count!=expected||memcmp(bytes,p->expected+offset,count))p->bad=1;
 if(!p->calls)p->reentry=ssx3_native_save_device_cancel(p->device,&accepted);
 p->delivered+=count;p->calls++;return 0;
}
static void completed(void *opaque,const struct ssx3_native_save_result *result)
{ unsigned *count=opaque;(void)result;++*count; }
static int wait_result(struct ssx3_native_save_device *device,struct ssx3_native_save_result *result)
{
 for(unsigned i=0;i<10000;i++){
  int done=0,e=ssx3_native_save_device_poll(device,&done,result);if(e)return e;
  if(done)return ssx3_native_save_device_retire(device,result);
  struct timespec pause={0,1000000};nanosleep(&pause,NULL);
 }
 return ETIMEDOUT;
}
static int finish_write_stage(struct ssx3_native_save_device *device)
{
 for(unsigned i=0;i<10000;i++){
  struct ssx3_native_save_result result={0};int ready=0,terminal=0;
  int error=ssx3_native_save_device_poll_write_stage(device,&ready,&terminal,&result);
  if(error)return error;if(terminal)return result.native_error?result.native_error:EIO;
  if(ready){int done=0;error=ssx3_native_save_device_poll(device,&done,&result);
   if(error||done)return error?error:EIO;
   return ssx3_native_save_device_finish_write(device);}
  struct timespec pause={0,1000000};nanosleep(&pause,NULL);
 }
 return ETIMEDOUT;
}
static int drive_read(struct ssx3_native_save_device *device,struct fixture_progress *state,
 struct ssx3_native_save_result *result)
{
 while(state->delivered<state->total){
  size_t requested=state->calls?(state->total>SSX3_REPLAY_LEGACY_BYTES?0x10000:0x4000):0xbb90;
  if(requested>state->total-state->delivered)requested=state->total-state->delivered;
  int error=ssx3_native_save_device_admit_read(device,requested);if(error)return error;
  if(ssx3_native_save_device_admit_read(device,requested)!=EBUSY)return EINVAL;
  size_t previous=state->calls;
  for(unsigned i=0;i<10000&&state->calls==previous;i++){
   int done=0;error=ssx3_native_save_device_poll(device,&done,result);
   if(error)return error;if(done){if(state->delivered!=state->total)return EIO;
    return ssx3_native_save_device_retire(device,result);}
   if(state->calls==previous){struct timespec pause={0,1000000};nanosleep(&pause,NULL);}
  }
  if(state->calls!=previous+1)return ETIMEDOUT;
 }
 return wait_result(device,result);
}
static int replay_bucket_order(void)
{
 struct ssx3_grid_actor_change_queue changes={0};
 struct ssx3_grid_actor_process actors={0};
 struct ssx3_grid_object objects[3]={0};
 struct ssx3_world_resource_slot slots[3]={0};
 struct ssx3_world_resource_collection shared={0};
 shared.slots[3]=slots;shared.count[3]=3;
 struct ssx3_grid_world world={.shared=&shared};
 struct ssx3_grid_script_actor_services services={.actors=&actors,.world=&world};
 struct ssx3_grid_actor_snapshot_restore restore={0};
 struct ssx3_replay_frame frame={0};int error=0;
 ssx3_replay_frame_initialize(&frame);
 CHECK(!ssx3_grid_actor_process_initialize(&actors,&changes));
 CHECK(!ssx3_replay_frame_allocate(&frame,64));
 for(unsigned i=0;i<3;i++){
  struct ssx3_grid_disabled_actor *item=NULL;
  slots[i].object=objects+i;objects[i].draw.lighting_subject.handle=(i<<8)|255;
  CHECK(!ssx3_grid_disabled_actor_open(&item,&actors,objects+i,6));
 }
 uint32_t count=0,tail=0x2357;
 CHECK(!ssx3_grid_actor_snapshot_bucket8_write(&actors,&frame,&count)&&count==3);
 CHECK(!ssx3_replay_frame_write(&frame,&tail,sizeof tail));
 for(unsigned pass=0;pass<3;pass++){
  while(actors.buckets[8].active.first){
   struct ssx3_grid_disabled_actor *a=actors.buckets[8].active.first->disabled;
   CHECK(!ssx3_grid_disabled_actor_close(&a)&&!a);
  }
  frame.timing=pass==0?SSX3_FRAME_ASSEMBLED:pass==1?SSX3_FRAME_RECOVERY:SSX3_FRAME_STANDARD;
  ssx3_replay_frame_rewind_read(&frame);
  int ready=0;CHECK(!ssx3_grid_actor_snapshot_bucket8_restore(&restore,&services,&frame,&ready)&&ready);
  struct ssx3_grid_actor *a=actors.buckets[8].active.first;
  for(unsigned i=0;i<3;i++,a=a->next)CHECK(a&&a->object==objects+(pass==2?i:2-i));
  uint32_t end=0;CHECK(!a&&!ssx3_replay_frame_read(&frame,&end,sizeof end)&&end==tail&&!frame.reference_borrowers);
 }
cleanup:
 if(restore.stage&&ssx3_grid_actor_snapshot_abort(&restore))return __LINE__;
 while(actors.buckets[8].active.first){
  struct ssx3_grid_disabled_actor *a=actors.buckets[8].active.first->disabled;
  if(ssx3_grid_disabled_actor_close(&a))return __LINE__;
 }
 if(ssx3_replay_frame_close(&frame)||ssx3_grid_actor_process_close(&actors))return __LINE__;
 for(unsigned i=0;i<3;i++)if(objects[i].actor||objects[i].query_readers)return __LINE__;
 return error;
}
int ssx3_test_replay_storage(const char *directory)
{
 static const uint16_t name[]={'R','P',0};
 static const unsigned char key[16]={4,7,8,3,2,9,2,8,5,1,8,4,3,7,9,0};
 struct ssx3_native_save_device *device=NULL;
 struct ssx3_ui_locale locale;ssx3_ui_locale_construct(&locale);
 struct ssx3_native_first_state_process process={.locale=&locale};
 struct ssx3_save_context_base context={.process=&process};
 struct ssx3_native_save_manager manager={0};
 const unsigned slot_order[]={3,1,0,2};unsigned slots_written=0;
 uint16_t numbered[4][128]={{0}};
 char folder[13],bare[13];
 struct ssx3_game_services_data *data=calloc(1,sizeof *data);
 struct ssx3_native_save_result result={0};
 struct ssx3_replay_file_header header;
 struct fixture_progress state={0};
 int error=0,created=0;ssx3_host_directory root=SSX3_HOST_CLOSED;
 void *intent=NULL,*impact=NULL;
 struct ssx3_player_impact_queue *queues=NULL;
 struct ssx3_replay_timing_stream track={0},decoded={0};
 struct ssx3_player_causal_replay_image *saved=calloc(1,sizeof *saved),*opened=calloc(1,sizeof *opened);
 struct ssx3_causal_replay_readers readers={0};
 struct ssx3_native_action_map actions={0};
 struct ssx3_replay_literal_loan loan={0};
 size_t checkpoint_bytes=0;
 struct ssx3_grid_timing_image grid={0},inventory={0};
 struct ssx3_grid_actor_process actors={0};
 struct ssx3_grid_actor_change_queue changes={0};
 struct ssx3_grid_hidden_paths *paths=NULL;
 struct ssx3_replay_frame bodies={0},reopened={0};
 void *timed=NULL,*restored=NULL,*compressed=NULL;size_t packed=0,base=0;
 unsigned char *payload=calloc(1,SSX3_REPLAY_MAX_BYTES),*buffer=NULL,signature[20];
 size_t size=0;
 CHECK(data&&payload&&directory&&saved&&opened);
 CHECK(!replay_bucket_order());
 saved->version=1;saved->roster_count=6;
 for(unsigned i=0;i<6;i++){
  saved->roster[i].selection=(int32_t)i;
  saved->roster[i].group=saved->roster[i].port=UINT32_MAX;
 }
 struct ssx3_player_causal_replay_roster *literal=saved->roster+5;
 literal->group=SSX3_REPLAY_LITERAL_GROUP;
 uint32_t offsets[SSX3_GAME_ACTION_COUNT],words[]={5u|(97u<<12)|(104u<<22),32u};
 for(unsigned i=0;i<SSX3_GAME_ACTION_COUNT;i++)offsets[i]=UINT32_MAX;
 offsets[0]=0;CHECK(ssx3_native_action_decode(&actions,words,2,offsets));
 void *identity=NULL;
 CHECK(!ssx3_player_causal_replay_actions(&actions,&identity,&literal->actions_size));
 literal->actions=identity;literal->count=2;literal->rows=calloc(2,sizeof *literal->rows);CHECK(literal->rows);
 literal->rows[0].controls.count=literal->rows[1].controls.count=24;
 literal->rows[1].controls.controls[0]=(struct ssx3_native_game_control){.active=1,.pressed=1,.value=1.0f};
 CHECK(!ssx3_test_open_root(directory,&root)&&!ssx3_test_empty_root(root));
 CHECK(!ssx3_native_save_device_open(&device,root));
 CHECK(!ssx3_native_save_device_set_signature_key(device,key));
 CHECK(!ssx3_native_save_device_create_profile(device,name,&created)&&created);
 CHECK(!ssx3_native_save_manager_construct(&manager,&process,device,&context));
 CHECK(!ssx3_native_save_manager_set_save_kind(&manager,SSX3_SAVE_MANAGER_REPLAY,-1));
 CHECK(!ssx3_native_save_device_create_profile(device,manager.name,&created)&&created);
 ssx3_native_save_directory_name(manager.name,bare);
 CHECK(ssx3_native_save_manager_submit_payload(&manager,payload,SSX3_REPLAY_LEGACY_BYTES)==EINVAL);
 unsigned char *h=payload+SSX3_GAME_SAVE_STATE_BYTES;
 uint32_t crc=ssx3_game_save_checksum(payload,SSX3_GAME_SAVE_STATE_BYTES-4);
 memcpy(h-4,&crc,4);memcpy(h,"SSX3RP01",8);h[12]=1;h[52]=1;h[56]=2;
 const size_t overhead=SSX3_GAME_SAVE_STATE_BYTES+8;
 CHECK(!ssx3_replay_payload_valid(SSX3_REPLAY_LEGACY_BYTES-1)&&!ssx3_replay_payload_valid(UINT64_MAX));
 CHECK(!ssx3_replay_payload_size(SIZE_MAX));
 CHECK(ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,SSX3_REPLAY_MAX_BYTES-overhead+1,&size)==ENOSPC);
 const size_t sizes[]={SSX3_REPLAY_LEGACY_BYTES,SSX3_REPLAY_LEGACY_BYTES+1,SSX3_REPLAY_MIB,
   2*SSX3_REPLAY_MIB+173,5*SSX3_REPLAY_MIB-31,6*SSX3_REPLAY_MIB+1,SSX3_REPLAY_MAX_BYTES};
 CHECK(ssx3_replay_payload_size(1)==SSX3_REPLAY_LEGACY_BYTES);
 for(unsigned i=0;i<sizeof sizes/sizeof *sizes;i++){
  size_t expected=sizes[i];
  CHECK(ssx3_replay_payload_size(expected)==expected);
  CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,expected-overhead,&size)&&size==expected);
  CHECK(h[8]==(i?4:3)&&!ssx3_native_replay_file_peek(payload,size,&header)&&header.frames==1);
  if(!i)CHECK(ssx3_native_replay_file_admit_extended(payload,size)==EINVAL);
  CHECK(ssx3_native_replay_file_peek(payload,size-1,&header)!=0);
  payload[size-9]^=1;CHECK(ssx3_native_replay_file_peek(payload,size,&header)==EBADMSG);payload[size-9]^=1;
  CHECK(ssx3_game_services_data_stream_open(data,size,&buffer)&&ssx3_game_services_data_stream_capacity(data)==size);
  if(i!=0&&i!=1&&i!=3&&i!=4)continue;
  unsigned slot=slot_order[slots_written++];manager.selected=slot;
  CHECK(!ssx3_native_save_manager_dispatch(&manager,0x0d));
  CHECK(manager.creation_name[0]==manager.name[0]&&!manager.name[1]&&
    manager.creation_name[1]=='1'+slot&&!manager.creation_name[2]);
  memcpy(numbered[slot],manager.creation_name,sizeof numbered[slot]);
  CHECK(!ssx3_native_save_device_create_profile(device,numbered[slot],&created)&&created);
  CHECK(!ssx3_native_save_manager_set_total_size(&manager,(uint32_t)size));
  CHECK(!ssx3_native_save_device_set_read_progress(device,NULL,NULL));
  CHECK(!ssx3_native_save_manager_submit_payload(&manager,payload,size));
  CHECK(!finish_write_stage(device)&&!wait_result(device,&result));
  CHECK(!result.native_error&&result.signature_valid&&result.payload_bytes==size&&result.header_bytes==20);
  CHECK(ssx3_native_save_manager_submit_payload(&manager,payload,size)==EINVAL);
  CHECK(!ssx3_native_save_manager_scan_filter(&manager,manager.name)&&manager.entry_count==slots_written);
  CHECK(manager.entries[slot].present&&!memcmp(manager.entries[slot].name,numbered[slot],sizeof numbered[slot]));
  CHECK(manager.entries[slot].files.data_regular&&manager.entries[slot].files.data_size==size+20);
  state=(struct fixture_progress){.device=device,.expected=payload,.total=size};
  CHECK(!ssx3_native_save_device_set_read_progress(device,progress,&state));
  CHECK(!ssx3_native_save_device_begin_data(device,manager.entries[slot].name,SSX3_SAVE_LOAD_DATA,signature,buffer,size,NULL,NULL));
  CHECK(!drive_read(device,&state,&result));
  CHECK(!state.bad&&state.delivered==size&&!result.native_error&&!result.short_io&&!result.progress_error&&
    result.signature_checked&&result.signature_valid&&result.payload_bytes==size&&!memcmp(buffer,payload,size));
 }
 CHECK(slots_written==4);
 manager.selected=4;
 CHECK(ssx3_native_save_manager_format_creation_name(&manager,numbered[0],128)==ERANGE);
 ssx3_native_save_directory_name(numbered[3],folder);
 CHECK(!ssx3_test_duplicate_entry(root,folder,"Data.ssx",bare,"Other.ssx"));
 struct ssx3_native_save_entry_files facts={0};
 CHECK(!ssx3_native_save_device_inspect(device,bare,&facts)&&!facts.data_present);
 CHECK(!ssx3_test_mkdir(root,bare,"Data.ssx"));
 CHECK(!ssx3_native_save_device_inspect(device,bare,&facts)&&facts.data_present&&!facts.data_regular);
 CHECK(!ssx3_test_mkdir(root,NULL,"duplicate"));
 CHECK(!ssx3_test_duplicate_entry(root,folder,"SaveMeta.xbx","duplicate","SaveMeta.xbx"));
 CHECK(!ssx3_native_save_device_set_read_progress(device,NULL,NULL));
 CHECK(!ssx3_native_save_device_begin_data(device,numbered[3],SSX3_SAVE_LOAD_DATA,signature,buffer,SSX3_REPLAY_LEGACY_BYTES,NULL,NULL));
 CHECK(!wait_result(device,&result)&&result.native_error==EEXIST&&!result.payload_bytes);
 CHECK(!ssx3_native_save_manager_close(&manager));
 struct ssx3_replay_timing_step row={.epoch=1,.roster=1u|(2u<<3)|(3u<<6)|(4u<<9)|(5u<<12)|(6u<<15)};
 for(unsigned trial=0;trial<2;trial++){
  while(track.count<(trial?60000u:1u)){
   row.step=row.world_step=track.count+1;row.legacy_tick=(uint32_t)(track.count*2/3);
   CHECK(!ssx3_replay_timing_begin(&track,&row));
   for(unsigned j=0;j<6;j++){
    struct ssx3_replay_input_record words={(uint32_t)row.step+j,UINT32_MAX-j};
    CHECK(!ssx3_replay_timing_record_input(&track,j,&words));
   }
   CHECK(!ssx3_replay_timing_commit(&track));
   if(trial&&track.count%6000==0){
    uint64_t end=0;CHECK(!ssx3_replay_timing_cutoff(&row,&end));
    literal->rows[0].revision=row.step;literal->rows[1].revision=row.step+1;literal->rows[1].end_ns=end;
    float forces[3]={-0.25f,1.0f,(float)row.step};
    struct ssx3_grid_actor_timing reaction={.bucket=1,.source_class=14,.source_id=8,.contact_rate=90,.values=forces};
    struct ssx3_grid_timing_image state90={.epoch=row.epoch,.step=row.step,.world_step=row.world_step,.next_id=9,
     .legacy_tick=row.legacy_tick,.roster=row.roster,.count=1,.actors=&reaction};
    if(track.count==6000){
     struct ssx3_player_ai_image value={.count=4,.players=6,.flag_8c=1,.random={1,2,3,4,5,6}},decoded_ai={0};
     for(unsigned j=0;j<4;j++){
      struct ssx3_player_ai_record *record=value.records+j;
      record->group=j/2;record->index=j%2;record->selection=j+2;
      record->value_ed0=-1;record->stage=record->value_f96=j;record->value_e70=-2.5f;
      record->samples_edc[14]=0xaabbccddu+j;record->flags_e88_e8e[6]=17;
     }
     value.speed[1]=-1;value.effect[5]=UINT32_MAX;
     size_t ni=0,nc=0;
     CHECK(!ssx3_player_ai_timing_pack(&value,&row,&intent,&ni));
     CHECK(!ssx3_player_ai_timing_unpack(intent,ni,&row,&decoded_ai));
     CHECK(decoded_ai.count==4&&decoded_ai.players==6&&decoded_ai.speed[1]==-1&&decoded_ai.effect[5]==UINT32_MAX&&
      decoded_ai.random.counter==6&&decoded_ai.records[3].stage==3&&decoded_ai.records[3].value_e70==-2.5f&&
      decoded_ai.records[2].samples_edc[14]==0xaabbccdfu&&decoded_ai.records[0].flags_e88_e8e[6]==17);
     opened->roster_count=6;opened->group_count=1;
     for(unsigned j=0;j<6;j++){
      opened->roster[j].selection=(int32_t)j;opened->roster[j].group=j<2?0:UINT32_MAX;
      opened->roster[j].port=j<2?j:UINT32_MAX;
     }
     struct ssx3_player_replay_bindings pair={.humans=2,.ports={0,1}},single={.humans=1};
     CHECK(!ssx3_player_ai_timing_roster(intent,ni,&row,opened,&pair));
     CHECK(pair.players==6&&!pair.mission&&pair.computers[0][0]==3&&pair.computers[1][1]==6);
     opened->roster[1].port=2;
     CHECK(ssx3_player_ai_timing_roster(intent,ni,&row,opened,&pair)==EILSEQ);
     opened->roster[1].port=1;
     free(intent);intent=NULL;value.records[0].selection=3;value.records[1].selection=2;
     CHECK(!ssx3_player_ai_timing_pack(&value,&row,&intent,&ni));
     CHECK(ssx3_player_ai_timing_roster(intent,ni,&row,opened,&pair)==ENOTSUP&&pair.computers[0][0]==3);
     free(intent);intent=NULL;value.records[0].selection=2;value.records[1].selection=3;
     CHECK(!ssx3_player_ai_timing_pack(&value,&row,&intent,&ni));
     CHECK(!ssx3_player_ai_timing_roster(intent,ni,&row,opened,&pair));
     CHECK(ssx3_player_ai_timing_roster(intent,ni,&row,opened,&single)==EILSEQ);
     opened->roster[2].group=0;opened->roster[2].port=1;
     CHECK(ssx3_player_ai_timing_roster(intent,ni,&row,opened,&pair)==EILSEQ);
     opened->roster[2].group=opened->roster[2].port=UINT32_MAX;
     opened->roster[1].group=SSX3_REPLAY_LITERAL_GROUP;opened->roster[1].port=UINT32_MAX;
     CHECK(ssx3_player_ai_timing_roster(intent,ni,&row,opened,&pair)==EILSEQ);
     free(intent);intent=NULL;value.mission=1;
     CHECK(!ssx3_player_ai_timing_pack(&value,&row,&intent,&ni));
     CHECK(!ssx3_player_ai_timing_roster(intent,ni,&row,opened,&single));
     opened->roster[0].group=SSX3_REPLAY_LITERAL_GROUP;opened->roster[0].port=UINT32_MAX;
     opened->roster[1].group=0;opened->roster[1].port=0;
     CHECK(ssx3_player_ai_timing_roster(intent,ni,&row,opened,&single)==EILSEQ);
     opened->roster[0].group=0;opened->roster[0].port=0;
     opened->roster[1].group=SSX3_REPLAY_LITERAL_GROUP;opened->roster[1].port=UINT32_MAX;
     opened->roster[4].selection=5;opened->roster[5].selection=4;
     CHECK(ssx3_player_ai_timing_roster(intent,ni,&row,opened,&single)==EILSEQ);
     memset(opened,0,sizeof *opened);
     struct ssx3_replay_timing_step other=row;other.paused_ns++;
     CHECK(ssx3_player_ai_timing_validate(intent,ni,&other)==EBADMSG);
     CHECK(ssx3_player_ai_timing_validate(intent,ni-1,&row)==EBADMSG);
     free(intent);intent=NULL;value.records[3].selection=2;
     CHECK(ssx3_player_ai_timing_pack(&value,&row,&intent,&ni)==EBADMSG&&!intent);
     queues=calloc(6,sizeof *queues);CHECK(queues);
     for(unsigned j=0;j<6;j++)queues[j].selection=j;
     queues[2].queued=63;queues[2].tail=1;
     for(unsigned j=0;j<64;j++){
      struct ssx3_player_impact_record *record=queues[2].entries+j;
      record->order=1+j;record->notification=j%2;record->object=0x20+j;
      record->impact.axis[1]=-1.25f;record->contact.triangle=-1;
     }
     CHECK(!ssx3_player_impact_replay_pack(queues,6,64,&row,&impact,&nc));
     CHECK(!ssx3_player_impact_replay_validate(impact,nc,&row));
     CHECK(ssx3_player_impact_replay_validate(impact,nc,&other)==EILSEQ);
     CHECK(ssx3_player_impact_replay_validate(impact,nc-1,&row)==EILSEQ);
     free(impact);impact=NULL;queues[2].entries[63].order=63;
     CHECK(ssx3_player_impact_replay_pack(queues,6,64,&row,&impact,&nc)==EILSEQ&&!impact);
     queues[2].queued=64;
     CHECK(ssx3_player_impact_replay_pack(queues,6,65,&row,&impact,&nc)==ERANGE&&!impact);
     fprintf(stderr,"NATIVE_REPLAY_OWNERS_PASS ai=%zu impacts=%zu\n",ni,nc);
     CHECK(!ssx3_grid_actor_process_initialize(&actors,&changes));
     CHECK(!ssx3_grid_hidden_paths_open(&paths,&actors));
     CHECK(!ssx3_grid_actor_process_flush(&actors,1));
     uint32_t written=0;
     CHECK(!ssx3_replay_frame_allocate(&bodies,1024));
     CHECK(!ssx3_grid_actor_snapshot_write(&actors,1,&bodies,&written)&&written==1);
     CHECK(!ssx3_grid_actor_snapshot_bucket8_write(&actors,&bodies,&written)&&!written);
     inventory=state90;inventory.count=0;inventory.actors=calloc(1,sizeof *inventory.actors);CHECK(inventory.actors);
     inventory.count=1;inventory.next_id=actors.next_id;
     inventory.actors[0]=(struct ssx3_grid_actor_timing){.source_class=paths->actor.source_class,
      .bucket=paths->actor.bucket,.source_id=paths->actor.source_id};
     ++inventory.actors[0].source_id;
     CHECK(ssx3_grid_timing_pack_bodies(&inventory,&bodies)==ESTALE&&!inventory.bodies);
     --inventory.actors[0].source_id;
     CHECK(!ssx3_grid_timing_pack_bodies(&inventory,&bodies));
     CHECK(!ssx3_grid_hidden_paths_close(paths)&&!paths);
     CHECK(!ssx3_grid_actor_process_close(&actors));
     CHECK(!ssx3_replay_timing_capture_world(&track,row.legacy_tick,end,row.step,saved,&inventory));
     ssx3_grid_timing_close(&inventory);
    }else CHECK(!ssx3_replay_timing_capture_world(&track,row.legacy_tick,end,row.step,saved,&state90));
    if(track.count==60000)CHECK(ssx3_replay_timing_capture_world(&track,row.legacy_tick,end,row.step,saved,&state90)==ENOSPC);
    const struct ssx3_replay_input_checkpoint *last=track.checkpoints+track.checkpoint_count-1;
    checkpoint_bytes+=32+last->size+last->world_size;
   }
  }
  CHECK(ssx3_native_replay_file_timing_pack(payload,size,&track,&timed,&packed)==ENOSPC&&!timed);
  size_t used=trial?SSX3_REPLAY_MIB-overhead:64;
  CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,used,&size));
  CHECK(!ssx3_native_replay_file_timing_pack(payload,size,&track,&timed,&packed));
  CHECK(packed==size+64+24+32+track.count*56+4+8+checkpoint_bytes&&packed>SSX3_REPLAY_LEGACY_BYTES);
  CHECK(((unsigned char *)timed)[SSX3_GAME_SAVE_STATE_BYTES+8]==4);
  CHECK(ssx3_native_replay_file_peek(timed,packed,&header)==ENOTSUP);
  if(trial){
   uint32_t end=40000;
   h[12]=10;h[32]=1;memcpy(h+24,&end,4);memcpy(h+28,&end,4);
   CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,used,&size));
   CHECK(!ssx3_native_replay_file_timing_pack(payload,size,&track,&restored,&base));
   CHECK(ssx3_native_replay_file_peek(restored,base,&header)==EILSEQ&&header.frames==1&&!header.humans);
   free(restored);restored=NULL;
   h[12]=1;h[32]=0;memset(h+24,0,8);
   CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,used,&size));
  }
  CHECK(ssx3_game_services_data_stream_open(data,packed,&buffer)&&ssx3_game_services_data_stream_capacity(data)==packed);
  CHECK(!ssx3_native_save_device_set_read_progress(device,NULL,NULL));
  CHECK(!ssx3_native_save_device_begin_data(device,name,SSX3_SAVE_STORE_DATA,signature,timed,packed,NULL,NULL));
  CHECK(!finish_write_stage(device)&&!wait_result(device,&result));
  CHECK(!result.native_error&&result.signature_valid&&result.payload_bytes==packed);
  state=(struct fixture_progress){.device=device,.expected=timed,.total=packed};
  CHECK(!ssx3_native_save_device_set_read_progress(device,progress,&state));
  CHECK(!ssx3_native_save_device_begin_data(device,name,SSX3_SAVE_LOAD_DATA,signature,buffer,packed,NULL,NULL));
  CHECK(!drive_read(device,&state,&result));
  CHECK(!state.bad&&state.delivered==packed&&!result.native_error&&result.signature_checked&&result.signature_valid&&
        result.payload_bytes==packed&&!memcmp(timed,buffer,packed));
  buffer[size+64+24]^=1;
  CHECK(ssx3_native_replay_file_timing_open(buffer,packed,&decoded,&restored,&base)==EBADMSG&&!decoded.steps&&!restored);
  buffer[size+64+24]^=1;
  size_t epoch=size+64+24+8;
  CHECK(buffer[epoch]==1&&!buffer[epoch+1]);
  buffer[epoch]=0;buffer[epoch+1]=1;
  CHECK(ssx3_native_replay_file_timing_open(buffer,packed,&decoded,&restored,&base)==EBADMSG&&!decoded.steps&&!restored);
  buffer[epoch]=1;buffer[epoch+1]=0;
  CHECK(!ssx3_native_replay_file_timing_open(buffer,packed,&decoded,&restored,&base)&&base==size&&!memcmp(restored,payload,size)&&
        decoded.count==track.count&&
        !memcmp(decoded.steps,track.steps,track.count*sizeof *track.steps));
  CHECK(decoded.checkpoint_count==(trial?10u:0u));
  if(trial){
   CHECK(!memcmp(buffer+size+64,"SSX3PT03",8));
   CHECK(!ssx3_replay_timing_layout(&decoded,40000));
   CHECK(ssx3_replay_timing_layout(&decoded,39999)==EILSEQ);
   CHECK(ssx3_replay_timing_layout(&decoded,40001)==EILSEQ);
   ++decoded.steps[59998].paused_ns;++decoded.steps[59999].paused_ns;
   CHECK(ssx3_replay_timing_layout(&decoded,40000)==EILSEQ);
   --decoded.steps[59998].paused_ns;--decoded.steps[59999].paused_ns;
   struct ssx3_replay_timing_stream torn=decoded;
   ++torn.checkpoints[5].tick;
   CHECK(ssx3_replay_timing_layout(&torn,40000)==EILSEQ);
   torn=decoded;
   ++torn.checkpoints[0].index;
   CHECK(ssx3_replay_timing_layout(&torn,40000)==EILSEQ);
   torn=decoded;torn.checkpoints[4].world=NULL;
   CHECK(ssx3_replay_timing_layout(&torn,40000)==EILSEQ);
   torn=decoded;torn.read_mask=1;
   CHECK(ssx3_replay_timing_layout(&torn,40000)==EBUSY);
   torn=decoded;torn.checkpoint_count=0;
   CHECK(ssx3_replay_timing_layout(&torn,40000)==ENODATA);
   unsigned groups=0,repeats=0,ends=0;
   struct ssx3_replay_timing_stream edge=decoded;
   struct ssx3_replay_timing_step pair[2]={decoded.steps[5998],decoded.steps[5999]};
   edge.steps=pair;edge.capacity=edge.count=2;edge.cursor=1;edge.checkpoint_count=1;edge.checkpoints[0].index=1;
   enum ssx3_replay_boundary boundary;
   unsigned selected=1;
   pair[0].legacy_tick=UINT32_MAX;pair[1].legacy_tick=0;
   CHECK(!ssx3_replay_timing_boundary(&edge,UINT32_MAX,&boundary)&&boundary==SSX3_REPLAY_ROW);
   CHECK(!ssx3_replay_timing_boundary(&edge,0,&boundary)&&boundary==SSX3_REPLAY_MORE);
   int required=0;
   CHECK(!ssx3_replay_timing_anchor(&edge,0,&required)&&required);
   CHECK(!ssx3_replay_timing_anchor(&edge,1,&required)&&!required);
   CHECK(ssx3_replay_timing_anchor(&edge,2,&required)==EINVAL);
   pair[1].legacy_tick=1;
   CHECK(ssx3_replay_timing_anchor(&edge,1,&required)==ENOTSUP);
   CHECK(!ssx3_replay_timing_boundary(&edge,UINT32_MAX,&boundary)&&boundary==SSX3_REPLAY_GAP);
   pair[1].legacy_tick=0;pair[1].roster=1;
   CHECK(!ssx3_replay_timing_anchor(&edge,1,&required)&&required);
   CHECK(!ssx3_replay_timing_boundary(&edge,UINT32_MAX,&boundary)&&boundary==SSX3_REPLAY_ROSTER);
   CHECK(!ssx3_replay_timing_transition(&edge,edge.checkpoints[0].tick,&selected)&&!selected);
   CHECK(ssx3_replay_timing_transition(&edge,edge.checkpoints[0].tick+1,&selected)==ENODATA);
   pair[1].legacy_tick=UINT32_MAX;
   CHECK(ssx3_replay_timing_boundary(&edge,UINT32_MAX,&boundary)==EILSEQ);
   pair[1].epoch++;
   CHECK(ssx3_replay_timing_boundary(&edge,UINT32_MAX,&boundary)==EILSEQ);
   pair[1].step=1;
   CHECK(!ssx3_replay_timing_boundary(&edge,UINT32_MAX,&boundary)&&boundary==SSX3_REPLAY_EPOCH);
   CHECK(!ssx3_replay_timing_transition(&edge,edge.checkpoints[0].tick,&selected)&&!selected);
   struct ssx3_replay_timing_stream crossing=edge;
   crossing.checkpoint_count=2;crossing.checkpoints[0].index=0;
   crossing.checkpoints[1].index=1;crossing.checkpoints[1].tick=crossing.checkpoints[0].tick+1u;
   CHECK(!ssx3_replay_timing_layout(&crossing,crossing.checkpoints[1].tick+1u));
   CHECK(!ssx3_replay_timing_anchor(&crossing,1,&required)&&required);
   struct ssx3_replay_timing_step restart[3]={pair[0],pair[1],pair[1]};
   restart[2].step++;restart[2].world_step++;
   struct ssx3_replay_timing_stream resumed=crossing;
   resumed.steps=restart;resumed.capacity=resumed.count=3;
   struct ssx3_replay_timing_stream tail=resumed;
   tail.cursor=0;tail.checkpoint_count=1;
   uint64_t group_epoch=restart[2].epoch,world=restart[2].world_step;
   CHECK(!ssx3_replay_timing_group(&tail,group_epoch,UINT32_MAX,2,world,2));
   CHECK(ssx3_replay_timing_group(&tail,group_epoch,UINT32_MAX,2,world,1)==EILSEQ);
   CHECK(ssx3_replay_timing_group(&tail,group_epoch,UINT32_MAX,2,world,0)==ESTALE);
   CHECK(ssx3_replay_timing_group(&tail,group_epoch,0,2,world,2)==ESTALE);
   CHECK(ssx3_replay_timing_group(&tail,group_epoch,UINT32_MAX,2,world-1,2)==ESTALE);
   tail.read_mask=1;
   CHECK(ssx3_replay_timing_group(&tail,group_epoch,UINT32_MAX,2,world,2)==EBUSY);
   tail.read_mask=0;tail.checkpoint_count=2;
   CHECK(ssx3_replay_timing_group(&tail,group_epoch,UINT32_MAX,2,world,2)==EILSEQ);
   tail.checkpoint_count=1;restart[2].paused_ns++;
   CHECK(ssx3_replay_timing_group(&tail,group_epoch,UINT32_MAX,2,world,2)==EILSEQ);
   restart[2].paused_ns--;
   CHECK(ssx3_replay_timing_anchor(&resumed,1,&required)==EILSEQ);
   CHECK(!ssx3_replay_timing_anchor(&resumed,2,&required)&&required);
   CHECK(ssx3_replay_timing_layout(&resumed,resumed.checkpoints[1].tick+1u)==EILSEQ);
   resumed.checkpoints[1].index=2;
   CHECK(!ssx3_replay_timing_layout(&resumed,resumed.checkpoints[1].tick+1u));
   restart[2].roster=2;
   CHECK(ssx3_replay_timing_group(&tail,group_epoch,UINT32_MAX,2,world,2)==EILSEQ);
   CHECK(ssx3_replay_timing_anchor(&resumed,2,&required)==EILSEQ);
   crossing.checkpoint_count=1;
   CHECK(ssx3_replay_timing_layout(&crossing,crossing.checkpoints[0].tick+2u)==ENODATA);
   edge.checkpoints[0].index=0;
   CHECK(ssx3_replay_timing_transition(&edge,edge.checkpoints[0].tick,&selected)==EILSEQ);
   CHECK(ssx3_replay_timing_capture(&track,UINT32_MAX,UINT64_MAX,UINT64_MAX,saved)==ESTALE);
   for(unsigned i=0;i<decoded.checkpoint_count;i++){
    const struct ssx3_replay_input_checkpoint *cp=decoded.checkpoints+i;
    struct ssx3_native_fixed_clock clock={0};
    size_t cursor=decoded.cursor;
    CHECK(ssx3_replay_timing_restore(&decoded,cp->tick,800,&clock,opened,&readers)==ENOTSUP);
    unsigned char *world_bytes=cp->world;
    world_bytes[cp->world_size-1]^=1;
    CHECK(ssx3_replay_timing_restore_world(&decoded,cp->tick,800,&clock,opened,&readers,&grid)==EBADMSG);
    CHECK(!grid.actors&&!clock.active&&!opened->version&&!readers.literal&&decoded.cursor==cursor);
    world_bytes[cp->world_size-1]^=1;
    if(i&1)CHECK(!ssx3_replay_timing_restore_position(&decoded,cp->tick,cp->elapsed_ns+800,&clock,opened,&readers,&grid));
    else CHECK(!ssx3_replay_timing_restore_world(&decoded,cp->tick,800,&clock,opened,&readers,&grid));
    CHECK(grid.world_step==clock.completed&&grid.count==1);
    if(!i){
     CHECK(grid.actors[0].source_class==18&&grid.bodies);
     grid.bodies[grid.body_size-1]^=1;
     CHECK(ssx3_grid_timing_open_bodies(&grid,NULL,&reopened)==EBADMSG&&!reopened.payload);
     grid.bodies[grid.body_size-1]^=1;
     CHECK(!ssx3_grid_timing_open_bodies(&grid,NULL,&reopened));
     ssx3_grid_timing_close(&grid);
     CHECK(reopened.bytes==bodies.bytes&&!memcmp(reopened.payload,bodies.payload,bodies.bytes));
     CHECK(!ssx3_replay_frame_close(&reopened));
    }else{
     CHECK(grid.actors[0].source_id==8&&grid.actors[0].contact_rate==90&&grid.actors[0].values[2]==(float)clock.completed);
     CHECK(ssx3_grid_timing_open_bodies(&grid,NULL,&reopened)==ENODATA);
     ssx3_grid_timing_close(&grid);
    }
    CHECK(decoded.cursor==6000*(i+1)&&clock.completed==decoded.cursor&&clock.pause_ns==800+cp->elapsed_ns);
    struct ssx3_native_fixed_clock playback=clock;
    struct ssx3_replay_timing_stream run=decoded;uint64_t due=0;
    if(run.cursor==run.count)CHECK(ssx3_replay_timing_deadline(&run,&playback,&due)==ENODATA);
    else {
     CHECK(!ssx3_replay_timing_deadline(&run,&playback,&due));
     CHECK(ssx3_replay_timing_finish(&run,&playback,due)==ENODATA&&run.cursor==decoded.cursor&&playback.completed==clock.completed);
     while(run.cursor<decoded.cursor+6000){
      const struct ssx3_replay_timing_step *current=run.steps+run.cursor;
      CHECK(!ssx3_replay_timing_boundary(&run,current->legacy_tick,&boundary)&&boundary==SSX3_REPLAY_MORE);
      CHECK(!ssx3_replay_timing_deadline(&run,&playback,&due));
      CHECK(due==800+(current->step*UINT64_C(1000000000)+89)/90);
      struct ssx3_native_fixed_clock display=playback;
      CHECK(!ssx3_native_fixed_clock_resume_at(&display,display.pause_ns));
      struct ssx3_native_present_time first,half;
      CHECK(!ssx3_native_fixed_clock_presentation(&display,display.last_ns,180,1,&first));
      CHECK(first.step==current->step-1&&first.slot==2*first.step&&first.next_ns<due&&first.alpha<0.000001f);
      CHECK(!ssx3_native_fixed_clock_presentation(&display,first.next_ns,180,1,&half));
      CHECK(half.step==first.step&&half.slot==first.slot+1&&half.next_ns==due&&half.alpha>=0.5f&&half.alpha<0.500001f);
      CHECK(ssx3_native_fixed_clock_presentation(&display,due,180,1,&half)==EAGAIN);
      for(unsigned j=0;j<6;j++){
       struct ssx3_replay_input_record words;
       CHECK(!ssx3_replay_timing_read_input(&run,j,j,&words));
       CHECK(words.first==(uint32_t)current->step+j&&words.second==UINT32_MAX-j);
      }
      CHECK(ssx3_replay_timing_boundary(&run,current->legacy_tick,&boundary)==EBUSY);
      CHECK(ssx3_replay_timing_finish(&run,&playback,due-1)==ESTALE&&run.read_mask==63);
      CHECK(!ssx3_replay_timing_finish(&run,&playback,due)&&playback.completed==current->step&&!run.read_mask);
      CHECK(!ssx3_replay_timing_boundary(&run,current->legacy_tick,&boundary));
      if(boundary==SSX3_REPLAY_MORE){++repeats;continue;}
      if(boundary==SSX3_REPLAY_END){CHECK(run.cursor==run.count);++ends;}
      else CHECK(boundary==SSX3_REPLAY_ROW);
      ++groups;
      display=playback;uint64_t next,at,debt,after;
      CHECK(!ssx3_native_fixed_clock_resume_at(&display,display.pause_ns));
      CHECK(!ssx3_native_fixed_clock_deadline(&display,&next));
      CHECK(!ssx3_replay_timing_row_time(&display,due-1,&at)&&at==due);
      CHECK(!ssx3_replay_timing_row_time(&display,next+1,&at)&&at==next-1);
      CHECK(!ssx3_native_fixed_clock_observe(&display,next+30000000,&debt)&&debt>1);
      CHECK(!ssx3_native_fixed_clock_pause_at(&display,at));
      CHECK(!ssx3_native_fixed_clock_pending(&display,&after)&&!after);
      CHECK(!ssx3_native_fixed_clock_resume_at(&display,at));
      CHECK(!ssx3_native_fixed_clock_pending(&display,&after)&&after==debt);
     }
    }
    ssx3_player_causal_replay_image_close(opened);
    CHECK(!ssx3_replay_literal_claim(readers.literal,5,5,&actions,clock.pause_ns,&loan));
    CHECK(loan.revision==clock.completed+1&&loan.controls.controls[0].pressed);
    CHECK(!ssx3_replay_literal_finish(readers.literal,&loan,1));
    CHECK(!ssx3_player_causal_replay_readers_close(&readers));
   }
   CHECK(groups==36000&&repeats==18000&&ends==1);
   fprintf(stderr,"NATIVE_REPLAY_LAYOUT_PASS ticks=40000 checkpoints=10 paired_epoch_and_truncation\n");
   fprintf(stderr,"NATIVE_REPLAY_BOUNDARY_PASS rows=%u extra=%u ends=%u\n",groups,repeats,ends);
   fprintf(stderr,"NATIVE_REPLAY_PRESENT_PASS intervals=54000 samples=108000 rate=180\n");
   fprintf(stderr,"NATIVE_REPLAY_CHECKPOINT_PASS bytes=%zu checkpoints=%u steps=%zu\n",packed,decoded.checkpoint_count,decoded.count);
  }
  ssx3_replay_timing_close(&decoded);free(restored);restored=NULL;free(timed);timed=NULL;
  CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,SSX3_REPLAY_MAX_BYTES-overhead,&size));
 }
 CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,SSX3_REPLAY_MIB-overhead,&size));
 uint32_t sum,tail=(uint32_t)(2*SSX3_REPLAY_MIB-overhead);
 memcpy(&sum,payload+size-4,4);
 memset(payload+size-8,0,SSX3_REPLAY_MIB);
 memcpy(payload+2*SSX3_REPLAY_MIB-8,&tail,4);
 memcpy(payload+2*SSX3_REPLAY_MIB-4,&sum,4);
 CHECK(!ssx3_native_replay_file_peek(payload,2*SSX3_REPLAY_MIB,&header));
 payload[size]=1;payload[size+1]=255;
 CHECK(ssx3_native_replay_file_peek(payload,2*SSX3_REPLAY_MIB,&header)==EILSEQ);
 {
  enum {frame_size=0x14000};
  memset(h,0,SSX3_REPLAY_MIB);
  memcpy(h,"SSX3RP01",8);h[12]=7;h[24]=h[28]=7;h[32]=1;h[52]=1;h[56]=2;
  size_t at=64;
  uint32_t frame[]={0x11111113,frame_size,0,0,0,0,0,0,0,0,0,frame_size,frame_size,0};
  for(unsigned i=0;i<6;i++){
   frame[2]=i;memcpy(h+at,frame,sizeof frame);at+=sizeof frame+frame_size;
  }
  size_t length=0;
  CHECK(!ssx3_replay_file_pack(h+64+sizeof frame,frame_size,&compressed,&length)&&length<frame_size);
  frame[0]=0x11111115;frame[2]=6;frame[11]=(uint32_t)length;frame[13]=1;
  size_t last=at;
  memcpy(h+at,frame,sizeof frame);at+=sizeof frame;
  memcpy(h+at,compressed,length);at+=length;
  uint32_t channels[]={0,1,8,8,0,7,0,1,0,0,0,0};
  memcpy(h+at,channels,sizeof channels);
  CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,at+sizeof channels,&size));
  CHECK(size>SSX3_REPLAY_LEGACY_BYTES&&!ssx3_native_replay_file_admit_extended(payload,size));
  memcpy(&sum,payload+size-4,4);
  memset(payload+size-8,0,2*SSX3_REPLAY_MIB-size);
  memcpy(payload+2*SSX3_REPLAY_MIB-8,&tail,4);
  memcpy(payload+2*SSX3_REPLAY_MIB-4,&sum,4);
  CHECK(!ssx3_native_replay_file_admit_extended(payload,2*SSX3_REPLAY_MIB));
  h[64+36]=1;
  CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,at+sizeof channels,&size));
  CHECK(ssx3_native_replay_file_admit_extended(payload,size)==EILSEQ);
  h[64+36]=0;
  h[32]=0;
  CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,at+sizeof channels,&size));
  CHECK(ssx3_native_replay_file_admit_extended(payload,size)==EILSEQ);
  h[32]=1;h[at+20]=0;
  CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,at+sizeof channels,&size));
  CHECK(!ssx3_native_replay_file_peek(payload,size,&header)&&header.humans==1);
  CHECK(ssx3_native_replay_file_admit_extended(payload,size)==EILSEQ);
  ++frame[11];memcpy(h+last,frame,sizeof frame);
  memcpy(h+at+1,channels,sizeof channels);
  CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,at+1+sizeof channels,&size));
  size_t written=0;
  CHECK(ssx3_scene_refpack_decode(h+last+sizeof frame,length+1,h+64+sizeof frame,frame_size,&written)==SSX3_SCENE_EXPAND_OK&&written==frame_size);
  CHECK(ssx3_native_replay_file_admit_extended(payload,size)==EILSEQ);
  --frame[11];memcpy(h+last,frame,sizeof frame);memcpy(h+at,channels,sizeof channels);
  CHECK(!ssx3_native_replay_file_seal(payload,SSX3_REPLAY_MAX_BYTES,at+sizeof channels,&size));
  CHECK(!ssx3_native_replay_file_admit_extended(payload,size));
 }
 CHECK(ssx3_game_services_data_stream_open(data,SSX3_REPLAY_LEGACY_BYTES,&buffer));
 CHECK(ssx3_game_services_data_stream_capacity(data)==SSX3_REPLAY_LEGACY_BYTES);
cleanup:
 if(device&&ssx3_native_save_device_busy(device)){
  int accepted=0;if(ssx3_native_save_device_cancel(device,&accepted)||ssx3_native_save_device_retire(device,&result))_Exit(1);
 }
 if(manager.context&&ssx3_native_save_manager_close(&manager))_Exit(1);
 if(device&&ssx3_native_save_device_close(&device))_Exit(1);
 if(ssx3_host_directory_valid(root)&&ssx3_host_close_handle(root)&&!error)error=__LINE__;
 ssx3_grid_timing_close(&grid);
 if(paths&&ssx3_grid_hidden_paths_close(paths))_Exit(1);
 if(actors.changes&&ssx3_grid_actor_process_close(&actors))_Exit(1);
 free(queues);free(intent);free(impact);
 if(ssx3_replay_frame_close(&reopened)||ssx3_replay_frame_close(&bodies))_Exit(1);
 ssx3_grid_timing_close(&inventory);
 if(loan.token)ssx3_replay_literal_finish(readers.literal,&loan,0);
 ssx3_player_causal_replay_readers_close(&readers);
 ssx3_player_causal_replay_image_close(saved);ssx3_player_causal_replay_image_close(opened);
 free(saved);free(opened);ssx3_native_action_close(&actions);
 ssx3_replay_timing_close(&decoded);ssx3_replay_timing_close(&track);free(restored);free(timed);
 ssx3_game_services_data_stream_close(data);free(data);free(payload);free(compressed);return error;
}
int ssx3_test_save_device(struct ssx3_native_file_channel *files)
{
 static const uint16_t profile[]={'A',0};
 static const unsigned char key[16]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
 enum { DATA_BYTES=0x11023 };
 struct ssx3_test_temp temp={0};char directory[13]={0};
 struct ssx3_native_save_device *device=NULL;
 struct ssx3_native_save_creation creation={0};
 struct ssx3_native_save_result result={0};
 struct fixture_progress state={0};
 unsigned char *input=NULL,*expected=NULL,*output=NULL;
 unsigned char suffix[20],digest[EVP_MAX_MD_SIZE],actual[20];unsigned digest_size=0;
 unsigned completions=0,count=0;int error=0,active=0,created=0;
 ssx3_native_save_directory_name(profile,directory);
 CHECK(!ssx3_test_temp_open(&temp));
 CHECK(!ssx3_native_save_device_open(&device,temp.root));CHECK(ssx3_native_save_device_mounted(device,0));
 CHECK(!ssx3_native_save_device_mounted(device,1));
 CHECK(!ssx3_native_save_device_set_signature_key(device,key));
 CHECK(!ssx3_native_save_device_create_profile(device,profile,&created)&&created);
 CHECK(!ssx3_native_save_device_enumerate(device,profile_seen,&count)&&count==1);
 count=0;CHECK(!ssx3_native_save_device_enumerate(device,profile_seen,&count)&&count==1);
 /* The source accepts a metadata Name line starting at UTF-16 unit zero. */
 static const unsigned char metadata[]={'N',0,'a',0,'m',0,'e',0,'=',0,'A',0,'\r',0,'\n',0};
 CHECK(!ssx3_test_save_write(temp.root,directory,"SaveMeta.xbx",0,metadata,sizeof metadata,SSX3_SAVE_REPLACE));
 count=0;CHECK(!ssx3_native_save_device_enumerate(device,profile_seen,&count)&&count==1);
 input=malloc(DATA_BYTES);expected=malloc(DATA_BYTES);output=malloc(DATA_BYTES);
 CHECK(input&&expected&&output);
 for(size_t i=0;i<DATA_BYTES;i++)input[i]=(unsigned char)(i*37u+(i>>8));
 memcpy(expected,input,DATA_BYTES);
 CHECK(!ssx3_native_save_device_begin_data(device,profile,SSX3_SAVE_STORE_DATA,suffix,input,DATA_BYTES,completed,&completions));active=1;
 memset(input,0,DATA_BYTES);CHECK(!finish_write_stage(device));CHECK(!wait_result(device,&result));active=0;
 CHECK(!result.native_error&&!result.short_io&&result.signature_checked&&result.signature_valid&&
       result.payload_bytes==DATA_BYTES&&result.header_bytes==20&&completions==1);
 CHECK(HMAC(EVP_sha1(),key,sizeof key,expected,DATA_BYTES,digest,&digest_size)&&digest_size==20);
 CHECK(!memcmp(suffix,digest,20));
 CHECK(!ssx3_test_save_read(temp.root,directory,"Data.ssx",DATA_BYTES,actual,20,0)&&!memcmp(actual,digest,20));
 state=(struct fixture_progress){.device=device,.expected=expected,.total=DATA_BYTES};
 CHECK(!ssx3_native_save_device_set_read_progress(device,progress,&state));
 CHECK(!ssx3_native_save_device_begin_data(device,profile,SSX3_SAVE_LOAD_DATA,suffix,output,DATA_BYTES,completed,&completions));active=1;
 CHECK(ssx3_native_save_device_retire(device,&result)==EBUSY);
 CHECK(!drive_read(device,&state,&result));active=0;
 CHECK(!state.bad&&state.reentry==EBUSY&&state.delivered==DATA_BYTES&&
       !memcmp(output,expected,DATA_BYTES)&&!result.native_error&&!result.progress_error&&
       result.signature_checked&&result.signature_valid&&completions==2);
 /* A real corrupt suffix remains a signature decline after genuine progress,
  * rather than an invented I/O failure or rolled-back callback delivery. */
 memcpy(actual,digest,20);actual[0]^=1;
 CHECK(!ssx3_test_save_write(temp.root,directory,"Data.ssx",DATA_BYTES,actual,20,SSX3_SAVE_OPEN_EXISTING));
 state=(struct fixture_progress){.device=device,.expected=expected,.total=DATA_BYTES};
 CHECK(!ssx3_native_save_device_begin_data(device,profile,SSX3_SAVE_LOAD_DATA,suffix,output,DATA_BYTES,completed,&completions));active=1;
 CHECK(!drive_read(device,&state,&result));active=0;
 CHECK(!state.bad&&state.delivered==DATA_BYTES&&!result.native_error&&!result.short_io&&
       !result.progress_error&&result.signature_checked&&!result.signature_valid&&completions==3);
 /* Cancellation while Source owns the first range must suppress later calls. */
 state=(struct fixture_progress){.device=device,.expected=expected,.total=DATA_BYTES};
 CHECK(!ssx3_native_save_device_begin_data(device,profile,SSX3_SAVE_LOAD_DATA,suffix,output,DATA_BYTES,completed,&completions));active=1;
 CHECK(!ssx3_native_save_device_admit_read(device,0xbb90));
 for(unsigned i=0;i<10000&&!state.calls;i++){
  int done=0;CHECK(!ssx3_native_save_device_poll(device,&done,&result));CHECK(!done);
  if(!state.calls){struct timespec pause={0,1000000};nanosleep(&pause,NULL);}
 }
 CHECK(state.calls==1);int accepted=0;CHECK(!ssx3_native_save_device_cancel(device,&accepted)&&accepted);
 CHECK(!ssx3_native_save_device_retire(device,&result));active=0;
 CHECK(state.calls==1&&completions==3&&result.consumer_cancelled&&!result.native_error&&result.payload_bytes>=state.delivered);
 CHECK(!ssx3_native_save_device_set_read_progress(device,NULL,NULL));
 /* A fatal owner can cancel a write while its real finalization is pending. */
 CHECK(!ssx3_native_save_device_begin_data(device,profile,SSX3_SAVE_STORE_DATA,suffix,expected,DATA_BYTES,completed,&completions));active=1;
 int staged=0,terminal=0;
 for(unsigned i=0;i<10000&&!staged;i++){
  CHECK(!ssx3_native_save_device_poll_write_stage(device,&staged,&terminal,&result));CHECK(!terminal);
  if(!staged){struct timespec pause={0,1000000};nanosleep(&pause,NULL);}
 }
 CHECK(staged);accepted=0;CHECK(!ssx3_native_save_device_cancel(device,&accepted)&&accepted);
 CHECK(!ssx3_native_save_device_retire(device,&result));active=0;
 CHECK(result.consumer_cancelled&&!result.native_error&&completions==3);
 CHECK(!ssx3_native_save_device_begin_image(device,profile,expected,23,completed,&completions));active=1;
 CHECK(!wait_result(device,&result));active=0;CHECK(!result.native_error&&!result.short_io&&result.payload_bytes==23&&completions==4);
 CHECK(!ssx3_native_save_device_delete_profile(device,profile));
 count=0;CHECK(!ssx3_native_save_device_enumerate(device,profile_seen,&count)&&!count);
 /* The creation owner loads the original mounted-image asset through the
  * actual file channel, then publishes only the actual completed image write. */
 CHECK(!ssx3_native_save_creation_begin(&creation,files,device,profile,2));
 int creation_done=0;
 for(unsigned i=0;i<10000&&!creation_done;i++){
  int pump_error=0;CHECK(ssx3_native_file_pump_actor(files,&pump_error)&&!pump_error);
  CHECK(!ssx3_native_save_creation_update(&creation,&creation_done));
  if(!creation_done){struct timespec pause={0,1000000};nanosleep(&pause,NULL);}
 }
 CHECK(creation_done&&creation.created&&!creation.result.native_error&&
  !creation.result.short_io&&!creation.result.consumer_cancelled&&creation.result.payload_bytes==4096);
 CHECK(!ssx3_native_save_creation_close(&creation));
 unsigned char actual_image[4096],image_digest[SHA256_DIGEST_LENGTH];
 CHECK(!ssx3_test_save_read(temp.root,directory,"SaveImage.xbx",0,actual_image,sizeof actual_image,1));
 static const unsigned char original_digest[32]={112,10,244,219,13,142,34,55,152,237,128,219,186,234,245,53,69,250,199,19,59,168,34,129,178,128,68,34,115,223,92,107};
 CHECK(SHA256(actual_image,sizeof actual_image,image_digest)&&!memcmp(image_digest,original_digest,32));
 CHECK(!ssx3_native_save_device_delete_profile(device,profile));
cleanup:
 if(creation.phase){
  int creation_done=0;
  int e=ssx3_native_save_creation_cancel(&creation);
  if(!e)e=ssx3_native_save_creation_update(&creation,&creation_done);
  if(e||!creation_done||ssx3_native_save_creation_close(&creation)){
   fprintf(stderr,"save fixture retained real image owner: %d\n",e);_Exit(1);
  }
 }

 if(active&&device){int accepted=0;
  int e=ssx3_native_save_device_cancel(device,&accepted);
  if(e||ssx3_native_save_device_retire(device,&result)){
   fprintf(stderr,"save fixture retained live worker: %d\n",e);_Exit(1);
  }
 }
 if(device){int e=ssx3_native_save_device_close(&device);
  if(e&&!error)error=__LINE__;
  if(device){fprintf(stderr,"save fixture retained live device: %d\n",e);_Exit(1);}
 }
 if(ssx3_test_temp_close(&temp)&&!error)error=__LINE__;
 free(input);free(expected);free(output);
 if(error)fprintf(stderr,"save device fixture failed at line %d\n",error);
 return error;
}

/* Actual concrete settings owner, real directory capability and title locale.
 * This fixture key belongs only to its temporary save directory. */
#include "services/saves/save_settings_context.h"
#include "services/saves/save_context_base.h"
#include "services/saves/autoload_context.h"
#include "frontend/ui/engine.h"
int ssx3_test_save_context(struct ssx3_native_file_channel *files,
 struct ssx3_game_services_owner *services)
{
 int error=0,locale_live=0;struct ssx3_test_temp temp={0};
 struct ssx3_ui_engine engine;ssx3_ui_engine_construct(&engine);
 struct ssx3_ui_locale locale;ssx3_ui_locale_construct(&locale);
 float initial[3]={0,0,0};const unsigned char key[16]={0x73,0x61,0x76,0x65,0x2d,0x66,0x69,0x78,0x74,0x75,0x72,0x65,0x2d,0x30,0x30,0x31};
 int32_t priority=1;
 struct ssx3_native_first_state_process process={.services=services,.files=files,
  .file_priority=&priority,.ui_object_initial=initial,.save_signature_key=key,.save_signature_key_bytes=16};
 struct ssx3_native_first_state frontend={.process=&process,.ui_engine=&engine};
 CHECK(!ssx3_test_temp_open(&temp));process.save_dir_fd=temp.root;
 /* A real constructor failure after device/manager admission must consume
  * both allocations despite the retained error, and preserve its diagnostic. */
 int native=0;
 CHECK(!ssx3_save_settings_context_construct(&frontend.save_settings_context,&frontend,&native)&&native==EINVAL);
 CHECK(frontend.save_settings_context&&process.save_context&&process.save_manager&&process.save_device);
 CHECK(ssx3_save_settings_context_close(&frontend.save_settings_context,&native));
 CHECK(!frontend.save_settings_context&&!process.save_context&&!process.save_manager&&!process.save_device&&process.save_close_error==EINVAL);
 process.save_close_error=0;
 locale_live=1;CHECK(ssx3_ui_locale_process_start(&locale,0,files,&priority,&native));
 CHECK(ssx3_ui_locale_enter_frontend(&locale,files,&priority,&native));process.locale=&locale;
 /* Real keyless directory/capacity admission, with refusal before signed
  * read/replay/write preparation or create effects. */
 process.save_signature_key=NULL;process.save_signature_key_bytes=0;
 CHECK(ssx3_save_settings_context_construct(&frontend.save_settings_context,&frontend,&native));
 struct ssx3_save_context_base *keyless=(struct ssx3_save_context_base *)ssx3_save_settings_context_ui(frontend.save_settings_context);
 CHECK(!ssx3_native_save_manager_start(keyless->manager));
 CHECK(keyless->manager->capacity_known[0]);
 CHECK(!ssx3_autoload_context_begin_read(keyless,SSX3_SAVE_MANAGER_SETTINGS,keyless->manager->name,0,&native)&&native==ENOKEY);
 CHECK(!keyless->record&&!keyless->io_active&&!ssx3_native_save_device_busy(process.save_device));
 CHECK(!ssx3_autoload_context_begin_read(keyless,SSX3_SAVE_MANAGER_REPLAY,keyless->manager->name,0,&native)&&native==ENOKEY);
 CHECK(!keyless->stream.branch_admitted&&!keyless->stream.bytes&&!keyless->replay_session);
 CHECK(!ssx3_autoload_context_begin_write(keyless,SSX3_SAVE_MANAGER_SETTINGS,0,&native)&&native==ENOKEY);
 CHECK(!keyless->prepared_write&&!keyless->io_active);
 struct ssx3_native_save_creation declined={0};
 CHECK(ssx3_native_save_creation_begin(&declined,files,process.save_device,keyless->manager->name,2)==ENOKEY);
 CHECK(!declined.phase);
 CHECK(!ssx3_test_empty_root(temp.root));
 CHECK(ssx3_save_settings_context_close(&frontend.save_settings_context,&native));
 CHECK(!process.save_context&&!process.save_manager&&!process.save_device);
 process.save_signature_key=key;process.save_signature_key_bytes=16;
 CHECK(ssx3_save_settings_context_construct(&frontend.save_settings_context,&frontend,&native));
 struct ssx3_save_context_base *base=(struct ssx3_save_context_base *)ssx3_save_settings_context_ui(frontend.save_settings_context);
 CHECK(base&&base==process.save_context&&base->manager==process.save_manager&&base->record_kind==2&&base->admission_phase==5);
 CHECK(base->manager->callbacks_installed&&base->manager->device==process.save_device);
 CHECK(!ssx3_native_save_manager_start(base->manager));
 CHECK(base->manager->capacity_known[0]&&base->manager->device_status[0]!=1);
 CHECK(ssx3_save_context_base_close_screens(base,&native));
 CHECK(!base->manager&&!process.save_manager&&!process.save_device);
 /* E19C0 recreates exactly the original no-device/default-callback owner;
  * it must not silently reinstall the constructor's device or callbacks. */
 CHECK(ssx3_save_context_ensure_manager(base,&native));
 CHECK(base->manager&&base->manager==process.save_manager&&!base->manager->device&&!base->manager->callbacks_installed);
 CHECK(ssx3_save_settings_context_close(&frontend.save_settings_context,&native));
 CHECK(!process.save_context&&!process.save_manager&&!process.save_device&&!process.save_close_error);
cleanup:
 if(frontend.save_settings_context){int ignored=0;ssx3_save_settings_context_close(&frontend.save_settings_context,&ignored);}
 if(locale_live){int ignored=0;ssx3_ui_locale_close(&locale,files,&ignored);}
 if(ssx3_test_temp_close(&temp)&&!error)error=__LINE__;return error;
}

int ssx3_test_local_storage(const char *media)
{
 static const uint16_t name[]={'A',0};
 struct ssx3_host_install host={.root=SSX3_HOST_CLOSED,.lock=SSX3_HOST_CLOSED,.saves=SSX3_HOST_CLOSED};
 struct ssx3_native_save_device *d=NULL;
 struct ssx3_native_save_result r={0};
 char slot[16]="A-",url[32768];
#ifndef _WIN32
 char path[]="/tmp/ssx3-local save-#%-XXXXXX";
 static const char prefix[]="file:///tmp/ssx3-local%20save-%23%25-";
#endif
 uint64_t needed=0;
 unsigned char data[8192]={0},readback[8192]={0},suffix[20],first=0;
 int error=0,created=0,accepted=0;
 CHECK(ssx3_native_save_available_blocks(4096,3)==0);
 CHECK(ssx3_native_save_available_blocks(4096,UINT64_C(1)<<33)==(UINT64_C(1)<<31));
 CHECK(ssx3_native_save_available_blocks(4096,UINT64_C(1)<<34)==(UINT64_C(1)<<32));
 CHECK(ssx3_native_save_available_blocks(UINT64_MAX,UINT64_MAX)==UINT64_MAX);
 CHECK(ssx3_native_save_local_blocks(4096,4194304,0)==257);
 CHECK(ssx3_native_save_local_blocks(4096,4194304,4194616)==513);
 CHECK(ssx3_native_save_local_blocks(65536,8192,8192)==12);
 CHECK(ssx3_native_save_local_blocks(4096,8192,0)==1);
 CHECK(ssx3_native_save_local_blocks(4096,8192,8504)==2);
#ifdef _WIN32
 CHECK(!ssx3_test_portable(&host,media)&&host.portable);
#else
 CHECK(mkdtemp(path)&&!setenv("XDG_DATA_HOME",path,1));
 CHECK(!ssx3_host_install_open(&host,media,0,0));
 CHECK(!host.portable&&!strncmp(path,host.home,strlen(path)));
#endif
 CHECK(!ssx3_native_save_device_open(&d,host.saves)&&ssx3_native_save_device_local(d));
 CHECK(!ssx3_native_save_device_require_integrity(d)&&ssx3_native_save_device_require_signature(d)==ENOKEY);
 CHECK(ssx3_native_save_device_folder_url(d,url,8)==ENAMETOOLONG);
 CHECK(!ssx3_native_save_device_folder_url(d,url,sizeof url));
#ifdef _WIN32
 CHECK(!strncmp(url,"file://",7)&&strstr(url,"/userdata/saves")&&!strpbrk(url," #"));
#else
 CHECK(!strncmp(url,prefix,sizeof prefix-1)&&strstr(url,"/SSX3/saves"));
#endif
 uint64_t unit,available;
 CHECK(!ssx3_native_save_device_capacity(d,&unit,&available));
 CHECK(!ssx3_native_save_device_write_blocks(d,name,sizeof data,&needed)&&needed==ssx3_native_save_local_blocks(unit,sizeof data,0));
 ssx3_native_save_directory_name(name,slot+2);
 CHECK(!ssx3_native_save_device_create_profile(d,name,&created)&&created);
 for(int i=1;i<=3;i++){
  data[0]=i;
  CHECK(!ssx3_native_save_device_create_profile(d,name,&created)&&!created);
  CHECK(!ssx3_native_save_device_write_blocks(d,name,sizeof data,&needed)&&needed==ssx3_native_save_local_blocks(unit,sizeof data,i==1?0:sizeof data+SSX3_SAVE_TRAILER_BYTES));
  CHECK(!ssx3_native_save_device_begin_data(d,name,SSX3_SAVE_STORE_DATA,suffix,data,sizeof data,NULL,NULL));
  CHECK(ssx3_native_save_device_folder_url(d,url,sizeof url)==EBUSY);
  CHECK(ssx3_native_save_device_write_blocks(d,name,sizeof data,&needed)==EBUSY);
  CHECK(!finish_write_stage(d)&&!wait_result(d,&r)&&!r.native_error&&r.signature_valid&&!memcmp(suffix,"SSN2",4));
 }
 CHECK(!ssx3_test_save_read(host.saves,slot,"Save.ss3x.bak2",0,&first,1,0)&&first==1);
 CHECK(!ssx3_native_save_device_begin_data(d,name,SSX3_SAVE_STORE_DATA,suffix,readback,sizeof readback,NULL,NULL));
 CHECK(ssx3_native_save_device_set_replays(d,1)==EBUSY);
 CHECK(!ssx3_native_save_device_cancel(d,&accepted)&&accepted);
 CHECK(!ssx3_native_save_device_retire(d,&r)&&r.consumer_cancelled);
 CHECK(!ssx3_native_save_device_set_replays(d,1));
 CHECK(!ssx3_native_save_device_folder_url(d,url,sizeof url)&&strstr(url,host.portable?"/userdata/replays":"/SSX3/replays"));
 CHECK(!ssx3_native_save_device_write_blocks(d,name,sizeof data,&needed)&&needed==ssx3_native_save_local_blocks(unit,sizeof data,0));
 CHECK(!ssx3_native_save_device_create_profile(d,name,&created)&&created);
 CHECK(!ssx3_native_save_device_begin_data(d,name,SSX3_SAVE_STORE_DATA,suffix,data,sizeof data,NULL,NULL));
 CHECK(!finish_write_stage(d)&&!wait_result(d,&r)&&!r.native_error&&r.signature_valid);
 CHECK(!ssx3_native_save_device_delete_profile(d,name));
 CHECK(!ssx3_native_save_device_set_replays(d,0));
 for(int corrupt=0;corrupt<2;corrupt++){
  if(corrupt){
   CHECK(!ssx3_test_save_write(host.saves,slot,"Save.ss3x",0,&first,1,SSX3_SAVE_OPEN_EXISTING));
   data[0]=first;
  }
  struct fixture_progress state={.device=d,.expected=data,.total=sizeof data};
  CHECK(!ssx3_native_save_device_set_read_progress(d,progress,&state));
  CHECK(!ssx3_native_save_device_begin_data(d,name,SSX3_SAVE_LOAD_DATA,suffix,readback,sizeof readback,NULL,NULL));
  CHECK(!drive_read(d,&state,&r)&&!state.bad&&!r.native_error&&r.signature_checked&&r.signature_valid==!corrupt);
  CHECK(!memcmp(readback,data,sizeof data));
  CHECK(!ssx3_native_save_device_set_read_progress(d,NULL,NULL));
 }
 CHECK(!ssx3_native_save_device_delete_profile(d,name));
 CHECK(!ssx3_test_recovered(host.saves,slot));
 {
  unsigned char legacy[sizeof data+20],meta[64],token[20];
  size_t meta_size=ssx3_native_save_metadata(name,0,meta,sizeof meta);
  CHECK(meta_size&&meta_size<=sizeof meta);
  memcpy(legacy,data,sizeof data);
  CHECK(!ssx3_native_save_local_signature(data,sizeof data,token));
  memcpy(legacy+sizeof data,token,20);
  CHECK(!ssx3_test_mkdir(host.saves,NULL,slot));
  CHECK(!ssx3_test_save_write(host.saves,slot,"SaveMeta.xbx",0,meta,meta_size,SSX3_SAVE_CREATE_NEW));
  CHECK(!ssx3_test_save_write(host.saves,slot,"Data.ssx",0,legacy,sizeof legacy,SSX3_SAVE_CREATE_NEW));
  struct ssx3_native_save_entry_files old={0},now={0};
  CHECK(!ssx3_native_save_device_inspect(d,slot,&old)&&!old.modern);
  CHECK(!ssx3_native_save_device_begin_data(d,name,SSX3_SAVE_LOAD_DATA,suffix,readback,sizeof readback,NULL,NULL));
  CHECK(!ssx3_native_save_device_admit_read(d,sizeof readback)&&!wait_result(d,&r));
  CHECK(r.legacy_port&&r.signature_valid&&!memcmp(readback,data,sizeof data)&&!memcmp(token,suffix,20));
  suffix[5]^=1;
  CHECK(!ssx3_native_save_device_begin_conversion(d,name,suffix,sizeof data));
  CHECK(!wait_result(d,&r)&&r.native_error==ESTALE&&!r.published);
  CHECK(!ssx3_native_save_device_inspect(d,slot,&now)&&!now.modern);
  CHECK(!ssx3_native_save_device_begin_conversion(d,name,token,sizeof data));
  CHECK(!wait_result(d,&r)&&!r.native_error&&r.published&&r.signature_valid&&r.header_bytes==SSX3_SAVE_TRAILER_BYTES);
  CHECK(!ssx3_native_save_device_inspect(d,slot,&now)&&now.modern&&now.last_write_time==old.last_write_time);
  CHECK(!ssx3_test_save_read(host.saves,slot,"Data.ssx",0,readback,sizeof readback,0)&&!memcmp(readback,data,sizeof data));
  CHECK(!ssx3_native_save_device_begin_conversion(d,name,token,sizeof data));
  CHECK(!wait_result(d,&r)&&r.native_error==EEXIST&&!r.published);
  CHECK(!ssx3_native_save_device_begin_data(d,name,SSX3_SAVE_LOAD_DATA,suffix,readback,sizeof readback,NULL,NULL));
  CHECK(!ssx3_native_save_device_admit_read(d,sizeof readback)&&!wait_result(d,&r)&&r.signature_valid&&!r.legacy_port);
  CHECK(!memcmp(readback,data,sizeof data)&&!memcmp(suffix,"SSN2",4));
  first=(unsigned char)(old.last_write_time^1u);
  CHECK(!ssx3_test_save_write(host.saves,slot,"Save.ss3x",sizeof data+16,&first,1,SSX3_SAVE_OPEN_EXISTING));
  CHECK(!ssx3_native_save_device_begin_data(d,name,SSX3_SAVE_LOAD_DATA,suffix,readback,sizeof readback,NULL,NULL));
  CHECK(!ssx3_native_save_device_admit_read(d,sizeof readback)&&!wait_result(d,&r)&&r.signature_checked&&!r.signature_valid);
  CHECK(!ssx3_native_save_device_delete_profile(d,name));
 }
 CHECK(host.autosave&&host.manual_slots==SSX3_MANUAL_SLOTS);
 {
  struct ssx3_native_save_manager manager={0};
  struct ssx3_save_context_base context={.manager=&manager};
  manager.device=d;manager.context=&context;manager.kind=SSX3_SAVE_MANAGER_PROFILE;
  static const uint16_t filter[]={'g','a','m','e',' ',0};
  uint16_t profile[]={'g','a','m','e','#','0','0',' ','A',0};
  for(unsigned n=SSX3_MANUAL_SLOTS;n;n--){
   profile[5]='0'+n/10;profile[6]='0'+n%10;
   CHECK(!ssx3_native_save_device_create_profile(d,profile,&created)&&created);
   CHECK(!ssx3_native_save_device_begin_data(d,profile,SSX3_SAVE_STORE_DATA,suffix,data,sizeof data,NULL,NULL));
   CHECK(!finish_write_stage(d)&&!wait_result(d,&r)&&r.published);
  }
  CHECK(!ssx3_native_save_device_create_profile(d,ssx3_autosave_name,&created)&&created);
  CHECK(!ssx3_native_save_device_begin_data(d,ssx3_autosave_name,SSX3_SAVE_STORE_DATA,suffix,data,sizeof data,NULL,NULL));
  CHECK(!finish_write_stage(d)&&!wait_result(d,&r)&&r.published);
  CHECK(!ssx3_native_save_manager_scan_filter(&manager,filter)&&manager.entry_count==SSX3_PROFILE_SLOTS);
  CHECK(ssx3_profile_page_count(&context)==6&&manager.entries[SSX3_AUTOSAVE_SLOT].present);
  for(unsigned n=0;n<SSX3_MANUAL_SLOTS;n++){
   context.profile_page=n/6;
   CHECK(ssx3_profile_slot(&context,n%6)==n);
   CHECK(manager.entries[n].name[5]=='0'+(n+1)/10&&manager.entries[n].name[6]=='0'+(n+1)%10);
   CHECK(ssx3_save_profile_label(manager.entries[n].name)[0]=='A');
  }
  CHECK(ssx3_profile_slot(&context,2)==SSX3_PROFILE_SLOTS);
  context.profile_loading=1;
  CHECK(ssx3_profile_slot(&context,2)==31&&ssx3_profile_slot(&context,3)==SSX3_PROFILE_SLOTS);
  context.profile_page=0;
  CHECK(ssx3_profile_slot(&context,0)==SSX3_AUTOSAVE_SLOT&&ssx3_profile_slot(&context,1)==0);
  manager.selected=SSX3_AUTOSAVE_SLOT;
  CHECK(ssx3_native_save_manager_dispatch(&manager,0x19)==EINVAL&&!manager.deletion_pending);
  uint16_t text[64];int native=0;
  manager.free_blocks[0]=65536;
  CHECK(ssx3_save_context_device_display(&context,0,text,64,&native)&&!native&&text[4]=='G'&&text[5]=='B');
  manager.free_blocks[0]=6;
  CHECK(ssx3_save_context_device_display(&context,0,text,64,&native)&&!native&&text[5]=='K'&&text[6]=='B');
 }
 {
  unsigned char meta[64];
  size_t bytes=ssx3_native_save_metadata(ssx3_autosave_name,0,meta,sizeof meta);
  CHECK(bytes&&bytes<=sizeof meta);
  CHECK(!ssx3_test_mkdir(host.saves,NULL,"duplicate"));
  CHECK(!ssx3_test_save_write(host.saves,"duplicate","SaveMeta.xbx",0,meta,bytes,SSX3_SAVE_CREATE_NEW));
  CHECK(!ssx3_native_save_device_begin_data(d,ssx3_autosave_name,SSX3_SAVE_LOAD_DATA,suffix,readback,sizeof readback,NULL,NULL));
  CHECK(!wait_result(d,&r)&&r.native_error==EEXIST&&!r.payload_bytes);
 }
 CHECK(!ssx3_native_save_device_close(&d));
cleanup:
 if(d){
  if(ssx3_native_save_device_busy(d)){ssx3_native_save_device_cancel(d,&accepted);ssx3_native_save_device_retire(d,&r);}
  ssx3_native_save_device_close(&d);
 }
 if(ssx3_host_install_close(&host)&&!error)error=__LINE__;
 return error;
}
