#include "input/replay_input.h"
#include "services/fixed_clock.h"
#include <errno.h>
#include <string.h>
int ssx3_native_replay_input_init_checked(struct ssx3_native_replay_input *r,struct ssx3_native_replay_cell (*rows)[4],struct ssx3_native_controller *const *controllers,size_t count,struct ssx3_native_input_calibration calibration[24])
{
 if(!r||!rows||!calibration||count!=4||!controllers)return EINVAL;
 if(r->timeline)return EBUSY;
 struct ssx3_native_input_owner *owner=ssx3_native_controller_input_owner(controllers[0]);if(!owner)return EINVAL;
 for(size_t i=0;i<count;i++)if(!controllers[i]||ssx3_native_controller_input_owner(controllers[i])!=owner)return EINVAL;
 int e=ssx3_native_input_timeline_open(&r->timeline);if(e)return e;
 r->input_owner=owner;
 /* Construct atomic storage before publication. The consumer cannot advance
  * to a row until capture publishes it; a zero count never reads controls. */
 for(unsigned row=0;row<30;row++)for(unsigned channel=0;channel<4;channel++){
  atomic_init(&rows[row][channel].count,0);
  for(unsigned i=0;i<24;i++)atomic_init(&rows[row][channel].controls.bits[i],0);
 }
 for(unsigned row=0;row<30;row++){atomic_init(&r->row_sequence[row],0);atomic_init(&r->row_begin_ns[row],0);atomic_init(&r->row_end_ns[row],0);atomic_init(&r->row_deadline_ns[row],0);atomic_init(&r->row_timed[row],0);}
 atomic_init(&r->published_sequence,0);atomic_init(&r->read_sequence,0);
 r->rows=rows;r->source_count=(int32_t)count;atomic_init(&r->read_row,29);atomic_init(&r->write_row,0);
 for(size_t i=0;i<4;i++)r->controllers[i]=i<count?controllers[i]:NULL;
 r->calibration=calibration;return 0;
}
int ssx3_native_replay_input_init(struct ssx3_native_replay_input *r,struct ssx3_native_replay_cell (*rows)[4],struct ssx3_native_controller *const *controllers,size_t count,struct ssx3_native_input_calibration calibration[24])
{return !ssx3_native_replay_input_init_checked(r,rows,controllers,count,calibration);}
int ssx3_native_replay_input_close(struct ssx3_native_replay_input *r)
{
 if(!r||!r->timeline)return EINVAL;int e=ssx3_native_input_timeline_close(&r->timeline);if(e)return e;
 r->rows=NULL;r->input_owner=NULL;r->calibration=NULL;r->source_count=0;
 for(unsigned i=0;i<4;i++)r->controllers[i]=NULL;return 0;
}
void ssx3_native_replay_input_capture_raw(struct ssx3_native_replay_input *r,struct ssx3_native_replay_batch *batch)
{
 memset(batch,0,sizeof *batch);batch->okay=1;
 batch->observation_error=ssx3_native_fixed_clock_now(&batch->observation_begin_ns);
 if(batch->observation_error){batch->okay=0;return;}
 for(int32_t i=0;i<r->source_count;i++){
  int okay=ssx3_native_controller_sample_raw(r->controllers[i],&batch->state[i],&batch->result[i]);
  ++batch->completed;if(!okay){batch->okay=0;break;}
 }
 batch->observation_error=ssx3_native_fixed_clock_now(&batch->observation_end_ns);
 if(batch->observation_error)batch->okay=0;
}
int ssx3_native_replay_input_capture_finish(struct ssx3_native_replay_input *r,const struct ssx3_native_replay_batch *batch,struct ssx3_native_controller_result *result)
{
 memset(result,0,sizeof *result);int failed=0;
 if(atomic_load_explicit(&r->published_sequence,memory_order_relaxed)==UINT64_MAX){result->native_error=EOVERFLOW;return 0;}
 if(batch->observation_error){result->native_error=batch->observation_error;return 0;}
 int admissible=batch->okay&&batch->completed==(unsigned)r->source_count;struct ssx3_native_input_observation observation={0};
 if(admissible){
  for(unsigned i=0;i<batch->completed;i++){
   const struct ssx3_native_controller_result *s=&batch->result[i];
   if((s->host!=SSX3_HOST_INPUT_OK&&s->host!=SSX3_HOST_INPUT_UNFOCUSED)||s->map!=SSX3_MAP_OK||s->native_error||s->cleanup!=SSX3_HOST_INPUT_OK)admissible=0;
  }
 }
 if(admissible){
  if(batch->observation_end_ns<batch->observation_begin_ns){result->native_error=ERANGE;return 0;}
  observation.begin_ns=batch->observation_begin_ns;observation.end_ns=batch->observation_end_ns;
  memcpy(observation.state,batch->state,sizeof observation.state);memcpy(observation.result,batch->result,sizeof observation.result);
  int e=ssx3_native_input_timeline_publish(r->timeline,&observation);if(e){result->native_error=e;return 0;}
 }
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
 uint64_t sequence=atomic_load_explicit(&r->published_sequence,memory_order_relaxed)+1;
 atomic_store_explicit(&r->row_begin_ns[row],admissible?batch->observation_begin_ns:0,memory_order_relaxed);
 atomic_store_explicit(&r->row_end_ns[row],admissible?batch->observation_end_ns:0,memory_order_relaxed);
 atomic_store_explicit(&r->row_deadline_ns[row],admissible?batch->deadline_ns:0,memory_order_relaxed);
 atomic_store_explicit(&r->row_timed[row],admissible,memory_order_relaxed);
 atomic_store_explicit(&r->row_sequence[row],sequence,memory_order_relaxed);
 atomic_store_explicit(&r->published_sequence,sequence,memory_order_relaxed);
 atomic_store_explicit(&r->write_row,(row+1u)%30u,memory_order_release);return !failed;
}
int ssx3_native_replay_input_capture(struct ssx3_native_replay_input *r,struct ssx3_native_controller_result *result)
{
 if(!r||!result)return 0;memset(result,0,sizeof *result);int failed=0;
 if(atomic_load_explicit(&r->published_sequence,memory_order_relaxed)==UINT64_MAX){result->native_error=EOVERFLOW;return 0;}
 struct ssx3_native_input_observation observation={0};
 int e=ssx3_native_fixed_clock_now(&observation.begin_ns);if(e){result->native_error=e;return 0;}
 for(int32_t i=0;i<r->source_count;i++){
  struct ssx3_native_controller_result current={0};
  uint32_t row=atomic_load_explicit(&r->write_row,memory_order_relaxed);
  struct ssx3_native_input_controls *destination=&r->rows[row][i].controls;
  int okay=ssx3_native_controller_sample_raw(r->controllers[i],&observation.state[i],&current);
  if(okay&&current.sample_count)ssx3_native_input_convert(&observation.state[i],r->calibration,destination);
  if(!okay||current.cleanup!=SSX3_HOST_INPUT_OK){*result=current;return 0;}
  observation.result[i]=current;
  row=atomic_load_explicit(&r->write_row,memory_order_relaxed);
  atomic_store_explicit(&r->rows[row][i].count,current.sample_count,memory_order_relaxed);
  if(!failed&&((current.host!=SSX3_HOST_INPUT_OK&&current.host!=SSX3_HOST_INPUT_UNFOCUSED)||current.map!=SSX3_MAP_OK||current.native_error||current.cleanup!=SSX3_HOST_INPUT_OK)){*result=current;failed=1;}
  else if(!failed&&result->rumble==SSX3_HOST_INPUT_OK&&current.rumble!=SSX3_HOST_INPUT_OK)*result=current;
 }
 e=ssx3_native_fixed_clock_now(&observation.end_ns);if(e){result->native_error=e;return 0;}
 if(observation.end_ns<observation.begin_ns){result->native_error=ERANGE;return 0;}
 if(!failed){e=ssx3_native_input_timeline_publish(r->timeline,&observation);if(e){result->native_error=e;return 0;}}
 uint32_t row=atomic_load_explicit(&r->write_row,memory_order_relaxed);
 uint64_t sequence=atomic_load_explicit(&r->published_sequence,memory_order_relaxed)+1;
 atomic_store_explicit(&r->row_begin_ns[row],failed?0:observation.begin_ns,memory_order_relaxed);
 atomic_store_explicit(&r->row_end_ns[row],failed?0:observation.end_ns,memory_order_relaxed);
 atomic_store_explicit(&r->row_deadline_ns[row],0,memory_order_relaxed);
 atomic_store_explicit(&r->row_timed[row],!failed,memory_order_relaxed);
 atomic_store_explicit(&r->row_sequence[row],sequence,memory_order_relaxed);
 atomic_store_explicit(&r->published_sequence,sequence,memory_order_relaxed);
 atomic_store_explicit(&r->write_row,(row+1u)%30u,memory_order_release);return !failed;
}
int ssx3_native_replay_input_next_row_end(const struct ssx3_native_replay_input *r,uint64_t *end)
{
 if(!r||!end)return EINVAL;*end=0;
 uint64_t read=atomic_load_explicit(&r->read_sequence,memory_order_relaxed);
 uint64_t published=atomic_load_explicit(&r->published_sequence,memory_order_relaxed);
 if(published<read)return EPROTO;
 if(published-read>=30)return EOVERFLOW;
 if(published==read)return EAGAIN;
 uint32_t row=(atomic_load_explicit(&r->read_row,memory_order_relaxed)+1u)%30u;
 if(atomic_load_explicit(&r->row_sequence[row],memory_order_relaxed)!=read+1)return EOVERFLOW;
 if(!atomic_load_explicit(&r->row_timed[row],memory_order_relaxed))return EPROTO;
 *end=atomic_load_explicit(&r->row_end_ns[row],memory_order_relaxed);return 0;
}
int ssx3_native_replay_input_advance(struct ssx3_native_replay_input *r)
{uint32_t next=(atomic_load_explicit(&r->read_row,memory_order_relaxed)+1u)%30u;if(next==atomic_load_explicit(&r->write_row,memory_order_acquire))return 0;atomic_store_explicit(&r->read_row,next,memory_order_relaxed);atomic_store_explicit(&r->read_sequence,atomic_load_explicit(&r->row_sequence[next],memory_order_relaxed),memory_order_relaxed);return 1;}
uint32_t ssx3_native_replay_input_select_latest(struct ssx3_native_replay_input *r)
{
 uint32_t before=atomic_load_explicit(&r->read_row,memory_order_relaxed),write=atomic_load_explicit(&r->write_row,memory_order_acquire);atomic_store_explicit(&r->read_row,(write+29u)%30u,memory_order_relaxed);
 atomic_store_explicit(&r->read_sequence,atomic_load_explicit(&r->row_sequence[(write+29u)%30u],memory_order_relaxed),memory_order_relaxed);
 return (write+30u-before)%30u;
}
const struct ssx3_native_replay_cell *ssx3_native_replay_input_current(const struct ssx3_native_replay_input *r,unsigned channel)
{return &r->rows[atomic_load_explicit(&r->read_row,memory_order_relaxed)][channel];}
