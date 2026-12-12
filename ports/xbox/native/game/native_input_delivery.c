#include "native_player_causal_replay.h"
#include "native_replay_file.h"
#include "native_input_delivery.h"
#include "native_control_snapshot.h"
#include "native_input_consumer.h"
#include "native_ui_input.h"
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>
#include <errno.h>
struct ssx3_native_input_deferred {
 struct ssx3_native_input_deferred *next;
 struct ssx3_native_ui_controller binding;
 struct ssx3_native_game_controls controls;
};
static int same_binding(const struct ssx3_native_ui_controller *a,const struct ssx3_native_ui_controller *b)
{return a->source==b->source&&a->device==b->device&&a->actions==b->actions&&a->source_port==b->source_port;}
static void append(struct ssx3_native_input_backlog *q,struct ssx3_native_input_deferred *n)
{
 if(q->last)q->last->next=n;else q->first=n;
 q->last=n;n->next=NULL;
}
int ssx3_native_input_backlog_push(struct ssx3_native_input_backlog *q,const struct ssx3_native_ui_controller *input)
{
 if(!q||!input||input->source_port>=4||!input->controls||input->controls->count<0||input->controls->count>24)return EINVAL;
 if(q->last&&!same_binding(&q->last->binding,input))return ESTALE;
 struct ssx3_native_input_deferred *n=malloc(sizeof *n);if(!n)return ENOMEM;
 n->binding=*input;n->binding.controls=NULL;n->controls=*input->controls;append(q,n);return 0;
}
int ssx3_native_input_backlog_view(const struct ssx3_native_input_backlog *q,struct ssx3_native_ui_controller *input)
{
 if(!q||!input)return EINVAL;if(!q->first)return ENODATA;
 if(!same_binding(&q->first->binding,input))return ESTALE;
 input->controls=&q->first->controls;return 0;
}
static int equivalent_hold(const struct ssx3_native_game_controls *a,const struct ssx3_native_game_controls *b)
{
 if(a->count!=b->count||a->count<0||a->count>24)return 0;
 for(int32_t i=0;i<a->count;i++){
  const struct ssx3_native_game_control *x=&a->controls[i],*y=&b->controls[i];
  if(x->pressed||x->released||x->repeat||y->pressed||y->released||y->repeat||
     x->active!=y->active||memcmp(&x->value,&y->value,sizeof x->value))return 0;
 }
 return 1;
}
void ssx3_native_input_backlog_read(struct ssx3_native_input_backlog *q,const struct ssx3_native_game_controls *newer)
{
 if(!q||!q->first)return;
 struct ssx3_native_input_deferred *n=q->first;q->first=n->next;if(!q->first)q->last=NULL;
 if(newer&&!equivalent_hold(q->last?&q->last->controls:&n->controls,newer)){n->controls=*newer;append(q,n);}
 else free(n);
}
void ssx3_native_input_backlog_move(struct ssx3_native_input_backlog *to,struct ssx3_native_input_backlog *from)
{
 if(!to||!from||to==from||!from->first)return;
 if(to->last)to->last->next=from->first;else to->first=from->first;
 to->last=from->last;from->first=from->last=NULL;
}
int ssx3_native_input_backlog_cancel(struct ssx3_native_input_backlog *q,uint64_t *cancelled)
{
 if(!q||!cancelled)return EINVAL;
 while(q->first){
  if(*cancelled==UINT64_MAX)return EOVERFLOW;
  ssx3_native_input_backlog_read(q,NULL);++*cancelled;
 }
 return 0;
}
static atomic_uint_fast64_t next_generation=1;
int ssx3_native_input_delivery_init(struct ssx3_native_input_delivery *o)
{
 if(!o)return EINVAL;if(o->backlog.first||o->backlog.last||o->active||o->token||(o->generation&&!o->retiring))return EBUSY;
 for(unsigned i=0;i<4;i++)if(o->seen[i])return EBUSY;
 uint_fast64_t generation=atomic_load(&next_generation);
 for(;;){if(generation==UINT64_MAX)return EOVERFLOW;if(atomic_compare_exchange_weak(&next_generation,&generation,generation+1))break;}
 *o=(struct ssx3_native_input_delivery){.generation=generation};return 0;
}
int ssx3_native_input_delivery_begin(struct ssx3_native_input_delivery *o,struct ssx3_native_control_snapshot *snapshot,unsigned port,
 struct ssx3_native_game_controls *out,struct ssx3_native_input_delivery_loan *loan)
{
 if(!o||!snapshot||!out||!loan||port>=4||loan->snapshot||loan->token||loan->generation)return EINVAL;
 if(!o->generation)return EINVAL;if(o->retiring)return ECANCELED;if(o->token||o->active)return EBUSY;
 const struct ssx3_native_game_controls *source=ssx3_native_control_snapshot_channel(snapshot,port);
 if(!source||source->count<0||source->count>24)return EINVAL;if(o->next_token==UINT64_MAX)return EOVERFLOW;
 int e=ssx3_native_control_snapshot_retain(snapshot);if(e)return e;
 unsigned held=o->seen[port]==snapshot;
 struct ssx3_native_game_controls view={.count=source->count};
 if(source->count)memcpy(view.controls,source->controls,(size_t)source->count*sizeof *view.controls);
 if(held)for(int32_t i=0;i<view.count;i++)view.controls[i].pressed=view.controls[i].released=view.controls[i].repeat=0;
 o->active=snapshot;o->port=port;o->token=++o->next_token;
 *loan=(struct ssx3_native_input_delivery_loan){snapshot,o->generation,o->token,port,held};*out=view;return 0;
}
int ssx3_native_input_delivery_finish(struct ssx3_native_input_delivery *o,struct ssx3_native_input_delivery_loan *loan,unsigned selected)
{
 if(!o||!loan||selected>1||!o->token||loan->generation!=o->generation||loan->token!=o->token||
    loan->snapshot!=o->active||loan->port!=o->port||loan->port>=4)return EINVAL;
 if(selected){ssx3_native_control_snapshot_release(&o->seen[loan->port]);o->seen[loan->port]=loan->snapshot;}
 else ssx3_native_control_snapshot_release(&loan->snapshot);
 o->active=NULL;o->token=0;o->port=0;*loan=(struct ssx3_native_input_delivery_loan){0};return 0;
}
int ssx3_native_input_delivery_retire(struct ssx3_native_input_delivery *o)
{
 if(!o)return EINVAL;o->retiring=1;if(o->token||o->active)return EBUSY;
 if(o->backlog.first||o->backlog.last)return EBUSY;
 for(unsigned i=0;i<4;i++)ssx3_native_control_snapshot_release(&o->seen[i]);return 0;
}
int ssx3_native_input_backlog_capture(const struct ssx3_native_input_backlog *q,
 const struct ssx3_native_ui_controller *input,struct ssx3_player_causal_replay_roster *r)
{
 if(!q||!input||!r||r->rows||r->count)return EINVAL;
 size_t n=0;const struct ssx3_native_input_deferred *last=NULL;
 for(const struct ssx3_native_input_deferred *p=q->first;p;p=p->next){
  if(!same_binding(&p->binding,input))return ESTALE;
  if(++n>SSX3_REPLAY_MAX_BYTES/sizeof *r->rows)return ENOSPC;
  last=p;
 }
 if(last!=q->last)return ESTALE;
 if(!n)return 0;
 r->rows=calloc(n,sizeof *r->rows);if(!r->rows)return ENOMEM;
 for(const struct ssx3_native_input_deferred *p=q->first;p;p=p->next)r->rows[r->count++].controls=p->controls;
 return 0;
}
int ssx3_native_input_backlog_restore(struct ssx3_native_input_backlog *q,
 const struct ssx3_native_ui_controller *input,const struct ssx3_player_causal_replay_roster *r)
{
 if(!q||!input||!r||r->group>=6||r->port!=input->source_port||!r->actions||
    !!r->count!=!!r->rows||r->count>SSX3_REPLAY_MAX_BYTES/sizeof *r->rows)return EINVAL;
 if(q->first||q->last)return EBUSY;
 void *actions=NULL;size_t n=0;
 int e=ssx3_player_causal_replay_actions(input->actions,&actions,&n);if(e)return e;
 if(n!=r->actions_size||memcmp(actions,r->actions,n))e=ESTALE;
 free(actions);if(e)return e;
 struct ssx3_native_input_backlog pending={0};
 struct ssx3_native_ui_controller view=*input;
 for(size_t i=0;i<r->count;i++){
  unsigned char packed[SSX3_REPLAY_CONTROLS_BYTES];
  view.controls=&r->rows[i].controls;
  e=ssx3_native_replay_controls_pack(view.controls,packed);
  if(!e&&(r->rows[i].revision||r->rows[i].end_ns))e=EILSEQ;
  if(!e)e=ssx3_native_input_backlog_push(&pending,&view);
  if(e){uint64_t discarded=0;ssx3_native_input_backlog_cancel(&pending,&discarded);return e;}
 }
 ssx3_native_input_backlog_move(q,&pending);return 0;
}
