#include "native_replay_input.h"
#include <string.h>
int ssx3_native_replay_input_init(struct ssx3_native_replay_input *r,struct ssx3_native_replay_cell (*rows)[4],struct ssx3_native_controller *const *controllers,size_t count,struct ssx3_native_input_calibration calibration[24])
{
 if(!r||!rows||!calibration||count!=4||!controllers)return 0;
 struct ssx3_native_input_owner *owner=ssx3_native_controller_input_owner(controllers[0]);if(!owner)return 0;
 for(size_t i=0;i<count;i++)if(!controllers[i]||ssx3_native_controller_input_owner(controllers[i])!=owner)return 0;
 r->input_owner=owner;
 /* Construct atomic storage before publication. The consumer cannot advance
  * to a row until capture publishes it; a zero count never reads controls. */
 for(unsigned row=0;row<30;row++)for(unsigned channel=0;channel<4;channel++){
  atomic_init(&rows[row][channel].count,0);
  for(unsigned i=0;i<24;i++)atomic_init(&rows[row][channel].controls.bits[i],0);
 }
 r->rows=rows;r->source_count=(int32_t)count;atomic_init(&r->read_row,29);atomic_init(&r->write_row,0);
 for(size_t i=0;i<4;i++)r->controllers[i]=i<count?controllers[i]:NULL;
 r->calibration=calibration;return 1;
}
void ssx3_native_replay_input_capture_raw(struct ssx3_native_replay_input *r,struct ssx3_native_replay_batch *batch)
{
 memset(batch,0,sizeof *batch);batch->okay=1;
 for(int32_t i=0;i<r->source_count;i++){
  int okay=ssx3_native_controller_sample_raw(r->controllers[i],&batch->state[i],&batch->result[i]);
  ++batch->completed;if(!okay){batch->okay=0;break;}
 }
}
int ssx3_native_replay_input_capture_finish(struct ssx3_native_replay_input *r,const struct ssx3_native_replay_batch *batch,struct ssx3_native_controller_result *result)
{
 memset(result,0,sizeof *result);int failed=0;
 for(unsigned i=0;i<batch->completed;i++){
  const struct ssx3_native_controller_result *current=&batch->result[i];
  if(!batch->okay&&i+1==batch->completed){*result=*current;return 0;}
  uint32_t row=atomic_load_explicit(&r->write_row,memory_order_relaxed);
  if(current->sample_count)ssx3_native_input_convert(&batch->state[i],r->calibration,&r->rows[row][i].controls);
  row=atomic_load_explicit(&r->write_row,memory_order_relaxed);
  atomic_store_explicit(&r->rows[row][i].count,current->sample_count,memory_order_relaxed);
  if(!failed&&((current->host!=SSX3_HOST_INPUT_OK&&current->host!=SSX3_HOST_INPUT_UNFOCUSED)||current->map!=SSX3_MAP_OK||current->native_error||current->cleanup!=SSX3_HOST_INPUT_OK)){*result=*current;failed=1;}
  else if(!failed&&result->rumble==SSX3_HOST_INPUT_OK&&current->rumble!=SSX3_HOST_INPUT_OK)*result=*current;
 }
 uint32_t row=atomic_load_explicit(&r->write_row,memory_order_relaxed);
 atomic_store_explicit(&r->write_row,(row+1u)%30u,memory_order_release);return !failed;
}
int ssx3_native_replay_input_capture(struct ssx3_native_replay_input *r,struct ssx3_native_controller_result *result)
{
 if(!r||!result)return 0;memset(result,0,sizeof *result);int failed=0;
 for(int32_t i=0;i<r->source_count;i++){
  struct ssx3_native_controller_result current={0};
  uint32_t row=atomic_load_explicit(&r->write_row,memory_order_relaxed);
  struct ssx3_native_input_controls *destination=&r->rows[row][i].controls;
  if(!ssx3_native_controller_sample(r->controllers[i],r->calibration,destination,&current)){*result=current;return 0;}
  row=atomic_load_explicit(&r->write_row,memory_order_relaxed);
  atomic_store_explicit(&r->rows[row][i].count,current.sample_count,memory_order_relaxed);
  if(!failed&&((current.host!=SSX3_HOST_INPUT_OK&&current.host!=SSX3_HOST_INPUT_UNFOCUSED)||current.map!=SSX3_MAP_OK||current.native_error||current.cleanup!=SSX3_HOST_INPUT_OK)){*result=current;failed=1;}
  else if(!failed&&result->rumble==SSX3_HOST_INPUT_OK&&current.rumble!=SSX3_HOST_INPUT_OK)*result=current;
 }
 uint32_t row=atomic_load_explicit(&r->write_row,memory_order_relaxed);
 atomic_store_explicit(&r->write_row,(row+1u)%30u,memory_order_release);return !failed;
}
int ssx3_native_replay_input_advance(struct ssx3_native_replay_input *r)
{uint32_t next=(atomic_load_explicit(&r->read_row,memory_order_relaxed)+1u)%30u;if(next==atomic_load_explicit(&r->write_row,memory_order_acquire))return 0;atomic_store_explicit(&r->read_row,next,memory_order_relaxed);return 1;}
uint32_t ssx3_native_replay_input_select_latest(struct ssx3_native_replay_input *r)
{
 uint32_t before=atomic_load_explicit(&r->read_row,memory_order_relaxed),write=atomic_load_explicit(&r->write_row,memory_order_acquire);atomic_store_explicit(&r->read_row,(write+29u)%30u,memory_order_relaxed);
 return (write+30u-before)%30u;
}
const struct ssx3_native_replay_cell *ssx3_native_replay_input_current(const struct ssx3_native_replay_input *r,unsigned channel)
{return &r->rows[atomic_load_explicit(&r->read_row,memory_order_relaxed)][channel];}
