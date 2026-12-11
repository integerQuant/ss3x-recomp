#include "native_decoded_input.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_native_decoded_input {
 struct ssx3_native_input_timeline *timeline;
 struct ssx3_native_input_reader reader;
 struct ssx3_native_input_calibration calibration[24];
 struct ssx3_native_game_controls decoder[4],staged[4];
 struct ssx3_native_decoded_snapshot committed,pending,held;
 uint64_t next_loan,active_loan;
 unsigned has_committed,has_pending,borrowed,retiring;
 int terminal;
};
static void clear_edges(struct ssx3_native_game_controls *controls)
{
 for(unsigned i=0;i<24;i++)controls->controls[i].pressed=controls->controls[i].released=controls->controls[i].repeat=0;
}
static int terminal(struct ssx3_native_decoded_input *o,int error)
{if(error&&!o->terminal)o->terminal=error;return o->terminal;}
static int borrow(struct ssx3_native_decoded_input *o,unsigned kind,struct ssx3_native_decoded_loan *loan)
{
 if(o->next_loan==UINT64_MAX)return terminal(o,EOVERFLOW);
 o->active_loan=++o->next_loan;o->borrowed=kind;
 const struct ssx3_native_decoded_snapshot *snapshot=kind==1?&o->pending:&o->held;
 *loan=(struct ssx3_native_decoded_loan){snapshot,o->reader.generation,o->reader.token,o->active_loan,snapshot->sequence,kind};return 0;
}
static int loan_valid(const struct ssx3_native_decoded_input *o,const struct ssx3_native_decoded_loan *loan)
{return loan&&loan->token&&loan->generation==o->reader.generation&&loan->reader_token==o->reader.token&&loan->token==o->active_loan&&loan->kind==o->borrowed&&loan->snapshot==(loan->kind==1?&o->pending:&o->held)&&loan->sequence==loan->snapshot->sequence;}
int ssx3_native_decoded_input_open(struct ssx3_native_decoded_input **out,const struct ssx3_native_input_calibration calibration[24],ssx3_native_decoded_register register_reader,void *context)
{
 if(!out||*out||!calibration||!register_reader)return EINVAL;
 struct ssx3_native_decoded_input *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 memcpy(o->calibration,calibration,sizeof o->calibration);
 int e=register_reader(context,&o->timeline,&o->reader);
 if(o->reader.token){
  if(!o->timeline||!o->reader.generation){o->terminal=e?e:EPROTO;*out=o;return o->terminal;}
  if(e)o->terminal=e;*out=o;return e;
 }
 free(o);return e?e:EPROTO;
}
int ssx3_native_decoded_input_adopt(struct ssx3_native_decoded_input **out,struct ssx3_native_input_timeline *timeline,struct ssx3_native_input_reader *reader,const struct ssx3_native_input_calibration calibration[24])
{
 if(!out||*out||!timeline||!reader||!reader->generation||!reader->token||!calibration)return EINVAL;
 struct ssx3_native_decoded_input *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->timeline=timeline;o->reader=*reader;memcpy(o->calibration,calibration,sizeof o->calibration);
 *reader=(struct ssx3_native_input_reader){0};*out=o;return 0;
}
int ssx3_native_decoded_input_seed_source(struct ssx3_native_decoded_input *o,const struct ssx3_native_decoded_snapshot *seed)
{
 if(!o||!seed||seed->generation||seed->end_ns<seed->begin_ns)return EINVAL;
 if(o->retiring)return ECANCELED;if(o->terminal)return o->terminal;
 if(o->borrowed||o->has_committed||o->has_pending)return EBUSY;
 for(unsigned i=0;i<4;i++)if(seed->channels[i].count<0||seed->channels[i].count>24||seed->known[i]!=(seed->channels[i].count!=0))return EINVAL;
 for(unsigned i=0;i<4;i++)o->decoder[i]=seed->channels[i];
 o->committed=*seed;o->committed.generation=o->reader.generation;o->has_committed=1;return 0;
}
int ssx3_native_decoded_input_rebase_source(struct ssx3_native_decoded_input *o,const struct ssx3_native_decoded_snapshot *seed)
{
 if(!o||!seed||seed->generation||seed->end_ns<seed->begin_ns||seed->sequence==UINT64_MAX)return EINVAL;
 if(o->retiring)return ECANCELED;if(o->terminal)return o->terminal;
 if(o->borrowed||o->has_pending)return terminal(o,EBUSY);
 for(unsigned i=0;i<4;i++)if(seed->channels[i].count<0||seed->channels[i].count>24||seed->known[i]!=(seed->channels[i].count!=0))return terminal(o,EINVAL);
 if(o->has_committed&&o->committed.sequence>seed->sequence){
  return o->committed.end_ns==seed->end_ns?0:terminal(o,ESTALE);
 }
 if(o->has_committed&&o->committed.end_ns>seed->end_ns)return terminal(o,ESTALE);
 int e=ssx3_native_input_timeline_rebase(o->timeline,o->reader,seed->sequence+1,seed->begin_ns,seed->end_ns);
 if(e)return terminal(o,e);
 memcpy(o->decoder,seed->channels,sizeof o->decoder);o->committed=*seed;o->committed.generation=o->reader.generation;o->has_committed=1;return 0;
}
int ssx3_native_decoded_input_claim(struct ssx3_native_decoded_input *o,uint64_t cutoff,struct ssx3_native_decoded_loan *out)
{
 if(!o||!out||out->token||out->snapshot||out->kind)return EINVAL;if(o->retiring)return ECANCELED;if(o->terminal)return o->terminal;if(o->borrowed)return EBUSY;
 if(o->has_pending){if(o->pending.end_ns>cutoff)return EAGAIN;return borrow(o,1,out);}
 struct ssx3_native_input_observation observation;
 int e=ssx3_native_input_timeline_claim(o->timeline,o->reader,cutoff,&observation);
 if(e)return e==EAGAIN?e:terminal(o,e);
 for(unsigned i=0;i<4;i++)if(observation.result[i].sample_count!=0&&observation.result[i].sample_count!=24)return terminal(o,EINVAL);
 memcpy(o->staged,o->decoder,sizeof o->staged);
 o->pending=(struct ssx3_native_decoded_snapshot){.generation=observation.generation,.sequence=observation.sequence,.begin_ns=observation.begin_ns,.end_ns=observation.end_ns};
 for(unsigned i=0;i<4;i++){
  unsigned count=observation.result[i].sample_count;
  if(count){
   struct ssx3_native_input_controls converted;
   for(unsigned j=0;j<24;j++)atomic_init(&converted.bits[j],0);
   ssx3_native_input_convert(&observation.state[i],o->calibration,&converted);
   float values[24];for(unsigned j=0;j<24;j++)values[j]=ssx3_native_input_control_get(&converted,j);
   e=ssx3_native_game_controls_update(&o->staged[i],values,count);if(e)return terminal(o,e);
  }else{e=ssx3_native_game_controls_update(&o->staged[i],NULL,0);if(e)return terminal(o,e);}
  o->pending.known[i]=(uint8_t)(count!=0);o->pending.channels[i]=o->staged[i];
  if(!count)clear_edges(&o->pending.channels[i]);
 }
 o->has_pending=1;return borrow(o,1,out);
}
int ssx3_native_decoded_input_release(struct ssx3_native_decoded_input *o,struct ssx3_native_decoded_loan *loan)
{
 if(!o||!loan_valid(o,loan))return EINVAL;
 o->borrowed=0;o->active_loan=0;*loan=(struct ssx3_native_decoded_loan){0};return 0;
}
int ssx3_native_decoded_input_commit(struct ssx3_native_decoded_input *o,struct ssx3_native_decoded_loan *loan)
{
 if(!o||!loan_valid(o,loan)||loan->kind!=1||!o->has_pending)return EINVAL;
 if(o->retiring)return ECANCELED;
 if(o->terminal)return o->terminal;
 int e=ssx3_native_input_timeline_ack(o->timeline,o->reader,o->pending.sequence);if(e)return terminal(o,e);
 memcpy(o->decoder,o->staged,sizeof o->decoder);o->committed=o->pending;
 o->has_committed=1;o->has_pending=0;o->borrowed=0;o->active_loan=0;*loan=(struct ssx3_native_decoded_loan){0};return 0;
}
int ssx3_native_decoded_input_held(struct ssx3_native_decoded_input *o,uint64_t cutoff,struct ssx3_native_decoded_loan *out)
{
 if(!o||!out||out->token||out->snapshot||out->kind)return EINVAL;if(o->retiring)return ECANCELED;if(o->terminal)return o->terminal;if(o->borrowed)return EBUSY;if(!o->has_committed)return ENODATA;
 if(o->committed.end_ns>cutoff)return EAGAIN;
 o->held=o->committed;for(unsigned i=0;i<4;i++)clear_edges(&o->held.channels[i]);return borrow(o,2,out);
}
int ssx3_native_decoded_input_view(const struct ssx3_native_decoded_input *o,const struct ssx3_native_decoded_loan *loan,const struct ssx3_native_decoded_snapshot **out)
{
 if(!o||!out||*out||!loan_valid(o,loan))return EINVAL;
 *out=loan->snapshot;return 0;
}
int ssx3_native_decoded_input_uses_timeline(const struct ssx3_native_decoded_input *o,const struct ssx3_native_input_timeline *timeline)
{return o&&timeline&&o->timeline==timeline;}
int ssx3_native_decoded_input_status(const struct ssx3_native_decoded_input *o)
{return o?o->terminal:EINVAL;}
int ssx3_native_decoded_input_quiescent(const struct ssx3_native_decoded_input *o,uint64_t cutoff)
{
 if(!o)return EINVAL;if(o->terminal)return o->terminal;if(o->retiring)return ECANCELED;if(o->borrowed||o->has_pending)return EBUSY;
 int pending=0,e=ssx3_native_input_timeline_pending_before(o->timeline,o->reader,cutoff,&pending);return e?e:pending?EBUSY:0;
}
static int close_owned(struct ssx3_native_decoded_input **owner,int cancel)
{
 if(!owner||!*owner)return EINVAL;struct ssx3_native_decoded_input *o=*owner;
 if(cancel)o->retiring=1;
 if(o->borrowed)return EBUSY;
 int e=ssx3_native_input_timeline_cancel(o->timeline,o->reader);if(e)return terminal(o,e);
 int result=o->terminal;free(o);*owner=NULL;return result;
}
int ssx3_native_decoded_input_close(struct ssx3_native_decoded_input **owner)
{return close_owned(owner,0);}
int ssx3_native_decoded_input_cancel(struct ssx3_native_decoded_input **owner)
{return close_owned(owner,1);}
