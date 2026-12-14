#include "input/decoded_input.h"
#include "services/process/fixed_clock.h"
#include "gameplay/session/owner.h"
#include "player/manager/manager.h"
#include "player/manager/frame.h"
#include <errno.h>
#include <stdint.h>
int ssx3_test_causal_baseline(void)
{
 struct ssx3_native_input_timeline *timeline=NULL;struct ssx3_native_input_reader cursor={0};
 struct ssx3_native_decoded_input *reader=NULL;struct ssx3_native_decoded_loan loan={0};
 struct ssx3_native_input_calibration calibration[24];struct ssx3_native_fixed_clock clock={0};
 struct ssx3_native_input_observation sample={0};int ok=0;
 ssx3_native_input_calibration_default(calibration);
 if(ssx3_native_input_timeline_open(&timeline)||ssx3_native_input_timeline_register(timeline,&cursor)||
    ssx3_native_decoded_input_adopt(&reader,timeline,&cursor,calibration))goto done;
 sample.result[0].sample_count=24;sample.state[0].digital[0]=1;
 for(unsigned i=0;i<7;i++){
  sample.begin_ns=(uint64_t)i*1000000;sample.end_ns=(uint64_t)(i+1)*1000000;
  if(ssx3_native_input_timeline_publish(timeline,&sample))goto done;
 }
 sample.begin_ns=7000000;sample.end_ns=8000000;sample.state[0].digital[0]=0;
 if(ssx3_native_input_timeline_publish(timeline,&sample))goto done;
 for(unsigned i=0;i<7;i++){
  if(ssx3_native_decoded_input_claim(reader,7000000,&loan)||loan.sequence!=i)goto done;
  if(ssx3_native_decoded_input_commit(reader,&loan))goto done;
 }
 if(ssx3_native_decoded_input_claim(reader,7000000,&loan)!=EAGAIN)goto done;
 if(ssx3_native_decoded_input_held(reader,7000000,&loan))goto done;
 if(!loan.snapshot->known[0]||!loan.snapshot->channels[0].controls[0].active||
    loan.snapshot->channels[0].controls[0].pressed||loan.snapshot->channels[0].controls[0].released)goto done;
 if(ssx3_native_decoded_input_release(reader,&loan))goto done;
 if(ssx3_native_fixed_clock_start(&clock,7000000,90,1))goto done;
 uint64_t due=0,deadline=0;
 if(ssx3_native_fixed_clock_observe(&clock,18111112,&due)||due!=1||
    ssx3_native_fixed_clock_deadline(&clock,&deadline)||deadline!=18111112)goto done;
 if(ssx3_native_decoded_input_claim(reader,deadline,&loan)||loan.sequence!=7||
    !loan.snapshot->channels[0].controls[0].released)goto done;
 if(ssx3_native_decoded_input_commit(reader,&loan)||ssx3_native_fixed_clock_complete(&clock,1))goto done;
 ok=1;
done:
 if(loan.token&&reader&&ssx3_native_decoded_input_release(reader,&loan))ok=0;
 if(reader&&ssx3_native_decoded_input_cancel(&reader))ok=0;
 if(cursor.token&&timeline&&ssx3_native_input_timeline_cancel(timeline,cursor))ok=0;
 if(timeline&&ssx3_native_input_timeline_close(&timeline))ok=0;
 return ok;
}
int ssx3_test_causal_owner_retirement(void)
{
 struct ssx3_native_gameplay_state game={0};struct ssx3_player_manager manager={0};int ok=0;
 if(ssx3_native_gameplay_owner_construct(&game))return 0;
 if(ssx3_player_manager_construct(&manager,&game))goto done;
 uint64_t generation=manager.physics_generation;
 for(unsigned i=0;i<2;i++){
  struct ssx3_sound_cancel_outcome outcome={0};
  if(ssx3_player_manager_frame_abort_continue(&manager,&outcome)||!outcome.completed||outcome.operation_error||outcome.cleanup_error||
     manager.frame.active||manager.domain_timing.owner||manager.domain_timing.inputs||ssx3_player_manager_cancellation_busy(&manager))goto done;
 }
 if(ssx3_player_manager_close(&manager)||ssx3_player_manager_construct(&manager,&game)||manager.physics_generation==generation)goto done;
 ok=1;
done:
 if(ssx3_player_manager_close(&manager))ok=0;
 if(ssx3_native_gameplay_owner_close(&game))ok=0;
 return ok;
}
