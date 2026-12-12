#include "native_decoded_input.h"
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_native_decoded_input {
 struct ssx3_native_input_timeline *timeline;
 struct ssx3_native_input_reader reader;
 struct ssx3_native_input_calibration calibration[24];
 struct ssx3_native_game_controls decoder[4],staged[4];
 struct ssx3_native_decoded_snapshot committed,pending,held;
 uint64_t next_loan,active_loan;
 unsigned has_committed,has_pending,borrowed,retiring,owns_timeline,reader_retired;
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
 if(o->owns_timeline&&o->has_committed&&o->committed.sequence==seed->sequence){
  if(o->committed.begin_ns!=seed->begin_ns||o->committed.end_ns!=seed->end_ns)return terminal(o,ESTALE);
  memcpy(o->decoder,seed->channels,sizeof o->decoder);o->committed=*seed;o->committed.generation=o->reader.generation;return 0;
 }
 int e=ssx3_native_input_timeline_rebase(o->timeline,o->reader,seed->sequence+1,seed->begin_ns,seed->end_ns);
 if(e)return terminal(o,e);
 memcpy(o->decoder,seed->channels,sizeof o->decoder);o->committed=*seed;o->committed.generation=o->reader.generation;o->has_committed=1;return 0;
}
static int decode_observation(const struct ssx3_native_input_observation *observation,
 const struct ssx3_native_input_calibration *calibration,const struct ssx3_native_game_controls *decoder,
 struct ssx3_native_game_controls *staged,struct ssx3_native_decoded_snapshot *pending)
{
 int e;
 for(unsigned i=0;i<4;i++)if(observation->result[i].sample_count!=0&&observation->result[i].sample_count!=24)return EINVAL;
 memcpy(staged,decoder,4*sizeof *staged);
 *pending=(struct ssx3_native_decoded_snapshot){.generation=observation->generation,.sequence=observation->sequence,.begin_ns=observation->begin_ns,.end_ns=observation->end_ns};
 for(unsigned i=0;i<4;i++){
  unsigned count=observation->result[i].sample_count;
  if(count){
   struct ssx3_native_input_controls converted;
   for(unsigned j=0;j<24;j++)atomic_init(&converted.bits[j],0);
   ssx3_native_input_convert(&observation->state[i],calibration,&converted);
   float values[24];for(unsigned j=0;j<24;j++)values[j]=ssx3_native_input_control_get(&converted,j);
   e=ssx3_native_game_controls_update(&staged[i],values,count);if(e)return e;
  }else{e=ssx3_native_game_controls_update(&staged[i],NULL,0);if(e)return e;}
  pending->known[i]=(uint8_t)(count!=0);pending->channels[i]=staged[i];
  if(!count)clear_edges(&pending->channels[i]);
 }
 return 0;
}
int ssx3_native_decoded_input_claim(struct ssx3_native_decoded_input *o,uint64_t cutoff,struct ssx3_native_decoded_loan *out)
{
 if(!o||!out||out->token||out->snapshot||out->kind)return EINVAL;if(o->retiring)return ECANCELED;if(o->terminal)return o->terminal;if(o->borrowed)return EBUSY;
 if(o->has_pending){if(o->pending.end_ns>cutoff)return EAGAIN;return borrow(o,1,out);}
 struct ssx3_native_input_observation observation;
 int e=ssx3_native_input_timeline_claim(o->timeline,o->reader,cutoff,&observation);
 if(e)return e==EAGAIN?e:terminal(o,e);
 e=decode_observation(&observation,o->calibration,o->decoder,o->staged,&o->pending);
 if(e)return terminal(o,e);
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
 int e=0;if(!o->reader_retired){e=ssx3_native_input_timeline_cancel(o->timeline,o->reader);if(e)return terminal(o,e);o->reader_retired=1;}
 if(o->owns_timeline){o->retiring=1;e=ssx3_native_input_timeline_close(&o->timeline);if(e)return terminal(o,e);}
 int result=o->terminal;free(o);*owner=NULL;return result;
}
int ssx3_native_decoded_input_close(struct ssx3_native_decoded_input **owner)
{return close_owned(owner,0);}
int ssx3_native_decoded_input_cancel(struct ssx3_native_decoded_input **owner)
{return close_owned(owner,1);}
static int replay_controls_valid(const struct ssx3_native_game_controls *c)
{
 if(c->count<0||c->count>24)return EILSEQ;
 for(int32_t i=0;i<24;i++)if(!isfinite(c->controls[i].value)||c->controls[i].pressed>1||c->controls[i].released>1||c->controls[i].active>1||c->controls[i].repeat>1)return EILSEQ;
 return 0;
}
static int replay_snapshot_valid(const struct ssx3_native_decoded_snapshot *s)
{
 if(s->generation||s->begin_ns>s->end_ns)return EILSEQ;
 for(unsigned i=0;i<4;i++)if(replay_controls_valid(&s->channels[i])||s->known[i]!=(s->channels[i].count!=0))return EILSEQ;
 return 0;
}
static int replay_controls_equal(const struct ssx3_native_game_controls *a,const struct ssx3_native_game_controls *b)
{
 if(a->count!=b->count)return 0;
 for(int32_t i=0;i<24;i++){const struct ssx3_native_game_control *x=&a->controls[i],*y=&b->controls[i];
  if(memcmp(&x->value,&y->value,sizeof x->value)||x->pressed!=y->pressed||x->released!=y->released||x->active!=y->active||x->repeat!=y->repeat||x->repeat_delay!=y->repeat_delay||x->change_age!=y->change_age)return 0;}
 return 1;
}
static int replay_image_valid(const struct ssx3_native_decoded_replay_image *image)
{
 if(!image||image->version!=1||image->has_committed>1||image->has_pending>1||image->timeline.count>SSX3_NATIVE_INPUT_TIMELINE_CAPACITY||image->timeline.claimed!=image->has_pending)return EILSEQ;
 if(ssx3_native_input_timeline_image_validate(&image->timeline))return EILSEQ;
 for(unsigned i=0;i<24;i++){
  const struct ssx3_native_input_calibration *v=&image->calibration[i];
  if(!isfinite(v->threshold)||!isfinite(v->minimum)||v->threshold<0||v->threshold>=1)return EILSEQ;
 }
 if(image->has_committed){
  const struct ssx3_native_decoded_snapshot *c=&image->committed;
  if(replay_snapshot_valid(c)||c->sequence==UINT64_MAX||c->sequence+1!=image->timeline.next_sequence||
     (image->timeline.count?c->end_ns>image->timeline.records[0].end_ns:c->end_ns!=image->timeline.last_end))return EILSEQ;
 }
 for(unsigned i=0;i<4;i++){
  if(replay_controls_valid(&image->decoder[i]))return EILSEQ;
  struct ssx3_native_game_controls current=image->decoder[i];
  if(!current.count)clear_edges(&current);
  if(image->has_committed&&!replay_controls_equal(&current,&image->committed.channels[i]))return EILSEQ;
 }
 if(image->has_pending){
  const struct ssx3_native_input_observation *raw=&image->timeline.records[0];
  struct ssx3_native_decoded_snapshot expected;
  struct ssx3_native_game_controls staged[4];
  if(replay_snapshot_valid(&image->pending)||decode_observation(raw,image->calibration,image->decoder,staged,&expected))return EILSEQ;
  if(image->pending.sequence!=expected.sequence||image->pending.begin_ns!=expected.begin_ns||image->pending.end_ns!=expected.end_ns)return EILSEQ;
  for(unsigned i=0;i<4;i++)if(!replay_controls_equal(&staged[i],&image->staged[i])||
   !replay_controls_equal(&expected.channels[i],&image->pending.channels[i]))return EILSEQ;
 }
 return 0;
}
static int relative(uint64_t *value,uint64_t anchor,int restore)
{
 if(restore){if(*value>UINT64_MAX-anchor)return EOVERFLOW;*value+=anchor;}
 else {if(*value<anchor)return ERANGE;*value-=anchor;}return 0;
}
static int replay_times(struct ssx3_native_decoded_replay_image *image,uint64_t anchor,int restore)
{
 int e=0;
 if(!restore){
  uint64_t earliest=anchor;
  if(image->has_committed&&image->committed.begin_ns<earliest)earliest=image->committed.begin_ns;
  if(image->timeline.has_last_end&&image->timeline.last_end<earliest)earliest=image->timeline.last_end;
  for(uint32_t i=0;i<image->timeline.count;i++)if(image->timeline.records[i].begin_ns<earliest)earliest=image->timeline.records[i].begin_ns;
  image->lead_ns=anchor-earliest;
 }
 if(anchor<image->lead_ns)return ERANGE;
 anchor-=image->lead_ns;
 if(image->has_committed){e=relative(&image->committed.begin_ns,anchor,restore);if(!e)e=relative(&image->committed.end_ns,anchor,restore);}
 if(!e&&image->has_pending){e=relative(&image->pending.begin_ns,anchor,restore);if(!e)e=relative(&image->pending.end_ns,anchor,restore);}
 for(uint32_t i=0;!e&&i<image->timeline.count;i++){e=relative(&image->timeline.records[i].begin_ns,anchor,restore);if(!e)e=relative(&image->timeline.records[i].end_ns,anchor,restore);}
 if(!e&&image->timeline.has_last_end)e=relative(&image->timeline.last_end,anchor,restore);
 return e;
}
int ssx3_native_decoded_input_replay_capture(struct ssx3_native_decoded_input *o,uint64_t anchor,struct ssx3_native_decoded_replay_image *out)
{
 if(!o||!out)return EINVAL;if(o->retiring)return ECANCELED;if(o->terminal)return o->terminal;if(o->borrowed||o->reader_retired)return EBUSY;
 if((o->has_committed&&o->committed.generation!=o->reader.generation)||
    (o->has_pending&&o->pending.generation!=o->reader.generation))return ESTALE;
 struct ssx3_native_decoded_replay_image *image=calloc(1,sizeof *image);if(!image)return ENOMEM;
 image->version=1;image->has_committed=o->has_committed;image->has_pending=o->has_pending;
 memcpy(image->calibration,o->calibration,sizeof image->calibration);memcpy(image->decoder,o->decoder,sizeof image->decoder);if(o->has_pending)memcpy(image->staged,o->staged,sizeof image->staged);
 if(o->has_committed){image->committed=o->committed;image->committed.generation=0;}
 if(o->has_pending){image->pending=o->pending;image->pending.generation=0;}
 int e=ssx3_native_input_timeline_snapshot(o->timeline,o->reader,&image->timeline);if(!e)e=replay_image_valid(image);if(!e)e=replay_times(image,anchor,0);
 if(!e)*out=*image;free(image);return e;
}
int ssx3_native_decoded_input_replay_restore(struct ssx3_native_decoded_input **out,const struct ssx3_native_decoded_replay_image *image,uint64_t anchor)
{
 if(!out||*out||!image)return EINVAL;int e=replay_image_valid(image);if(e)return e;
 struct ssx3_native_decoded_replay_image *copy=malloc(sizeof *copy);if(!copy)return ENOMEM;*copy=*image;
 e=replay_times(copy,anchor,1);if(e){free(copy);return e;}
 struct ssx3_native_decoded_input *o=calloc(1,sizeof *o);if(!o){free(copy);return ENOMEM;}
 e=ssx3_native_input_timeline_restore(&o->timeline,&o->reader,&copy->timeline);
 if(e){free(copy);free(o);return e;}
 o->owns_timeline=1;o->has_committed=copy->has_committed;o->has_pending=copy->has_pending;
 memcpy(o->calibration,copy->calibration,sizeof o->calibration);memcpy(o->decoder,copy->decoder,sizeof o->decoder);memcpy(o->staged,copy->staged,sizeof o->staged);
 if(o->has_committed){o->committed=copy->committed;o->committed.generation=o->reader.generation;}
 if(o->has_pending){o->pending=copy->pending;o->pending.generation=o->reader.generation;}
 free(copy);*out=o;return 0;
}
struct replay_codec {unsigned char *bytes;size_t size,at;unsigned reading;};
static int replay_word(struct replay_codec *c,uint64_t *v,unsigned n)
{
 if(c->at>SIZE_MAX-n||c->at+n>c->size)return c->reading?EILSEQ:EOVERFLOW;
 if(c->reading){*v=0;for(unsigned i=0;i<n;i++)*v|=(uint64_t)c->bytes[c->at+i]<<(i*8);}
 else if(c->bytes)for(unsigned i=0;i<n;i++)c->bytes[c->at+i]=(unsigned char)(*v>>(i*8));
 c->at+=n;return 0;
}
static int replay_u32(struct replay_codec *c,uint32_t *v)
{uint64_t word=*v;int e=replay_word(c,&word,4);if(!e&&c->reading)*v=(uint32_t)word;return e;}
static int replay_u64(struct replay_codec *c,uint64_t *v)
{return replay_word(c,v,8);}
static int replay_i32(struct replay_codec *c,int32_t *v)
{uint32_t bits=0;if(!c->reading)memcpy(&bits,v,4);int e=replay_u32(c,&bits);if(!e&&c->reading)memcpy(v,&bits,4);return e;}
static int replay_float(struct replay_codec *c,float *v)
{uint32_t bits=0;if(!c->reading)memcpy(&bits,v,4);int e=replay_u32(c,&bits);if(!e&&c->reading)memcpy(v,&bits,4);return e;}
static int replay_controls_io(struct replay_codec *c,struct ssx3_native_game_controls *controls)
{
 int e=replay_i32(c,&controls->count);
 for(unsigned i=0;!e&&i<24;i++){struct ssx3_native_game_control *v=&controls->controls[i];uint64_t flags=0;
  if(!c->reading)flags=(uint64_t)v->pressed|((uint64_t)v->released<<8)|((uint64_t)v->active<<16)|((uint64_t)v->repeat<<24);
  e=replay_float(c,&v->value);if(!e)e=replay_word(c,&flags,4);if(!e)e=replay_i32(c,&v->repeat_delay);if(!e)e=replay_i32(c,&v->change_age);
  if(!e&&c->reading){v->pressed=(uint8_t)flags;v->released=(uint8_t)(flags>>8);v->active=(uint8_t)(flags>>16);v->repeat=(uint8_t)(flags>>24);}
 }
 return e;
}
int ssx3_native_decoded_replay_validate(const struct ssx3_native_decoded_replay_image *image)
{return replay_image_valid(image);}
int ssx3_native_replay_controls_pack(const struct ssx3_native_game_controls *in,unsigned char *out)
{
 if(!in||!out)return EINVAL;
 int e=replay_controls_valid(in);if(e)return e;
 struct ssx3_native_game_controls tmp=*in;
 struct replay_codec c={out,SSX3_REPLAY_CONTROLS_BYTES,0,0};
 return replay_controls_io(&c,&tmp);
}
int ssx3_native_replay_controls_unpack(const unsigned char *in,struct ssx3_native_game_controls *out)
{
 if(!in||!out)return EINVAL;
 struct ssx3_native_game_controls tmp={0};
 struct replay_codec c={(unsigned char *)in,SSX3_REPLAY_CONTROLS_BYTES,0,1};
 int e=replay_controls_io(&c,&tmp);if(!e)e=replay_controls_valid(&tmp);
 if(!e)*out=tmp;return e;
}
static int replay_state_io(struct replay_codec *c,struct ssx3_native_decoded_snapshot *state)
{
 int e=replay_u64(c,&state->sequence);if(!e)e=replay_u64(c,&state->begin_ns);if(!e)e=replay_u64(c,&state->end_ns);
 for(unsigned p=0;!e&&p<4;p++){uint64_t known=state->known[p];e=replay_word(c,&known,1);if(!e&&c->reading)state->known[p]=(uint8_t)known;}
 for(unsigned p=0;!e&&p<4;p++)e=replay_controls_io(c,&state->channels[p]);return e;
}
static int replay_observation_io(struct replay_codec *c,struct ssx3_native_input_observation *o)
{
 int e=replay_u64(c,&o->sequence);if(!e)e=replay_u64(c,&o->begin_ns);if(!e)e=replay_u64(c,&o->end_ns);
 for(unsigned p=0;!e&&p<4;p++){
  struct ssx3_native_controller_state *s=&o->state[p];struct ssx3_native_controller_result *r=&o->result[p];
  for(unsigned i=0;!e&&i<16;i++){uint64_t x=i<8?s->digital[i]:s->pressure[i-8];e=replay_word(c,&x,1);if(!e&&c->reading){if(i<8)s->digital[i]=(uint8_t)x;else s->pressure[i-8]=(uint8_t)x;}}
  for(unsigned i=0;!e&&i<4;i++){uint16_t bits=0;uint64_t x;if(!c->reading)memcpy(&bits,&s->axis[i],2);x=bits;e=replay_word(c,&x,2);if(!e&&c->reading){bits=(uint16_t)x;memcpy(&s->axis[i],&bits,2);}}
  uint32_t words[7]={0};if(!c->reading){words[0]=(uint32_t)r->host;words[1]=(uint32_t)r->rumble;words[2]=(uint32_t)r->absent_reason;words[3]=(uint32_t)r->cleanup;words[4]=(uint32_t)r->map;memcpy(&words[5],&r->native_error,4);words[6]=r->sample_count;}
  for(unsigned i=0;!e&&i<7;i++)e=replay_u32(c,&words[i]);
  if(!e&&c->reading){r->host=(ssx3_host_input_code)words[0];r->rumble=(ssx3_host_input_code)words[1];r->absent_reason=(ssx3_host_input_code)words[2];r->cleanup=(ssx3_host_input_code)words[3];r->map=(ssx3_host_input_map_code)words[4];memcpy(&r->native_error,&words[5],4);r->sample_count=words[6];}
 }
 return e;
}
static int replay_image_io(struct replay_codec *c,struct ssx3_native_decoded_replay_image *v)
{
 int e=replay_u32(c,&v->version);if(!e)e=replay_u32(c,&v->has_committed);if(!e)e=replay_u32(c,&v->has_pending);
 for(unsigned i=0;!e&&i<24;i++){e=replay_float(c,&v->calibration[i].threshold);if(!e)e=replay_float(c,&v->calibration[i].minimum);}
 for(unsigned i=0;!e&&i<4;i++)e=replay_controls_io(c,&v->decoder[i]);
 if(v->has_pending)for(unsigned i=0;!e&&i<4;i++)e=replay_controls_io(c,&v->staged[i]);
 if(!e&&v->has_committed)e=replay_state_io(c,&v->committed);
 if(!e&&v->has_pending)e=replay_state_io(c,&v->pending);
 if(!e)e=replay_u64(c,&v->lead_ns);
 if(!e)e=replay_u64(c,&v->timeline.next_sequence);if(!e)e=replay_u64(c,&v->timeline.last_end);if(!e)e=replay_u32(c,&v->timeline.count);if(!e)e=replay_u32(c,&v->timeline.claimed);if(!e)e=replay_u32(c,&v->timeline.has_last_end);
 if(!e&&(v->has_committed>1||v->has_pending>1||v->timeline.count>SSX3_NATIVE_INPUT_TIMELINE_CAPACITY))return EILSEQ;
 for(uint32_t i=0;!e&&i<v->timeline.count;i++)e=replay_observation_io(c,&v->timeline.records[i]);return e;
}
static uint32_t replay_hash(const unsigned char *p,size_t n)
{uint32_t h=2166136261u;for(size_t i=0;i<n;i++)h=(h^p[i])*16777619u;return h;}
int ssx3_native_decoded_input_replay_encode(const struct ssx3_native_decoded_replay_image *image,void **out,size_t *length)
{
 if(!image||!out||*out||!length)return EINVAL;int e=replay_image_valid(image);if(e)return e;
 struct ssx3_native_decoded_replay_image *copy=malloc(sizeof *copy);if(!copy)return ENOMEM;*copy=*image;
 struct replay_codec size={NULL,SIZE_MAX,16,0};e=replay_image_io(&size,copy);if(!e&&(size.at>UINT32_MAX-4))e=EOVERFLOW;
 size_t n=size.at+4;unsigned char *bytes=NULL;if(!e){bytes=calloc(1,n);if(!bytes)e=ENOMEM;}
 if(!e){memcpy(bytes,"SSX3DI01",8);struct replay_codec c={bytes,n,8,0};uint32_t version=1,total=(uint32_t)n;
  e=replay_u32(&c,&version);if(!e)e=replay_u32(&c,&total);if(!e)e=replay_image_io(&c,copy);
  if(!e&&c.at!=n-4)e=EILSEQ;if(!e){uint32_t hash=replay_hash(bytes,n-4);e=replay_u32(&c,&hash);}}
 free(copy);if(e){free(bytes);return e;}*out=bytes;*length=n;return 0;
}
int ssx3_native_decoded_input_replay_decode(const void *bytes,size_t length,struct ssx3_native_decoded_replay_image *out)
{
 if(!bytes||!out)return EINVAL;if(length<20||length>65536||memcmp(bytes,"SSX3DI01",8))return EILSEQ;
 struct replay_codec c={(unsigned char *)bytes,length,8,1};uint32_t version=0,total=0;int e=replay_u32(&c,&version);if(!e)e=replay_u32(&c,&total);
 if(e||version!=1||total!=length)return EILSEQ;
 struct replay_codec tail={(unsigned char *)bytes,length,length-4,1};uint32_t expected=0;e=replay_u32(&tail,&expected);if(e||expected!=replay_hash(bytes,length-4))return EBADMSG;
 struct ssx3_native_decoded_replay_image *image=calloc(1,sizeof *image);if(!image)return ENOMEM;
 e=replay_image_io(&c,image);if(!e&&c.at!=length-4)e=EILSEQ;if(!e)e=replay_image_valid(image);
 if(!e)*out=*image;free(image);return e;
}
