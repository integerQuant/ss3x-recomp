#include "native_decoded_input.h"
#define DI_CHECK(x) do {if(!(x)){fprintf(stderr,"DECODED_INPUT_FAILURE line=%d: %s\n",__LINE__,#x);exit(1);}} while(0)
static int decoded_fixture_register(void *context,struct ssx3_native_input_timeline **timeline,struct ssx3_native_input_reader *reader)
{
 int e=ssx3_native_input_timeline_register(context,reader);if(reader->token)*timeline=context;return e;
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
 DI_CHECK(loan.snapshot->channels[0].controls[0].released&&!loan.snapshot->channels[0].controls[0].active);
 DI_CHECK(!ssx3_native_decoded_input_commit(reader,&loan));
 DI_CHECK(!ssx3_native_decoded_input_close(&reader)&&!reader);
 DI_CHECK(!ssx3_native_input_timeline_close(&timeline)&&!timeline);
}
static void check_decoded_input(void)
{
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
