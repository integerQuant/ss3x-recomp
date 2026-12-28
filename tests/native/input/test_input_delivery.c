#include "../lifecycle/lifecycle_host.h"
#include "input/input_delivery.h"
#include "input/poll.h"
#include "physics/control/input.h"
#include "scripts/actions/codegen.h"
#include <stdio.h>
#include "input/sdl_input_queue.h"
#include "input/sdl_input_bridge.h"
#include "platform/common/condition.h"
#include <SDL.h>
#include "frontend/ui/input.h"
#include "input/control_snapshot.h"
#include "input/input_consumer.h"
#include "replay/replay_owner.h"
#include "replay/replay_timeline.h"
#include "replay/replay_timed_state.h"
#include "gameplay/session/owner.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "player/manager/manager.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#define INPUT_CHECK(x) do {if(!(x)){fprintf(stderr,"NATIVE_INPUT_SIGNAL_FAILURE line=%d: %s\n",__LINE__,#x);exit(1);}}while(0)
struct input_wake_check {
 pthread_mutex_t lock;pthread_cond_t changed;
 struct ssx3_native_input_owner *owner;
 unsigned sequence;
};
static void input_wake_post(void *context)
{
 struct input_wake_check *w=context;
 INPUT_CHECK(!pthread_mutex_lock(&w->lock));
 ++w->sequence;
 INPUT_CHECK(!pthread_cond_broadcast(&w->changed));
 INPUT_CHECK(!pthread_mutex_unlock(&w->lock));
}
static void *input_wake_lookup(void *context)
{
 struct input_wake_check *w=context;
 for(unsigned i=0;i<16;i++){
  ssx3_host_input_selection selection={0};int present=0,error=0;
  INPUT_CHECK(ssx3_native_input_owner_resolve_port(w->owner,i%4,&selection,&present,&error)==SSX3_HOST_INPUT_OK&&!error);
 }
 return NULL;
}
static void check_input_wake(void)
{
 ssx3_host_input_sdl *backend=NULL;ssx3_host_input *host=NULL;
 ssx3_host_input_sdl_config config={SSX3_HOST_INPUT_SDL_CONTROLLER,100};
 ssx3_host_input_callbacks callbacks;ssx3_host_input_config settings={4,0};
 INPUT_CHECK(!ssx3_host_input_sdl_create(&backend,&config));
 INPUT_CHECK(!ssx3_host_input_sdl_callbacks(backend,&callbacks));
 INPUT_CHECK(!ssx3_host_input_init(&host,&settings,&callbacks));
 for(unsigned pass=0;pass<2;pass++){
  struct input_wake_check w={0};struct ssx3_native_sdl_input_bridge *bridge=NULL;
  struct ssx3_native_input_signal signal={input_wake_post,&w};
  int error=0;pthread_t worker;
  INPUT_CHECK(!pthread_mutex_init(&w.lock,NULL)&&!ssx3_host_condition_init(&w.changed));
  INPUT_CHECK(ssx3_native_sdl_input_bridge_open(&bridge,host,backend,signal,&error));
  w.owner=ssx3_native_sdl_input_bridge_owner(bridge);
  int ready=1;
  INPUT_CHECK(!ssx3_native_input_owner_wait_capture(w.owner,0,&ready)&&!ready);
  Uint32 type=ssx3_native_sdl_input_bridge_event_type(bridge);
  INPUT_CHECK(!pthread_mutex_lock(&w.lock));
  INPUT_CHECK(!pthread_create(&worker,NULL,input_wake_lookup,&w));
  for(unsigned i=0;i<16;i++){
   struct timespec deadline;
   INPUT_CHECK(!ssx3_host_monotonic(&deadline));deadline.tv_sec+=2;
   while(w.sequence==i)INPUT_CHECK(!ssx3_host_condition_wait_until(&w.changed,&w.lock,&deadline));
   INPUT_CHECK(w.sequence==i+1&&SDL_HasEvent(type));
   INPUT_CHECK(!ssx3_native_input_owner_wait_capture(w.owner,(uint64_t)deadline.tv_sec*1000000000u+deadline.tv_nsec,&ready)&&!ready);
   INPUT_CHECK(!pthread_mutex_unlock(&w.lock));
   if(!i)INPUT_CHECK(!ssx3_native_sdl_input_bridge_close(&bridge,&error)&&error==EBUSY&&bridge);
   struct ssx3_native_controller_result result={0};
   INPUT_CHECK(ssx3_native_sdl_input_bridge_pump(bridge,NULL,0,&result));
   INPUT_CHECK(!pthread_mutex_lock(&w.lock));
  }
  INPUT_CHECK(!pthread_mutex_unlock(&w.lock));
  INPUT_CHECK(!pthread_join(worker,NULL)&&ssx3_native_input_owner_idle(w.owner));
  INPUT_CHECK(!SDL_HasEvent(type)&&ssx3_native_sdl_input_bridge_close(&bridge,&error)&&!bridge);
  INPUT_CHECK(!pthread_cond_destroy(&w.changed)&&!pthread_mutex_destroy(&w.lock));
 }
 INPUT_CHECK(!ssx3_host_input_destroy(&host)&&!ssx3_host_input_sdl_destroy(&backend));
 fprintf(stderr,"NATIVE_INPUT_SIGNAL_PASS 32_port_lookups_busy_close_and_reopen\n");
}
static void check_pad_timing(void)
{
 struct ssx3_native_pad_history h={0};
 struct ssx3_native_pad_window w;
 struct ssx3_native_controller_state s={0};
 struct ssx3_native_input_calibration c[24];ssx3_native_input_calibration_default(c);
 struct ssx3_native_game_controls controls={.count=24};
 struct ssx3_native_pad_cursor before={.token=1},down={0},up={0};
 INPUT_CHECK(!ssx3_native_pad_read(&h,1,10,&w));
 for(unsigned i=1;i<SSX3_INPUT_POLL_CAPACITY;i++)ssx3_native_pad_publish(&h,&s,i);
 s.digital[SSX3_INPUT_LEFT]=1;s.pressure[SSX3_INPUT_A]=255;s.pressure[SSX3_INPUT_LEFT_TRIGGER]=255;
 s.axis[SSX3_INPUT_LEFT_X]=32767;
 ssx3_native_pad_publish(&h,&s,128);
 s=(struct ssx3_native_controller_state){0};s.axis[SSX3_INPUT_LEFT_X]=-32768;
 ssx3_native_pad_publish(&h,&s,129);
 s.digital[SSX3_INPUT_START]=1;ssx3_native_pad_publish(&h,&s,130);
 INPUT_CHECK(!ssx3_native_pad_read(&h,0,2,&w));
 INPUT_CHECK(!ssx3_native_pad_read(&h,131,130,&w));
 INPUT_CHECK(ssx3_native_pad_read(&h,120,128,&w)&&w.last.end_ns==128&&w.polls==8&&!w.taps);
 INPUT_CHECK(w.last.state.pressure[SSX3_INPUT_LEFT_TRIGGER]==255&&w.last.state.axis[0]==32767);
 INPUT_CHECK(ssx3_native_pad_read(&h,120,129,&w)&&w.last.end_ns==129&&w.polls==9);
 INPUT_CHECK(w.taps==((1u<<SSX3_INPUT_LEFT)|(1u<<8))&&!w.last.state.digital[SSX3_INPUT_START]);
 INPUT_CHECK(!w.last.state.pressure[SSX3_INPUT_LEFT_TRIGGER]&&w.last.state.axis[0]==-32768);
 w.token=1;ssx3_native_pad_controls(&w,c,&before,&controls,&down);
 INPUT_CHECK(controls.controls[8].pressed&&controls.controls[8].active&&controls.controls[8].repeat);
 INPUT_CHECK(!controls.controls[16].value&&controls.controls[17].value==1.0f);
 INPUT_CHECK(ssx3_native_pad_read(&h,129,130,&w)&&w.polls==1&&!w.taps);
 w.token=1;ssx3_native_pad_controls(&w,c,&down,&controls,&up);
 INPUT_CHECK(!controls.controls[8].pressed&&!controls.controls[8].active&&controls.controls[8].released);
 INPUT_CHECK(controls.controls[SSX3_INPUT_START].pressed);
 INPUT_CHECK(ssx3_native_pad_read(&h,130,135,&w)&&!w.polls&&!w.taps);
 w.token=1;ssx3_native_pad_controls(&w,c,&up,&controls,&down);
 INPUT_CHECK(!controls.controls[8].released&&!controls.controls[SSX3_INPUT_START].pressed);
 INPUT_CHECK(controls.controls[SSX3_INPUT_START].active&&!controls.controls[SSX3_INPUT_START].repeat);
 INPUT_CHECK(ssx3_native_pad_read(&h,128,129,&w)&&!w.taps&&!w.last.state.pressure[0]);
 INPUT_CHECK(ssx3_native_pad_read(&h,0,129,&w)&&!w.taps);
 controls=(struct ssx3_native_game_controls){.count=24};
 w.token=2;ssx3_native_pad_controls(&w,c,&down,&controls,&up);
 INPUT_CHECK(!controls.controls[SSX3_INPUT_START].released);
}
#undef INPUT_CHECK
int ssx3_test_input_notifications(void)
{
 if(SDL_InitSubSystem(SDL_INIT_EVENTS))return 0;
 int ok=0,error=0;Uint32 type=SDL_RegisterEvents(2);
 if(type==(Uint32)-1)goto done;
 SDL_Event preserve[]={
  {.type=SDL_QUIT},
  {.window={.type=SDL_WINDOWEVENT,.windowID=9,.event=SDL_WINDOWEVENT_CLOSE}},
  {.type=SDL_CONTROLLERDEVICEADDED},{.type=SDL_JOYDEVICEREMOVED},
  {.key={.type=SDL_KEYDOWN,.windowID=9}},
  {.motion={.type=SDL_MOUSEMOTION,.windowID=7}},
  {.type=type+1}
 };
 for(size_t i=0;i<sizeof preserve/sizeof *preserve;i++)if(SDL_PushEvent(&preserve[i])!=1)goto done;
 SDL_Event mouse={.motion={.type=SDL_MOUSEMOTION,.windowID=9}};
 if(SDL_PushEvent(&mouse)!=1||ssx3_native_sdl_input_collect(0).motion||!SDL_HasEvent(SDL_MOUSEMOTION))goto done;
 SDL_Event events[256]={0};
 for(unsigned i=0;i<256;i++){
  static const Uint32 types[]={SDL_JOYAXISMOTION,SDL_JOYBUTTONUP,SDL_CONTROLLERAXISMOTION,SDL_CONTROLLERBUTTONUP,
   SDL_JOYHATMOTION,SDL_JOYBALLMOTION,SDL_CONTROLLERTOUCHPADMOTION,SDL_CONTROLLERSENSORUPDATE};
  events[i].type=types[i%8];
 }
 for(unsigned pass=0;pass<512;pass++){
  if(SDL_PeepEvents(events,256,SDL_ADDEVENT,0,0)!=256)goto done;
  struct ssx3_native_input_notifications n=ssx3_native_sdl_input_collect(9);
  if(n.joystick!=128||n.controller!=128||n.motion!=(pass==0)||n.retained!=7)goto done;
 }
 unsigned pushed=0;
 while(pushed<131072){
  int n=SDL_PeepEvents(events,256,SDL_ADDEVENT,0,0);
  if(n<=0)break;
  pushed+=(unsigned)n;
 }
 if(!pushed||!ssx3_native_sdl_input_notify(type,&error)||error)goto done;
 struct ssx3_native_input_notifications n=ssx3_native_sdl_input_collect(9);
 if(n.retained!=8||!n.joystick||!n.controller||n.joystick+n.controller>=pushed)goto done;
 if(SDL_PeepEvents(events,256,SDL_GETEVENT,SDL_FIRSTEVENT,SDL_LASTEVENT)!=8)goto done;
 for(unsigned i=0;i<7;i++)if(events[i].type!=preserve[i].type)goto done;
 if(events[1].window.event!=SDL_WINDOWEVENT_CLOSE||events[5].motion.windowID!=7||events[7].type!=type)goto done;
 check_input_wake();ok=1;
done:
 SDL_QuitSubSystem(SDL_INIT_EVENTS);return ok;
}
static int check_air_map(const struct ssx3_native_action_map *map,unsigned pro)
{
 static const unsigned buttons[2][4]={{14,11,15,9},{10,11,8,9}};
 static const unsigned order[2][16]={{255,0,1,5,2,4,7,10,3,6,8,11,9,12,13,14},
                                    {255,0,1,4,2,5,7,10,3,6,8,11,9,12,13,14}};
 struct ssx3_native_game_controls controls={.count=24};
 struct ssx3_native_ui_controller input={.actions=map,.controls=&controls};
 struct ssx3_replay_input_record packet;
 const struct ssx3_native_game_control down={.pressed=1,.active=1,.value=1};
 unsigned boost=pro?14:10;
 controls.controls[boost]=down;
 if(ssx3_player_input_encode(&input,0,&packet)||((packet.first>>14)&63)!=12)return 0;
 controls.controls[boost].pressed=0;
 if(ssx3_player_input_encode(&input,5,&packet)||((packet.first>>16)&255)!=255||!(packet.first&(1u<<14)))return 0;
 for(unsigned mask=0;mask<4;mask++)for(unsigned phase=0;phase<3;phase++){
  memset(controls.controls,0,sizeof controls.controls);
  for(unsigned side=0;side<2;side++)if(mask&(1u<<side)){
   struct ssx3_native_game_control *button=&controls.controls[13-side];
   if(phase==2)button->released=1;
   else {*button=down;button->pressed=phase==0;}
  }
  unsigned held=phase==2?0:mask;
  static const int modes[]={0,4,5};
  for(unsigned i=0;i<3;i++){
   int mode=modes[i];
   if(ssx3_player_input_encode(&input,mode,&packet)||((packet.first>>13)&1)!=(held!=0))return 0;
   if(mode!=5&&((packet.first>>(mode?14:18))&3)!=held)return 0;
   if(mode&&((packet.first>>16)&255)!=255)return 0;
  }
 }
 for(unsigned mask=0;mask<16;mask++)for(unsigned tweak=0;tweak<2;tweak++){
  memset(controls.controls,0,sizeof controls.controls);
  for(unsigned i=0;i<4;i++)if(mask&(1u<<i))controls.controls[buttons[pro][i]]=down;
  if(tweak)controls.controls[boost]=down;
  if(ssx3_player_input_encode(&input,0,&packet)||(packet.first&0xc2000u))return 0;
  for(int mode=4;mode<=5;mode++){
   if(ssx3_player_input_encode(&input,mode,&packet)||((packet.first>>16)&255)!=order[pro][mask]||
      (mode==4&&(packet.first&0xe000u))||
      (mode==5&&((packet.first>>14)&1)!=tweak))return 0;
  }
 }
 return 1;
}
int ssx3_test_air_controls(const char *path,unsigned pro)
{
 if(!path||pro>1)return 0;
 struct ssx3_native_action_map map={0};
 struct ssx3_action_parser *parser=calloc(1,sizeof *parser);
 void *data=NULL;int ok=0;size_t size=0;
 if(!parser||ssx3_test_input_file(path,1,SIZE_MAX,&data,&size))goto done;
 ssx3_action_parser_initialize(parser,data,(size_t)size);
 ok=ssx3_action_parse_program(parser)&&ssx3_action_compile_map(parser,&map,!pro)&&check_air_map(&map,pro);
done:
 ssx3_native_action_close(&map);free(parser);free(data);return ok;
}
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
 check_pad_timing();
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
static int packet_history(void)
{
 struct ssx3_replay_timing_stream s={0},decoded={0};
 struct ssx3_replay_timing_step row={.epoch=3,.step=1,.world_step=91,.legacy_tick=UINT32_MAX,.roster=1u|(6u<<3)};
 struct ssx3_replay_input_record input={UINT32_MAX,7},second={0,UINT32_MAX},out={0};
 void *bytes=NULL;size_t length=0;int ok=0;uint64_t ns;
 if(ssx3_replay_timing_cutoff(&row,&ns)||ns!=11111112||ssx3_replay_timing_begin(&s,&row))goto done;
 if(ssx3_replay_timing_begin(&s,&row)!=EBUSY||ssx3_replay_timing_record_input(&s,1,&second)!=EPROTO||
    ssx3_replay_timing_record_input(&s,0,&input)||ssx3_replay_timing_record_input(&s,0,&input)!=EALREADY||
    ssx3_replay_timing_commit(&s)!=ENODATA||s.count||ssx3_replay_timing_encode(&s,&bytes,&length)!=EBUSY)goto done;
 ssx3_replay_timing_cancel(&s);
 if(s.count||s.pending_active||s.written)goto done;
 for(unsigned i=0;i<260;i++){
  row.step=i+1;row.world_step=i+91;row.legacy_tick=UINT32_MAX+2u*i/3u;
  if(i==2){row.paused_ns=1000000000;if(ssx3_replay_timing_cutoff(&row,&ns)||ns!=1033333334)goto done;}
  if(ssx3_replay_timing_begin(&s,&row)||ssx3_replay_timing_record_input(&s,0,&input)||
     ssx3_replay_timing_record_input(&s,1,&second)||ssx3_replay_timing_commit(&s))goto done;
 }
 if(ssx3_replay_timing_begin(&s,&row)!=EILSEQ)goto done;
 row.epoch++;row.step=row.world_step=1;row.paused_ns=0;row.roster=1u|(1u<<3);
 if(ssx3_replay_timing_begin(&s,&row)!=EILSEQ)goto done;
 row.roster=0;
 for(unsigned i=0;i<6;i++)row.roster|=(6u-i)<<(3*i);
 if(ssx3_replay_timing_begin(&s,&row))goto done;
 for(unsigned i=0;i<6;i++)if(ssx3_replay_timing_record_input(&s,i,i&1?&input:&second))goto done;
 if(ssx3_replay_timing_commit(&s)||ssx3_replay_timing_encode(&s,&bytes,&length))goto done;
 if(ssx3_replay_timing_decode(bytes,length-1,&decoded)!=EILSEQ||decoded.steps)goto done;
 ((unsigned char *)bytes)[length-1]^=1;
 if(ssx3_replay_timing_decode(bytes,length,&decoded)!=EBADMSG||decoded.steps)goto done;
 ((unsigned char *)bytes)[length-1]^=1;
 if(ssx3_replay_timing_decode(bytes,length,&decoded)||decoded.count!=261||
    memcmp(decoded.steps,s.steps,s.count*sizeof *s.steps))goto done;
 struct ssx3_native_fixed_clock clock={0};
 if(ssx3_native_fixed_clock_start(&clock,100,90,1)||ssx3_native_fixed_clock_pause_at(&clock,22222323)||
    ssx3_native_fixed_clock_complete(&clock,2)||ssx3_replay_timing_seek(&decoded,3,3)||
    ssx3_replay_timing_deadline(&decoded,&clock,&ns)||ns!=1033333434||
    ssx3_replay_timing_read_input(&decoded,0,0,&out)||ssx3_replay_timing_read_input(&decoded,1,5,&out)||
    ssx3_replay_timing_finish(&decoded,&clock,ns)||clock.completed!=3||clock.origin_ns!=1000000100||
    ssx3_replay_timing_seek(&decoded,4,1)||ssx3_replay_timing_deadline(&decoded,&clock,&ns)!=EXDEV)goto done;
 if(ssx3_replay_timing_seek(&decoded,3,259)||ssx3_replay_timing_seek(&decoded,3,261)!=ENOENT||decoded.cursor!=258||
    ssx3_replay_timing_read_input(&decoded,0,1,&out)!=ESTALE||ssx3_replay_timing_read_input(&decoded,0,0,&out)||
    memcmp(&out,&input,sizeof out)||ssx3_replay_timing_advance(&decoded)!=ENODATA||
    ssx3_replay_timing_seek(&decoded,3,1)!=EBUSY||ssx3_replay_timing_truncate(&decoded,3,1)!=EBUSY)goto done;
 ssx3_replay_timing_rollback(&decoded);
 if(ssx3_replay_timing_read_input(&decoded,0,0,&out)||ssx3_replay_timing_read_input(&decoded,1,5,&out)||
    memcmp(&out,&second,sizeof out)||ssx3_replay_timing_advance(&decoded)||decoded.cursor!=259||
    ssx3_replay_timing_trim(&decoded,3,258)||decoded.cursor!=2||decoded.count!=4||
    ssx3_replay_timing_truncate(&decoded,3,259)||decoded.count!=2||decoded.cursor||
    ssx3_replay_timing_seek(&decoded,4,1)!=ENOENT)goto done;
 row.step=UINT64_MAX;if(ssx3_replay_timing_cutoff(&row,&ns)!=EOVERFLOW)goto done;
 ok=1;
done:
 free(bytes);ssx3_replay_timing_close(&s);ssx3_replay_timing_close(&decoded);return ok;
}
static int replay_skip_targets(void)
{
 struct ssx3_native_replay r={0};
 struct ssx3_replay_frame frames[5]={{0}};
 int32_t ticks[]={0,60,61,174,175};
 for(unsigned i=0;i<5;i++){
  frames[i].tick=ticks[i];
  ssx3_replay_frame_list_append(&r.frames.recorded,&frames[i]);
 }
 r.saved_frame=&frames[4];
 for(unsigned split=0;split<2;split++){
  for(unsigned i=0;i<4;i++)frames[i].timing=split?SSX3_FRAME_SPLIT:SSX3_FRAME_STANDARD;
  for(unsigned i=0;i<4;i++){
   r.reset_480=(uint32_t)ticks[i]+split;
   if(ssx3_native_replay_skip_target(&r,0)!=(i?&frames[i-1]:NULL)||
      ssx3_native_replay_skip_target(&r,1)!=(i<3?&frames[i+1]:NULL))return 0;
  }
  r.reset_480=110;
  if(ssx3_native_replay_skip_target(&r,0)!=&frames[2]||ssx3_native_replay_skip_target(&r,1)!=&frames[3])return 0;
 }
 return 1;
}
static int timed_results_stop(void)
{
 struct ssx3_native_gameplay_state *g=calloc(1,sizeof *g);
 struct ssx3_player_manager *m=calloc(1,sizeof *m);
 struct ssx3_replay_timed_state *o=calloc(1,sizeof *o);
 struct ssx3_native_replay replay={0};int ok=0;
 if(!g||!m||!o||ssx3_native_replay_construct(&replay))goto done;
 g->players=m;g->replay=&replay;
 g->schedule.active=1;g->schedule.row_active=1;
 o->domain=&m->domain_timing;o->domain->owner=&g->schedule;o->domain->playback=o;
 struct ssx3_replay_timed_state *boundary=NULL,*other=NULL;
 replay.timed_position=o;replay.state=1;replay.statistics_gate_60c=1;
 if(ssx3_replay_timed_request_stop(g,&boundary)!=ESTALE||o->stop_requested||boundary)goto done;
 o->domain->clock.paused=1;
 m->physics_since_legacy=1;m->physics_steps=o->step.step=599;m->tick=o->step.legacy_tick=400;
 o->boundary=SSX3_REPLAY_ROW;replay.reset_480=400;replay.reset_3c8=600;
 if(ssx3_replay_timed_request_stop(g,&boundary)||boundary!=o||!o->stop_requested||
    ssx3_replay_timed_request_stop(g,&other)!=EBUSY||other)goto done;
 ssx3_replay_timed_cancel_stop(g,&boundary);
 if(boundary||o->stop_requested||o->retire||replay.state!=1)goto done;
 if(ssx3_replay_timed_request_stop(g,&boundary)||boundary!=o||!o->stop_requested||o->retire||replay.state!=1||
    ssx3_replay_timed_frame(g)||!o->suffix_pending||o->retire||ssx3_replay_timed_request_stop(g,&boundary)||boundary!=o)goto done;
 m->physics_since_legacy=0;++m->tick;
 if(ssx3_replay_timed_suffix(g)||o->suffix_pending||!o->retire||replay.reset_480!=401||replay.state!=3)goto done;
 o->domain=NULL;
 if(ssx3_replay_timed_request_stop(g,&boundary)!=ESTALE||boundary!=o)goto done;
 g->schedule.active=0;m->domain_timing.owner=NULL;m->domain_timing.playback=NULL;
 if(ssx3_replay_timed_request_stop(g,&boundary)||boundary||!o->stop_requested)goto done;
 o->domain=&m->domain_timing;o->domain->owner=&g->schedule;o->domain->playback=o;
 o->retire=o->stop_requested=0;g->schedule.active=g->schedule.suspended=1;
 if(ssx3_replay_timed_request_stop(g,NULL)||ssx3_replay_timed_frame(g)||!o->retire||replay.reset_480!=401)goto done;
 ok=1;
done:
 replay.timed_position=NULL;
 if(replay.constructed&&ssx3_native_replay_close(&replay))ok=0;
 free(o);free(m);free(g);return ok;
}
static int timed_results_close(void)
{
 struct ssx3_native_replay replay={0};
 struct ssx3_replay_frame external={0};
 int ok=0;
 if(ssx3_native_replay_construct(&replay)||ssx3_native_replay_initialize_recording(&replay,1))goto done;
 for(unsigned pass=0;pass<2;pass++){
  struct ssx3_replay_frame *frame=replay.frames.available.first;
  struct ssx3_replay_timed_state *position=calloc(1,sizeof *position);
  replay.timed_position=position;
  if(!position||!frame||ssx3_replay_frame_bind_native(&position->loan,frame,frame->payload,frame->bytes)||
     ssx3_replay_frame_bind_native(&external,frame,frame->payload,frame->bytes))goto done;
  if(ssx3_native_replay_close(&replay)!=EBUSY||replay.timed_position!=position||frame->reference_borrowers!=2||
     ssx3_replay_frame_close(&external))goto done;
  if(pass?ssx3_native_replay_close(&replay):ssx3_native_replay_reset_recording(&replay,1))goto done;
  if(replay.timed_position||frame->reference_borrowers)goto done;
 }
 ok=1;
done:
 if(ssx3_replay_frame_close(&external))ok=0;
 if(replay.constructed&&ssx3_native_replay_close(&replay))ok=0;
 return ok;
}
static int connected_course_recording(struct ssx3_native_replay *r,uint64_t generation,unsigned challenge)
{
 struct ssx3_native_gameplay_state *g=calloc(1,sizeof *g);
 struct ssx3_player_manager *m=calloc(1,sizeof *m);
 struct ssx3_gameplay_actor_registry *a=calloc(1,sizeof *a);
 int ok=0;
 if(!g||!m||!a||r->physical_inputs.count!=2)goto done;
 const struct ssx3_replay_timing_step *last=&r->physical_inputs.steps[1];
 struct ssx3_replay_frame *pending=r->recording_pending;
 g->replay=r;g->players=m;g->actor_registry=a;
 g->state_service.previous=4;g->state_service.current=11;g->state_service.course_entry_stage=4;
 g->schedule.active=g->schedule.row_active=1;g->schedule.committed=last->step;
 a->actors.physics_completed=last->world_step;
 m->human_count=1;m->tick=last->legacy_tick;m->physics_steps=last->step;m->physics_since_legacy=2;
 m->domain_timing.owner=&g->schedule;m->domain_timing.clock.paused=1;
 m->physics_generation=m->domain_timing.generation=r->physical_generation=generation;
 m->physics_epoch=m->domain_timing.epoch=last->epoch;
 g->schedule.checkpoint_due=1;
 if(ssx3_native_replay_reset_course_recording(g)!=EBUSY||r->recording_pending!=pending)goto done;
 g->schedule.checkpoint_due=0;
 ++m->tick;
 if(ssx3_native_replay_reset_course_recording(g)!=ESTALE||r->recording_pending!=pending)goto done;
 --m->tick;
 if(challenge){
  g->state_service.current=4;g->state_service.course_entry_stage=0;
  if(challenge==2){
   if(ssx3_native_replay_frame(r,g)||!g->schedule.checkpoint_due||!g->schedule.recording_row)goto done;
   ++m->tick;m->physics_since_legacy=0;
   if(ssx3_native_replay_record_advance(g))goto done;
   g->schedule.suffix_complete=1;
  }
  if(ssx3_native_replay_reset_challenge_recording(g)||g->schedule.checkpoint_due)goto done;
 }else if(ssx3_native_replay_reset_course_recording(g))goto done;
 if(r->recording_pending||r->events||r->physical_inputs.count||r->physical_generation||
    r->state!=10||r->frames.available.count!=10||m->physics_steps!=g->schedule.committed||
    m->physics_since_legacy!=(challenge==2?0u:2u))goto done;
 if(challenge){
  if(ssx3_native_replay_start_recording(r)||r->state!=11||ssx3_native_replay_frame_admit90(r)||
     ssx3_native_replay_frame(r,g)||r->state!=12||ssx3_native_replay_frame_admit90(r)||
     ssx3_native_replay_frame(r,g)||r->state!=12||ssx3_native_replay_record_entry(r,1,1)||
     ssx3_native_replay_reset_recording(r,1))goto done;
 }
 ok=1;
done:
 free(a);free(m);free(g);return ok;
}

int ssx3_test_replay_input_origin(void)
{
 struct ssx3_native_replay replay={0};struct ssx3_replay_input_channel *channel=NULL,*second_channel=NULL;
 struct ssx3_native_replay_input_outcome outcome={0};
 const struct ssx3_replay_input_record live={UINT32_C(0x12345000),UINT32_C(0x34567890)};
 struct ssx3_replay_input_record packet=live;int ok=0;
 if(!packet_history()||!replay_skip_targets()||!timed_results_stop()||!timed_results_close()||ssx3_native_replay_construct(&replay)||ssx3_replay_input_history_acquire(&replay.input,&channel)||!channel)goto done;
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
 if(ssx3_native_replay_initialize_recording(&replay,1))goto done;
 struct ssx3_replay_frame *working=replay.frames.available.first;
 if(!working||ssx3_replay_frame_close(working)||
    ssx3_replay_frame_allocate(working,SSX3_REPLAY_TIMED_FRAME_CAPACITY))goto done;
 if(ssx3_native_replay_reset_recording(&replay,1)||working->capacity!=replay.frames.frame_capacity||
    replay.frames.available.count!=10||replay.frames.recorded.count||replay.timed_position||replay.timed_request)goto done;
 struct ssx3_replay_timing_stream *stream=&replay.physical_inputs;
 struct ssx3_replay_timing_step first={.epoch=7,.step=1,.world_step=9,.legacy_tick=11,.roster=1};
 if(ssx3_native_replay_record_entry(&replay,1,0)!=ENOTSUP||ssx3_native_replay_start_recording(&replay)||
    replay.state!=11||ssx3_native_replay_record_entry(&replay,1,1)!=ENOTSUP||
    ssx3_native_replay_frame(&replay,NULL)||replay.state!=12||
    ssx3_native_replay_record_entry(&replay,1,0)||replay.state!=12||
    ssx3_replay_input_record(channel,&replay,&live)||
    ssx3_native_replay_record_entry(&replay,1,1)!=ESTALE||replay.state!=12||channel->count!=1)goto done;
 if(ssx3_native_replay_reset_recording(&replay,2)||ssx3_native_replay_start_recording(&replay)||
    ssx3_native_replay_frame(&replay,NULL)||ssx3_native_replay_record_entry(&replay,2,1)!=ENODATA||
    ssx3_replay_input_history_acquire(&replay.input,&second_channel)||!second_channel||
    ssx3_native_replay_record_entry(&replay,2,0)||replay.state!=12||
    ssx3_native_replay_record_entry(&replay,2,1)||replay.state||replay.frames.recorded.count||
    ssx3_native_replay_record_entry(&replay,2,1)!=ENOTSUP)goto done;
 ssx3_replay_input_history_release(&replay.input,&second_channel);
 if(ssx3_native_replay_reset_recording(&replay,1)||ssx3_native_replay_start_recording(&replay)||
    ssx3_native_replay_frame(&replay,NULL)||ssx3_replay_timing_begin(stream,&first)||
    ssx3_native_replay_record_entry(&replay,1,1)!=EBUSY||replay.state!=12)goto done;
 ssx3_replay_timing_cancel(stream);
 if(ssx3_native_replay_record_entry(&replay,1,1)||replay.state||replay.reset_3c4||replay.reset_3c8||
    stream->count||stream->checkpoint_count||replay.frames.recorded.count||channel->count)goto done;
 if(ssx3_native_replay_record_begin(&replay,3)!=ESTALE||ssx3_replay_timing_begin(stream,&first)||
    ssx3_native_replay_record_begin(&replay,3))goto done;
 struct ssx3_replay_frame *pending=replay.recording_pending;
 if(!pending||!pending->flags||pending->bytes||pending->capacity!=SSX3_REPLAY_TIMED_FRAME_CAPACITY||
    !replay.events||ssx3_native_replay_frame_abort(&replay)!=EBUSY||
    ssx3_native_replay_close(&replay)!=EBUSY||ssx3_replay_timing_record_input(stream,0,&live)||
    ssx3_replay_timing_commit(stream)||ssx3_native_replay_reset_recording(&replay,1)!=EBUSY)goto done;
 ++first.step;++first.world_step;
 if(ssx3_replay_timing_begin(stream,&first)||ssx3_native_replay_record_begin(&replay,4)!=ESTALE||
    ssx3_native_replay_record_begin(&replay,3)||replay.recording_pending!=pending||
    ssx3_replay_timing_record_input(stream,0,&live)||ssx3_replay_timing_commit(stream)||stream->count!=2)goto done;
 if(ssx3_native_replay_frame_abort(&replay)||replay.recording_pending||replay.events||stream->count||
    replay.frames.available.count!=10||replay.frames.recorded.count||ssx3_native_replay_reset_recording(&replay,1))goto done;
 --first.step;--first.world_step;
 for(unsigned action=0;action<3;action++){
  if(ssx3_native_replay_start_recording(&replay)||ssx3_native_replay_frame(&replay,NULL)||
     ssx3_native_replay_record_entry(&replay,1,1))goto done;
  struct ssx3_replay_timing_step step=first;
  for(unsigned i=0;i<2;i++,step.step++,step.world_step++){
   if(ssx3_replay_timing_begin(stream,&step)||ssx3_native_replay_record_begin(&replay,3)||
      ssx3_replay_timing_record_input(stream,0,&live)||ssx3_replay_timing_commit(stream))goto done;
  }
  if(ssx3_native_replay_reset_recording(&replay,1)!=EBUSY||!connected_course_recording(&replay,3,action))goto done;
 }
 ok=1;
done:
 ssx3_replay_timing_cancel(&replay.physical_inputs);
 if(replay.events)ssx3_native_replay_frame_abort(&replay);
 ssx3_replay_input_history_release(&replay.input,&second_channel);
 ssx3_replay_input_history_release(&replay.input,&channel);
 if(replay.constructed&&ssx3_native_replay_close(&replay))ok=0;
 return ok;
}
