#include "input/input_consumer.h"
#include "input/poll.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
#include <errno.h>
/* E1950 advances once, then reloads the current replay separately for the
 * controls pointer and count of each of four channels; 1FCEA0 updates the
 * consumer records. The admitted controller producer publishes 0 or 24
 * values into the owned 24-control row before advancing the write cursor. */
void ssx3_native_game_controls_init(struct ssx3_native_game_controls *state){state->count=0;}
static int32_t wrapping_add(int32_t value,uint32_t delta)
{uint32_t bits;memcpy(&bits,&value,sizeof bits);bits+=delta;memcpy(&value,&bits,sizeof value);return value;}
static int prepare_controls(struct ssx3_native_game_controls *state,uint32_t count)
{
 if(!state||count>24||state->count<0||state->count>24)return EINVAL;
 if(state->count<(int32_t)count)memset(&state->controls[state->count],0,(count-(uint32_t)state->count)*sizeof state->controls[0]);
 state->count=(int32_t)count;return 0;
}
static void update_control(struct ssx3_native_game_control *c,float value)
{
 memcpy(&c->value,&value,sizeof value);
 if(c->change_age<3){c->pressed=0;c->released=0;c->change_age=wrapping_add(c->change_age,1);}
 else {
  int active=ssx3_native_original_compare_f32(value,0.0f)==SSX3_NUM_GREATER;
  if(active==c->active){c->pressed=0;c->released=0;}
  else {c->active=(unsigned char)active;c->pressed=(unsigned char)active;c->released=(unsigned char)!active;c->change_age=0;}
 }
 if(c->active){
  if(c->repeat_delay==0){c->repeat=1;c->repeat_delay=24;}
  else {c->repeat_delay=wrapping_add(c->repeat_delay,UINT32_MAX);if(c->repeat_delay<=0){c->repeat=1;c->repeat_delay=12;}else c->repeat=0;}
 }else {c->repeat_delay=0;c->repeat=0;}
}
int ssx3_native_game_controls_update(struct ssx3_native_game_controls *state,const float *values,uint32_t count)
{
 if(!values&&count)return EINVAL;int e=prepare_controls(state,count);if(e)return e;
 for(uint32_t i=0;i<count;i++)update_control(&state->controls[i],values[i]);return 0;
}
static int update(struct ssx3_native_game_controls *state,const struct ssx3_native_input_controls *input,uint32_t count)
{
 int e=prepare_controls(state,count);if(e)return e;
 for(uint32_t i=0;i<count;i++)update_control(&state->controls[i],ssx3_native_input_control_get(input,i));return 0;
}
int ssx3_native_input_consume_checked(struct ssx3_native_input_consumer *consumer,int *consumed)
{
 if(!consumer||!consumer->current_replay||!consumed)return EINVAL;*consumed=0;
 struct ssx3_native_replay_input *r=*consumer->current_replay;if(!r)return 0;if(!ssx3_native_replay_input_advance(r))return 0;*consumed=1;
 for(unsigned i=0;i<4;i++){
  r=*consumer->current_replay;if(!r)return ENODATA;const struct ssx3_native_input_controls *controls=&ssx3_native_replay_input_current(r,i)->controls;
  r=*consumer->current_replay;if(!r)return ENODATA;uint32_t count=atomic_load_explicit(&ssx3_native_replay_input_current(r,i)->count,memory_order_relaxed);
  int e=update(consumer->channels[i],controls,count);if(e)return e;
 }
 return 0;
}
int ssx3_native_input_consume(struct ssx3_native_input_consumer *consumer)
{int consumed=0;return !ssx3_native_input_consume_checked(consumer,&consumed)&&consumed;}

void ssx3_native_pad_controls(const struct ssx3_native_pad_window *window,const struct ssx3_native_input_calibration *calibration,
 const struct ssx3_native_pad_cursor *previous,struct ssx3_native_game_controls *controls,struct ssx3_native_pad_cursor *next)
{
 struct ssx3_native_input_controls values;
 for(unsigned i=0;i<24;i++)atomic_init(&values.bits[i],0);
 ssx3_native_input_convert(&window->last.state,calibration,&values);
 next->active=0;next->token=window->token;
 for(unsigned i=0;i<24;i++){
  struct ssx3_native_game_control *c=&controls->controls[i];
  unsigned was=previous->token==window->token?(previous->active>>i)&1u:(c->released||(c->active&&!c->pressed));
  c->value=ssx3_native_input_control_get(&values,i);
  unsigned active=ssx3_native_original_compare_f32(c->value,0.0f)==SSX3_NUM_GREATER;
  c->repeat=active&&(!was||(c->repeat&&!c->pressed));
  c->pressed=active&&!was;c->released=!active&&was;c->active=active;
  next->active|=active<<i;
 }
}
