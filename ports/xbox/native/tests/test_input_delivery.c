#include "native_input_delivery.h"
#include "native_ui_input.h"
#include "native_control_snapshot.h"
#include "native_input_consumer.h"
#include "native_replay_owner.h"
#include <errno.h>
#include <string.h>
static int held_matches(const struct ssx3_native_game_controls *actual,const struct ssx3_native_game_controls *source)
{
 if(actual->count!=source->count)return 0;
 for(int i=0;i<actual->count;i++){
  struct ssx3_native_game_control expected=source->controls[i];expected.pressed=expected.released=expected.repeat=0;
  if(memcmp(&expected,&actual->controls[i],sizeof expected))return 0;
 }
 return 1;
}
static int transferred_rows(void)
{
 struct ssx3_native_input_delivery delivery={0};struct ssx3_native_input_backlog pending={0};
 struct ssx3_native_game_controls channels={.count=1};
 struct ssx3_native_ui_controller view={.controls=&channels,.source_port=2};
 int ok=0;uint64_t cancelled=0;if(ssx3_native_input_delivery_init(&delivery))return 0;
 channels.controls[0].pressed=1;
 if(ssx3_native_input_backlog_push(&pending,&view))goto done;
 channels.controls[0].pressed=0;channels.controls[0].released=1;
 if(ssx3_native_input_backlog_push(&pending,&view))goto done;
 ssx3_native_input_backlog_move(&delivery.backlog,&pending);
 if(pending.first||pending.last)goto done;
 view.source_port=1;if(ssx3_native_input_backlog_view(&delivery.backlog,&view)!=ESTALE)goto done;
 view.source_port=2;
 if(ssx3_native_input_backlog_view(&delivery.backlog,&view)||!view.controls->controls[0].pressed)goto done;
 if(ssx3_native_input_backlog_view(&delivery.backlog,&view)||!view.controls->controls[0].pressed)goto done;
 channels.controls[0].released=0;channels.controls[0].repeat=1;
 ssx3_native_input_backlog_read(&delivery.backlog,&channels);
 if(ssx3_native_input_backlog_view(&delivery.backlog,&view)||!view.controls->controls[0].released)goto done;
 ssx3_native_input_backlog_read(&delivery.backlog,NULL);
 if(ssx3_native_input_backlog_view(&delivery.backlog,&view)||!view.controls->controls[0].repeat)goto done;
 ssx3_native_input_backlog_read(&delivery.backlog,NULL);
 if(ssx3_native_input_backlog_view(&delivery.backlog,&view)!=ENODATA)goto done;
 view.controls=&channels;channels.controls[0].repeat=0;
 if(ssx3_native_input_backlog_push(&delivery.backlog,&view))goto done;
 channels.controls[0].change_age=7;
 ssx3_native_input_backlog_read(&delivery.backlog,&channels);
 if(delivery.backlog.first||delivery.backlog.last)goto done;
 if(ssx3_native_input_backlog_push(&delivery.backlog,&view))goto done;
 channels.controls[0].value=0.25f;
 ssx3_native_input_backlog_read(&delivery.backlog,&channels);
 if(!delivery.backlog.first||ssx3_native_input_delivery_retire(&delivery)!=EBUSY)goto done;
 cancelled=UINT64_MAX;
 if(ssx3_native_input_backlog_cancel(&delivery.backlog,&cancelled)!=EOVERFLOW||!delivery.backlog.first)goto done;
 cancelled=0;ok=1;
done:
 if(ssx3_native_input_backlog_cancel(&pending,&cancelled)||ssx3_native_input_backlog_cancel(&delivery.backlog,&cancelled)||cancelled!=1)ok=0;
 return !ssx3_native_input_delivery_retire(&delivery)&&!delivery.backlog.first&&!delivery.backlog.last&&ok;
}
int ssx3_test_input_delivery(void)
{
 if(!transferred_rows())return 0;
 int ok=0;struct ssx3_native_control_snapshot_owner *source=NULL;
 struct ssx3_native_control_snapshot *a=NULL,*b=NULL;
 struct ssx3_native_input_delivery delivery={0},other={0};
 struct ssx3_native_input_delivery_loan loan={0},second={0},rejected={0},stale={0};
 struct ssx3_native_game_controls channels[4]={0},view={0};
 const struct ssx3_native_game_controls *inputs[4]={&channels[0],&channels[1],&channels[2],&channels[3]};
 channels[0].count=2;
 channels[0].controls[0]=(struct ssx3_native_game_control){.value=0.75f,.pressed=1,.active=1,.repeat=1,.repeat_delay=12,.change_age=3};
 channels[0].controls[1]=(struct ssx3_native_game_control){.value=0.0f,.released=1,.repeat_delay=7,.change_age=1};
 channels[1]=channels[0];channels[1].controls[0].value=0.25f;
 if(ssx3_native_control_snapshot_owner_open(&source)||ssx3_native_input_delivery_init(&delivery)||ssx3_native_input_delivery_init(&other))goto done;
 if(ssx3_native_control_snapshot_owner_publish(source,inputs)||ssx3_native_control_snapshot_owner_borrow(source,&a))goto done;
 if(ssx3_native_input_delivery_begin(&delivery,a,0,&view,&loan)||loan.held||memcmp(&view,&channels[0],sizeof view))goto done;
 if(ssx3_native_input_delivery_begin(&delivery,a,1,&view,&rejected)!=EBUSY||rejected.snapshot)goto done;
 if(ssx3_native_input_delivery_finish(&delivery,&loan,0))goto done;
 if(ssx3_native_input_delivery_begin(&delivery,a,0,&view,&loan)||loan.held||!view.controls[0].pressed)goto done;
 stale=loan;if(ssx3_native_input_delivery_finish(&delivery,&loan,1))goto done;
 if(ssx3_native_input_delivery_begin(&delivery,a,0,&view,&loan)||!loan.held||!held_matches(&view,&channels[0]))goto done;
 if(ssx3_native_input_delivery_finish(&delivery,&stale,1)!=EINVAL)goto done;
 if(ssx3_native_input_delivery_finish(&delivery,&loan,1))goto done;
 if(ssx3_native_input_delivery_begin(&delivery,a,1,&view,&loan)||loan.held||view.controls[0].value!=0.25f||!view.controls[0].pressed)goto done;
 if(ssx3_native_input_delivery_finish(&delivery,&loan,1))goto done;
 if(ssx3_native_input_delivery_begin(&delivery,a,0,&view,&loan)||!loan.held||!held_matches(&view,&channels[0]))goto done;
 if(ssx3_native_input_delivery_finish(&delivery,&loan,1))goto done;
 if(ssx3_native_input_delivery_begin(&other,a,0,&view,&second)||second.held||!view.controls[0].pressed)goto done;
 if(ssx3_native_input_delivery_finish(&other,&second,1))goto done;
 if(!ssx3_native_control_snapshot_channel(a,0)->controls[0].pressed)goto done;
 if(ssx3_native_control_snapshot_owner_publish(source,inputs)||ssx3_native_control_snapshot_owner_borrow(source,&b))goto done;
 if(ssx3_native_input_delivery_begin(&delivery,b,0,&view,&loan)||loan.held||!view.controls[0].pressed)goto done;
 if(ssx3_native_input_delivery_retire(&delivery)!=EBUSY)goto done;
 if(ssx3_native_input_delivery_begin(&delivery,b,0,&view,&rejected)!=ECANCELED||rejected.snapshot)goto done;
 if(ssx3_native_input_delivery_finish(&delivery,&loan,1)||ssx3_native_input_delivery_retire(&delivery))goto done;
 if(ssx3_native_input_delivery_init(&delivery))goto done;
 if(ssx3_native_input_delivery_begin(&delivery,a,0,&view,&loan)||loan.held)goto done;
 if(ssx3_native_input_delivery_finish(&delivery,&stale,1)!=EINVAL)goto done;
 if(ssx3_native_input_delivery_finish(&delivery,&loan,1))goto done;
 if(ssx3_native_input_delivery_begin(&delivery,a,2,&view,&loan)||loan.held||view.count||view.controls[0].pressed)goto done;
 if(ssx3_native_control_snapshot_owner_close(&source))goto done;
 if(ssx3_native_input_delivery_finish(&delivery,&loan,1))goto done;
 if(ssx3_native_input_delivery_begin(&delivery,a,0,&view,&loan)||!loan.held||!held_matches(&view,&channels[0]))goto done;
 if(ssx3_native_input_delivery_finish(&delivery,&loan,1))goto done;
 ok=1;
done:
 if(rejected.snapshot&&ssx3_native_input_delivery_finish(&delivery,&rejected,0))ok=0;
 if(loan.snapshot&&ssx3_native_input_delivery_finish(&delivery,&loan,0))ok=0;
 if(second.snapshot&&ssx3_native_input_delivery_finish(&other,&second,0))ok=0;
 if(ssx3_native_input_delivery_retire(&delivery)||ssx3_native_input_delivery_retire(&other))ok=0;
 ssx3_native_control_snapshot_release(&a);ssx3_native_control_snapshot_release(&b);
 if(source&&ssx3_native_control_snapshot_owner_close(&source))ok=0;
 return ok;
}
int ssx3_test_replay_input_origin(void)
{
 struct ssx3_native_replay replay={0};struct ssx3_replay_input_channel *channel=NULL;
 struct ssx3_native_replay_input_outcome outcome={0};
 const struct ssx3_replay_input_record live={UINT32_C(0x12345000),UINT32_C(0x34567890)};
 struct ssx3_replay_input_record packet=live;int ok=0;
 if(ssx3_native_replay_construct(&replay)||ssx3_replay_input_history_acquire(&replay.input,&channel)||!channel)goto done;
 if(ssx3_native_replay_input_typed(&replay,channel,&packet,&outcome)||!outcome.source_selected||memcmp(&packet,&live,sizeof packet))goto done;
 if(ssx3_native_replay_frame_admit90(&replay))goto done;
 for(int state=0;state<=15;state++){
  replay.state=state;
  int expected=state==10||state==13||state==14||state==15?0:ENOTSUP;
  if(ssx3_native_replay_frame_admit90(&replay)!=expected||replay.state!=state)goto done;
 }
 replay.state=10;replay.reset_608=7;
 if(ssx3_native_replay_frame_admit90(&replay)!=ENOTSUP)goto done;
 replay.reset_608=0;replay.input_gate_602=replay.input_gate_601=1;replay.state=0;
 if(ssx3_native_replay_frame_admit90(&replay))goto done;
 replay.input_gate_601=0;if(ssx3_native_replay_frame_admit90(&replay)!=ENOTSUP)goto done;
 replay.input_gate_602=0;
 if(ssx3_native_replay_input_typed(&replay,channel,&packet,&outcome)||!outcome.source_selected||outcome.result||channel->count!=1)goto done;
 const int passthrough[]={10,11,12,14,15,3};
 for(unsigned i=0;i<sizeof passthrough/sizeof *passthrough;i++){
  replay.state=passthrough[i];packet=live;
  if(ssx3_native_replay_input_typed(&replay,channel,&packet,&outcome)||!outcome.source_selected||memcmp(&packet,&live,sizeof packet))goto done;
 }
 const int playback[]={1,2,4};
 for(unsigned i=0;i<sizeof playback/sizeof *playback;i++){
  int found=0;if(ssx3_replay_input_seek(channel,0,&found)||!found)goto done;
  replay.state=playback[i];packet=(struct ssx3_replay_input_record){0};
  if(ssx3_native_replay_input_typed(&replay,channel,&packet,&outcome)||outcome.source_selected||!outcome.result||
     (packet.first&UINT32_C(0xfffff000))!=live.first||packet.second!=live.second)goto done;
  packet=live;
  if(ssx3_native_replay_input_typed(&replay,channel,&packet,&outcome)||outcome.source_selected||outcome.result||packet.first||packet.second)goto done;
 }
 replay.state=0;replay.input_gate_601=1;packet=live;
 if(ssx3_native_replay_input_typed(&replay,channel,&packet,&outcome)||!outcome.source_selected||!outcome.result||channel->count!=1)goto done;
 int result=-1;replay.state=15;
 if(ssx3_native_replay_input(&replay,channel,&packet,&result)||result!=1||memcmp(&packet,&live,sizeof packet))goto done;
 ok=1;
done:
 ssx3_replay_input_history_release(&replay.input,&channel);
 if(replay.constructed&&ssx3_native_replay_close(&replay))ok=0;
 return ok;
}
