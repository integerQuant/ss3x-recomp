#include "input/decoded_input.h"
#include "replay/player_causal_replay.h"
#include "replay/replay_timing.h"
#include "input/input_delivery.h"
#include "frontend/ui/input.h"
#include "services/process/fixed_clock.h"
#define DI_CHECK(x) do {if(!(x)){fprintf(stderr,"DECODED_INPUT_FAILURE line=%d: %s\n",__LINE__,#x);exit(1);}} while(0)
static int decoded_fixture_register(void *context,struct ssx3_native_input_timeline **timeline,struct ssx3_native_input_reader *reader)
{
 int e=ssx3_native_input_timeline_register(context,reader);if(reader->token)*timeline=context;return e;
}
static void check_replay_checkpoint(struct ssx3_native_decoded_input *reader,struct ssx3_native_decoded_loan *live)
{
 struct ssx3_player_causal_replay_image *image=calloc(1,sizeof *image),*opened=calloc(1,sizeof *opened);
 DI_CHECK(image&&opened);
 uint64_t generation=live->generation;
 DI_CHECK(ssx3_native_decoded_input_replay_capture(reader,20,image->groups)==EBUSY);
 DI_CHECK(!ssx3_native_decoded_input_release(reader,live));
 DI_CHECK(!ssx3_native_decoded_input_replay_capture(reader,20,image->groups));
 DI_CHECK(image->groups[0].lead_ns==10&&image->groups[0].timeline.count==2&&image->groups[0].has_pending);
 image->version=1;image->roster_count=2;image->group_count=1;
 struct ssx3_native_action_map map={0};
 uint32_t offsets[SSX3_GAME_ACTION_COUNT],words[]={5u|(97u<<12)|(104u<<22),32u};
 for(unsigned i=0;i<SSX3_GAME_ACTION_COUNT;i++)offsets[i]=UINT32_MAX;
 offsets[0]=0;DI_CHECK(ssx3_native_action_decode(&map,words,2,offsets));
 for(unsigned i=0;i<2;i++){
  void *actions=NULL;struct ssx3_player_causal_replay_roster *r=image->roster+i;
  DI_CHECK(!ssx3_player_causal_replay_actions(&map,&actions,&r->actions_size));
  r->actions=actions;r->selection=(int32_t)i;
 }
 struct ssx3_native_input_backlog q={0};
 struct ssx3_native_ui_controller view={.actions=&map,.controls=image->groups[0].committed.channels};
 DI_CHECK(!ssx3_native_input_backlog_push(&q,&view));
 DI_CHECK(!ssx3_native_input_backlog_capture(&q,&view,image->roster));
 ssx3_native_input_backlog_read(&q,NULL);
 struct ssx3_player_causal_replay_roster *literal=image->roster+1;
 literal->group=SSX3_REPLAY_LITERAL_GROUP;literal->port=UINT32_MAX;
 literal->count=3;literal->rows=calloc(3,sizeof *literal->rows);DI_CHECK(literal->rows);
 literal->rows[0]=(struct ssx3_causal_replay_row){9,0,*view.controls};
 literal->rows[1]=(struct ssx3_causal_replay_row){11,1,image->groups[0].pending.channels[0]};
 DI_CHECK(ssx3_player_causal_replay_validate(image)==EILSEQ);
 literal->rows[1].revision=10;
 literal->rows[2]=(struct ssx3_causal_replay_row){11,1,*view.controls};
 struct ssx3_replay_timing_stream track={0},decoded={0};
 struct ssx3_replay_timing_step step={.epoch=1,.world_step=20,.step=1,.paused_ns=500,.roster=1|(2<<3)};
 struct ssx3_replay_input_record packet={7,8};
 for(unsigned i=0;i<3;i++){
  uint64_t end;DI_CHECK(!ssx3_replay_timing_cutoff(&step,&end));
  DI_CHECK(!ssx3_replay_timing_begin(&track,&step));
  for(unsigned j=0;j<2;j++)DI_CHECK(!ssx3_replay_timing_record_input(&track,j,&packet));
  DI_CHECK(!ssx3_replay_timing_commit(&track));
  DI_CHECK(ssx3_replay_timing_capture(&track,60*i,end-1,i+1,image)==EILSEQ);
  DI_CHECK(!ssx3_replay_timing_capture(&track,60*i,end+1,i+1,image));
  DI_CHECK(ssx3_replay_timing_capture(&track,60*i,end+1,i+1,image)==EEXIST);
  ++step.world_step;++step.step;++step.legacy_tick;
 }
 void *data=NULL;size_t bytes=0;
 DI_CHECK(!ssx3_replay_timing_encode(&track,&data,&bytes)&&!memcmp(data,"SSX3PT02",8));
 ((unsigned char *)data)[bytes-1]^=1;
 DI_CHECK(ssx3_replay_timing_decode(data,bytes,&decoded)==EBADMSG&&!decoded.count);
 ((unsigned char *)data)[bytes-1]^=1;
 DI_CHECK(!ssx3_replay_timing_decode(data,bytes,&decoded)&&decoded.checkpoint_count==3);
 free(data);
 struct ssx3_native_fixed_clock clock={0};struct ssx3_causal_replay_readers readers={0};
 DI_CHECK(ssx3_replay_timing_restore(&decoded,60,9,&clock,opened,&readers)==ERANGE);
 DI_CHECK(!clock.active&&!decoded.cursor&&!readers.group[0]&&!readers.literal&&!opened->roster[0].rows);
 DI_CHECK(!ssx3_replay_timing_restore(&decoded,60,200,&clock,opened,&readers));
 DI_CHECK(clock.completed==2&&clock.paused&&clock.origin_ns==700&&decoded.cursor==2);
 DI_CHECK(opened->roster[1].rows[1].revision==10&&opened->roster[1].rows[1].controls.controls[0].released);
 DI_CHECK(!ssx3_native_input_backlog_restore(&q,&view,opened->roster));
 DI_CHECK(!ssx3_native_input_backlog_view(&q,&view)&&view.controls->controls[0].pressed);
 ssx3_native_input_backlog_read(&q,NULL);DI_CHECK(!q.first);
 struct ssx3_native_decoded_loan loan={0};struct ssx3_native_decoded_input *copy=readers.group[0];
 DI_CHECK(ssx3_native_decoded_input_claim(copy,199,&loan)==EAGAIN);
 DI_CHECK(!ssx3_native_decoded_input_claim(copy,200,&loan)&&loan.generation!=generation);
 DI_CHECK(loan.snapshot->channels[0].controls[0].released&&loan.snapshot->sequence==1);
 DI_CHECK(!ssx3_native_decoded_input_commit(copy,&loan));
 DI_CHECK(ssx3_native_decoded_input_claim(copy,209,&loan)==EAGAIN);
 DI_CHECK(!ssx3_native_decoded_input_claim(copy,210,&loan)&&loan.snapshot->sequence==2);
 DI_CHECK(!loan.snapshot->channels[0].controls[0].released);
 DI_CHECK(!ssx3_native_decoded_input_commit(copy,&loan));
 struct ssx3_replay_literal_loan mission={0},prior;
 DI_CHECK(readers.literal);
 DI_CHECK(ssx3_replay_literal_claim(readers.literal,0,1,&map,200,&mission)==ESTALE);
 struct ssx3_native_action_map other={0};offsets[1]=0;
 DI_CHECK(ssx3_native_action_decode(&other,words,2,offsets));
 DI_CHECK(ssx3_replay_literal_claim(readers.literal,1,1,&other,200,&mission)==ESTALE);
 ssx3_native_action_close(&other);
 DI_CHECK(!ssx3_replay_literal_claim(readers.literal,1,1,&map,200,&mission));
 DI_CHECK(mission.revision==9&&mission.controls.controls[0].active&&!mission.controls.controls[0].pressed&&
          !mission.controls.controls[0].repeat);
 DI_CHECK(ssx3_player_causal_replay_readers_close(&readers)==EBUSY&&readers.group[0]==copy);
 DI_CHECK(!ssx3_replay_literal_finish(readers.literal,&mission,1));
 DI_CHECK(!ssx3_replay_literal_claim(readers.literal,1,1,&map,201,&mission));
 DI_CHECK(mission.revision==10&&mission.controls.controls[0].released);
 prior=mission;
 DI_CHECK(!ssx3_replay_literal_finish(readers.literal,&mission,0));
 DI_CHECK(!ssx3_replay_literal_claim(readers.literal,1,1,&map,201,&mission));
 DI_CHECK(ssx3_replay_literal_finish(readers.literal,&prior,1)==ESTALE);
 DI_CHECK(mission.revision==10&&mission.controls.controls[0].released);
 DI_CHECK(!ssx3_replay_literal_finish(readers.literal,&mission,1));
 DI_CHECK(ssx3_replay_literal_claim(readers.literal,1,1,&map,200,&mission)==ERANGE);
 DI_CHECK(!ssx3_replay_literal_claim(readers.literal,1,1,&map,201,&mission));
 DI_CHECK(mission.revision==11&&mission.controls.controls[0].pressed);
 DI_CHECK(!ssx3_replay_literal_finish(readers.literal,&mission,1));
 DI_CHECK(!ssx3_replay_literal_claim(readers.literal,1,1,&map,202,&mission));
 DI_CHECK(mission.revision==11&&!mission.controls.controls[0].pressed);
 DI_CHECK(!ssx3_replay_literal_finish(readers.literal,&mission,1));
 DI_CHECK(!ssx3_player_causal_replay_readers_close(&readers)&&!readers.literal);
 DI_CHECK(!ssx3_replay_timing_trim(&decoded,1,2)&&decoded.checkpoint_count==2&&decoded.checkpoints[0].index==0);
 DI_CHECK(!ssx3_replay_timing_truncate(&decoded,1,2)&&decoded.checkpoint_count==1);
 ssx3_replay_timing_forget(&decoded,60);DI_CHECK(!decoded.checkpoint_count);
 ssx3_replay_timing_close(&decoded);ssx3_replay_timing_close(&track);
 ssx3_player_causal_replay_image_close(image);ssx3_player_causal_replay_image_close(opened);
 free(image);free(opened);ssx3_native_action_close(&map);
 DI_CHECK(!ssx3_native_decoded_input_claim(reader,20,live)&&live->generation==generation);
}
static void check_decoded_seed(void)
{
 struct ssx3_native_input_timeline *timeline=NULL;struct ssx3_native_input_reader cursor={0};
 struct ssx3_native_decoded_input *reader=NULL;struct ssx3_native_decoded_loan loan={0};
 struct ssx3_native_input_calibration calibration[24];ssx3_native_input_calibration_default(calibration);
 DI_CHECK(!ssx3_native_input_timeline_open(&timeline));
 DI_CHECK(ssx3_native_input_timeline_register_at(timeline,1,&cursor)==ESTALE&&!cursor.token);
 struct ssx3_native_input_observation observation={.begin_ns=10,.end_ns=20};
 DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&observation));
 DI_CHECK(!ssx3_native_input_timeline_register_at(timeline,1,&cursor));
 DI_CHECK(!ssx3_native_decoded_input_adopt(&reader,timeline,&cursor,calibration));
 struct ssx3_native_decoded_snapshot seed={.begin_ns=10,.end_ns=20};
 seed.known[0]=1;seed.channels[0].count=24;
 seed.channels[0].controls[0]=(struct ssx3_native_game_control){.value=1.0f,.pressed=1,.active=1,.repeat=1,.repeat_delay=8,.change_age=3};
 DI_CHECK(!ssx3_native_decoded_input_seed_source(reader,&seed));
 DI_CHECK(ssx3_native_decoded_input_seed_source(reader,&seed)==EBUSY);
 DI_CHECK(ssx3_native_decoded_input_held(reader,19,&loan)==EAGAIN);
 DI_CHECK(!ssx3_native_decoded_input_held(reader,20,&loan));
 DI_CHECK(loan.snapshot->end_ns==20&&loan.snapshot->known[0]&&!loan.snapshot->known[1]);
 DI_CHECK(loan.snapshot->channels[0].controls[0].active&&!loan.snapshot->channels[0].controls[0].pressed&&!loan.snapshot->channels[0].controls[0].repeat);
 DI_CHECK(ssx3_native_decoded_input_close(&reader)==EBUSY);
 DI_CHECK(!ssx3_native_decoded_input_release(reader,&loan));
 observation=(struct ssx3_native_input_observation){.begin_ns=20,.end_ns=20};observation.result[0].sample_count=24;
 DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&observation));
 DI_CHECK(!ssx3_native_decoded_input_claim(reader,20,&loan));
 observation.end_ns=30;
 DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&observation));
 check_replay_checkpoint(reader,&loan);
 DI_CHECK(loan.snapshot->channels[0].controls[0].released&&!loan.snapshot->channels[0].controls[0].active);
 DI_CHECK(!ssx3_native_decoded_input_commit(reader,&loan));
 DI_CHECK(!ssx3_native_decoded_input_close(&reader)&&!reader);
 DI_CHECK(!ssx3_native_input_timeline_close(&timeline)&&!timeline);
}
static void check_queued_seed(void)
{
 struct ssx3_native_input_timeline *t=NULL;struct ssx3_native_input_reader r={0};
 struct ssx3_native_input_observation row={.begin_ns=10,.end_ns=20};
 DI_CHECK(!ssx3_native_input_timeline_open(&t));
 DI_CHECK(!ssx3_native_input_timeline_publish(t,&row));
 row.begin_ns=20;row.end_ns=30;DI_CHECK(!ssx3_native_input_timeline_publish(t,&row));
 DI_CHECK(ssx3_native_input_timeline_register_at(t,1,&r)==ESTALE&&!r.token);
 DI_CHECK(ssx3_native_input_timeline_register_after(t,1,10,21,&r)==ESTALE&&!r.token);
 DI_CHECK(!ssx3_native_input_timeline_register_after(t,1,10,20,&r));
 DI_CHECK(ssx3_native_input_timeline_claim(t,r,29,&row)==EAGAIN);
 DI_CHECK(!ssx3_native_input_timeline_claim(t,r,30,&row)&&row.sequence==1&&row.end_ns==30);
 DI_CHECK(!ssx3_native_input_timeline_ack(t,r,1));
 DI_CHECK(!ssx3_native_input_timeline_cancel(t,r));r=(struct ssx3_native_input_reader){0};
 for(unsigned i=2;i<=SSX3_NATIVE_INPUT_TIMELINE_CAPACITY;i++)DI_CHECK(!ssx3_native_input_timeline_publish(t,&row));
 DI_CHECK(ssx3_native_input_timeline_register_after(t,1,10,20,&r)==ESTALE&&!r.token);
 DI_CHECK(!ssx3_native_input_timeline_close(&t));
}
static void check_decoded_input(void)
{
 check_queued_seed();
 check_decoded_seed();
 struct ssx3_native_input_timeline *timeline=NULL;struct ssx3_native_input_reader cursor={0};
 struct ssx3_native_decoded_input *reader=NULL;struct ssx3_native_decoded_loan loan={0},stale={0};
 struct ssx3_native_input_calibration calibration[24];ssx3_native_input_calibration_default(calibration);
 DI_CHECK(!ssx3_native_input_timeline_open(&timeline));
 struct ssx3_native_input_reader slots[8]={0};
 for(unsigned i=0;i<8;i++)DI_CHECK(!ssx3_native_input_timeline_register(timeline,&slots[i]));
 DI_CHECK(ssx3_native_decoded_input_open(&reader,calibration,decoded_fixture_register,timeline)==ENOSPC&&!reader);
 for(unsigned i=0;i<8;i++)DI_CHECK(!ssx3_native_input_timeline_cancel(timeline,slots[i]));
 DI_CHECK(!ssx3_native_decoded_input_open(&reader,calibration,decoded_fixture_register,timeline));
 DI_CHECK(ssx3_native_input_timeline_close(&timeline)==EBUSY&&timeline);
 DI_CHECK(!ssx3_native_decoded_input_close(&reader)&&!reader);
 DI_CHECK(!ssx3_native_input_timeline_register(timeline,&cursor));
 DI_CHECK(!ssx3_native_decoded_input_adopt(&reader,timeline,&cursor,calibration)&&!cursor.token);
 DI_CHECK(ssx3_native_decoded_input_held(reader,UINT64_MAX,&loan)==ENODATA);
 struct ssx3_native_input_observation input={.begin_ns=10,.end_ns=20};
 input.result[0].sample_count=24;input.state[0].digital[0]=1;
 for(unsigned i=0;i<4;i++){
  input.begin_ns=10+i*10;input.end_ns=20+i*10;DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&input));
  DI_CHECK(ssx3_native_decoded_input_claim(reader,input.end_ns-1,&loan)==EAGAIN);
  DI_CHECK(!ssx3_native_decoded_input_claim(reader,input.end_ns,&loan));
  const struct ssx3_native_decoded_snapshot *view=NULL;
  DI_CHECK(!ssx3_native_decoded_input_view(reader,&loan,&view)&&view==loan.snapshot);
  DI_CHECK(loan.snapshot->known[0]&&!loan.snapshot->known[1]);
  if(i==3)DI_CHECK(loan.snapshot->channels[0].controls[0].pressed);
  stale=loan;DI_CHECK(!ssx3_native_decoded_input_release(reader,&loan));
  view=NULL;DI_CHECK(ssx3_native_decoded_input_view(reader,&stale,&view)==EINVAL&&!view);
  DI_CHECK(ssx3_native_decoded_input_commit(reader,&stale)==EINVAL);
  DI_CHECK(!ssx3_native_decoded_input_claim(reader,input.end_ns,&loan));
  DI_CHECK(ssx3_native_decoded_input_close(&reader)==EBUSY&&reader);
  DI_CHECK(!ssx3_native_decoded_input_commit(reader,&loan));
 }
 DI_CHECK(ssx3_native_decoded_input_held(reader,49,&loan)==EAGAIN);
 DI_CHECK(!ssx3_native_decoded_input_held(reader,50,&loan));
 DI_CHECK(loan.snapshot->channels[0].controls[0].active&&!loan.snapshot->channels[0].controls[0].pressed&&!loan.snapshot->channels[0].controls[0].repeat);
 DI_CHECK(ssx3_native_decoded_input_close(&reader)==EBUSY);DI_CHECK(!ssx3_native_decoded_input_release(reader,&loan));
 input.begin_ns=50;input.end_ns=60;input.result[0].sample_count=0;input.state[0].digital[0]=0;
 DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&input));DI_CHECK(!ssx3_native_decoded_input_claim(reader,60,&loan));
 DI_CHECK(!loan.snapshot->known[0]&&loan.snapshot->channels[0].count==0&&!loan.snapshot->channels[0].controls[0].released);
 DI_CHECK(!ssx3_native_decoded_input_commit(reader,&loan));DI_CHECK(ssx3_native_decoded_input_held(reader,59,&loan)==EAGAIN);DI_CHECK(!ssx3_native_decoded_input_held(reader,60,&loan));
 DI_CHECK(!loan.snapshot->known[0]);DI_CHECK(!ssx3_native_decoded_input_release(reader,&loan));
 input.result[0].sample_count=24;input.state[0].digital[0]=1;
 for(unsigned i=0;i<4;i++){input.begin_ns=60+i*10;input.end_ns=70+i*10;DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&input));}
 for(unsigned i=0;i<4;i++){
  DI_CHECK(!ssx3_native_decoded_input_claim(reader,100,&loan));
  DI_CHECK(loan.snapshot->end_ns==70+i*10&&loan.snapshot->channels[0].count==24&&loan.snapshot->channels[0].controls[0].pressed==(i==3)&&!loan.snapshot->channels[0].controls[0].released);
  DI_CHECK(!ssx3_native_decoded_input_commit(reader,&loan));
 }
 DI_CHECK(!ssx3_native_decoded_input_held(reader,100,&loan));
 DI_CHECK(!loan.snapshot->channels[0].controls[0].pressed&&!loan.snapshot->channels[0].controls[0].released);DI_CHECK(!ssx3_native_decoded_input_release(reader,&loan));
 input.state[0].digital[0]=0;
 for(unsigned i=0;i<4;i++){input.begin_ns=100+i*10;input.end_ns=110+i*10;DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&input));}
 for(unsigned i=0;i<4;i++){
  DI_CHECK(!ssx3_native_decoded_input_claim(reader,140,&loan));
  DI_CHECK(loan.snapshot->end_ns==110+i*10&&loan.snapshot->channels[0].controls[0].released==(i==3));
  DI_CHECK(!ssx3_native_decoded_input_commit(reader,&loan));
 }
 DI_CHECK(!ssx3_native_decoded_input_held(reader,140,&loan));
 DI_CHECK(!loan.snapshot->channels[0].controls[0].active&&!loan.snapshot->channels[0].controls[0].released);
 DI_CHECK(!ssx3_native_decoded_input_release(reader,&loan));
 input.begin_ns=140;input.end_ns=150;input.result[3].sample_count=25;
 DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&input));DI_CHECK(ssx3_native_decoded_input_claim(reader,150,&loan)==EINVAL);
 DI_CHECK(ssx3_native_decoded_input_status(reader)==EINVAL);DI_CHECK(ssx3_native_decoded_input_cancel(&reader)==EINVAL&&!reader);
 DI_CHECK(!ssx3_native_input_timeline_register(timeline,&cursor));
 DI_CHECK(!ssx3_native_decoded_input_adopt(&reader,timeline,&cursor,calibration));
 input.begin_ns=150;input.end_ns=160;input.result[3].sample_count=0;
 DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&input));DI_CHECK(!ssx3_native_decoded_input_claim(reader,160,&loan));
 DI_CHECK(ssx3_native_decoded_input_cancel(&reader)==EBUSY&&reader);
 const struct ssx3_native_decoded_snapshot *view=NULL;
 DI_CHECK(!ssx3_native_decoded_input_view(reader,&loan,&view)&&view==loan.snapshot);
 DI_CHECK(ssx3_native_decoded_input_commit(reader,&loan)==ECANCELED);
 DI_CHECK(!ssx3_native_decoded_input_release(reader,&loan));
 DI_CHECK(ssx3_native_decoded_input_claim(reader,160,&loan)==ECANCELED);
 DI_CHECK(ssx3_native_decoded_input_held(reader,160,&loan)==ECANCELED);
 DI_CHECK(!ssx3_native_decoded_input_cancel(&reader)&&!reader);
 DI_CHECK(!ssx3_native_input_timeline_register(timeline,&cursor));
 DI_CHECK(!ssx3_native_decoded_input_adopt(&reader,timeline,&cursor,calibration));
 input.begin_ns=160;input.end_ns=170;
 DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&input));DI_CHECK(!ssx3_native_decoded_input_claim(reader,170,&loan));
 DI_CHECK(!ssx3_native_decoded_input_commit(reader,&loan));DI_CHECK(!ssx3_native_decoded_input_held(reader,170,&loan));
 DI_CHECK(ssx3_native_decoded_input_cancel(&reader)==EBUSY&&reader);
 view=NULL;DI_CHECK(!ssx3_native_decoded_input_view(reader,&loan,&view)&&view==loan.snapshot);
 DI_CHECK(!ssx3_native_decoded_input_release(reader,&loan));DI_CHECK(!ssx3_native_decoded_input_cancel(&reader)&&!reader);
 DI_CHECK(!ssx3_native_input_timeline_close(&timeline)&&!timeline);
 fprintf(stderr,"NATIVE_DECODED_INPUT_PASS staged_loans_unknown_cutoff\n");
}
static void check_paused_input_seed(void)
{
 struct ssx3_native_input_timeline *timeline=NULL;struct ssx3_native_input_reader cursor={0};
 struct ssx3_native_decoded_input *reader=NULL;struct ssx3_native_decoded_loan loan={0};
 struct ssx3_native_input_calibration calibration[24];ssx3_native_input_calibration_default(calibration);
 DI_CHECK(!ssx3_native_input_timeline_open(&timeline));
 DI_CHECK(!ssx3_native_input_timeline_register(timeline,&cursor));
 DI_CHECK(!ssx3_native_decoded_input_adopt(&reader,timeline,&cursor,calibration));
 struct ssx3_native_input_observation observation={.begin_ns=0,.end_ns=10};
 DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&observation));
 observation.begin_ns=10;observation.end_ns=20;DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&observation));
 observation.begin_ns=20;observation.result[0].sample_count=24;DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&observation));
 struct ssx3_native_decoded_snapshot seed={.sequence=1,.begin_ns=10,.end_ns=20};
 seed.known[0]=1;seed.channels[0].count=24;
 seed.channels[0].controls[0]=(struct ssx3_native_game_control){.value=1.0f,.pressed=1,.active=1,.repeat=1,.repeat_delay=8,.change_age=3};
 DI_CHECK(!ssx3_native_decoded_input_quiescent(reader,9));
 DI_CHECK(ssx3_native_decoded_input_quiescent(reader,10)==EBUSY);
 DI_CHECK(!ssx3_native_decoded_input_rebase_source(reader,&seed));
 DI_CHECK(!ssx3_native_decoded_input_rebase_source(reader,&seed));
 DI_CHECK(!ssx3_native_decoded_input_quiescent(reader,19));
 DI_CHECK(ssx3_native_decoded_input_quiescent(reader,20)==EBUSY);
 DI_CHECK(!ssx3_native_decoded_input_held(reader,20,&loan));
 DI_CHECK(loan.snapshot->sequence==1&&loan.snapshot->channels[0].controls[0].active&&
  !loan.snapshot->channels[0].controls[0].pressed&&!loan.snapshot->channels[0].controls[0].repeat);
 DI_CHECK(!ssx3_native_decoded_input_release(reader,&loan));
 DI_CHECK(!ssx3_native_decoded_input_claim(reader,20,&loan));
 DI_CHECK(loan.sequence==2&&loan.snapshot->channels[0].controls[0].released);
 DI_CHECK(!ssx3_native_decoded_input_commit(reader,&loan));
 DI_CHECK(!ssx3_native_decoded_input_rebase_source(reader,&seed));
 DI_CHECK(!ssx3_native_decoded_input_quiescent(reader,20));
 DI_CHECK(!ssx3_native_decoded_input_held(reader,20,&loan));
 DI_CHECK(loan.snapshot->sequence==2&&!loan.snapshot->channels[0].controls[0].active&&!loan.snapshot->channels[0].controls[0].released);
 DI_CHECK(!ssx3_native_decoded_input_release(reader,&loan));
 for(unsigned i=0;i<256;i++){
  observation.begin_ns=20+i;observation.end_ns=21+i;observation.result[0].sample_count=0;
  DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&observation));
  seed=(struct ssx3_native_decoded_snapshot){.sequence=3+i,.begin_ns=20+i,.end_ns=21+i};
  DI_CHECK(!ssx3_native_decoded_input_rebase_source(reader,&seed));
 }
 DI_CHECK(!ssx3_native_decoded_input_held(reader,276,&loan));
 DI_CHECK(!loan.snapshot->known[0]&&loan.snapshot->channels[0].count==0);
 DI_CHECK(ssx3_native_decoded_input_rebase_source(reader,&seed)==EBUSY&&ssx3_native_decoded_input_status(reader)==EBUSY);
 DI_CHECK(ssx3_native_decoded_input_cancel(&reader)==EBUSY&&reader);
 DI_CHECK(!ssx3_native_decoded_input_release(reader,&loan));
 DI_CHECK(ssx3_native_decoded_input_cancel(&reader)==EBUSY&&!reader);
 DI_CHECK(!ssx3_native_input_timeline_register(timeline,&cursor));
 DI_CHECK(!ssx3_native_decoded_input_adopt(&reader,timeline,&cursor,calibration));
 observation.begin_ns=276;observation.end_ns=277;
 DI_CHECK(!ssx3_native_input_timeline_publish(timeline,&observation));
 seed=(struct ssx3_native_decoded_snapshot){.sequence=259,.begin_ns=276,.end_ns=278};
 DI_CHECK(ssx3_native_decoded_input_rebase_source(reader,&seed)==ESTALE);
 DI_CHECK(ssx3_native_decoded_input_cancel(&reader)==ESTALE&&!reader);
 DI_CHECK(!ssx3_native_input_timeline_close(&timeline)&&!timeline);
}
#undef DI_CHECK
