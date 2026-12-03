#include "native_wscript_replay.h"
#include "native_wscript_process.h"
#include "native_wscript_missions.h"
#include "native_replay_frames.h"
#include "native_game_world_parent.h"
#include "native_wscript_program.h"
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
_Static_assert(sizeof(struct ssx3_wscript_event)==12,"WScript event size");
_Static_assert(offsetof(struct ssx3_wscript_event,value)==4,"WScript event payload offset");
_Static_assert(sizeof(((struct ssx3_wscript_process *)0)->challenge_messages)==0xc8,"WScript challenge ring size");
static void put(unsigned char *p,size_t o,const void *v,size_t n){memcpy(p+o,v,n);}
static void get(const unsigned char *p,size_t o,void *v,size_t n){memcpy(v,p+o,n);}
static int wr(struct ssx3_replay_frame *f,const void *p,unsigned n){return ssx3_replay_frame_write(f,p,n);}
static int rd(struct ssx3_replay_frame *f,void *p,unsigned n){return ssx3_replay_frame_read(f,p,n);}
static int wordw(struct ssx3_replay_frame *f,uint32_t x){return wr(f,&x,4);}
static int wordr(struct ssx3_replay_frame *f,uint32_t *x){return rd(f,x,4);}
static struct ssx3_grid_metadata *metadata(struct ssx3_wscript_process *p,unsigned n)
{struct ssx3_grid_metadata_parent *m=&p->map_process->parent->metadata;return m->slots&&n<m->count&&m->slots[n].state==3?m->slots[n].value:NULL;}
static int write_map(struct ssx3_wscript_process *,struct ssx3_replay_frame *,struct ssx3_world_section_map *,struct ssx3_grid_metadata *,unsigned);
static int write_value(struct ssx3_wscript_process *p,struct ssx3_replay_frame *f,const struct ssx3_world_map_value *v,struct ssx3_grid_metadata *m,unsigned depth)
{
 int e=wordw(f,v->type);if(e)return e;if(v->type==4)return write_map(p,f,v->value.map,m,depth+1);
 if(v->type==5){uint32_t id;e=ssx3_replay_frame_program_id(f,v->value.program,&id);if(e)return e;e=wordw(f,id);if(e)return e;return wordw(f,v->auxiliary);}return wordw(f,v->value.bits);
}
static int write_map(struct ssx3_wscript_process *p,struct ssx3_replay_frame *f,struct ssx3_world_section_map *m,struct ssx3_grid_metadata *meta,unsigned depth)
{
 if(!m||!m->buckets||depth>64)return EINVAL;uint32_t count=0;for(uint32_t i=0;i<=m->mask;i++)for(struct ssx3_world_map_bucket *b=&m->buckets[i];b;b=b->next)if(b->value.type){if(count==UINT32_MAX)return EOVERFLOW;count++;}
 uint32_t zero[2]={0,0};int e=wr(f,zero,8);if(e)return e;e=wordw(f,count);if(e)return e;
 for(uint32_t i=0;i<=m->mask;i++)for(struct ssx3_world_map_bucket *b=&m->buckets[i];b;b=b->next)if(b->value.type){e=write_value(p,f,&b->key,meta,depth);if(e)return e;e=write_value(p,f,&b->value,meta,depth);if(e)return e;}return 0;
}
static int read_map(struct ssx3_wscript_process *,struct ssx3_replay_frame *,struct ssx3_world_section_map **,struct ssx3_grid_metadata *,unsigned,unsigned);
static void value_clear(struct ssx3_world_map_value *v){struct ssx3_world_map_value empty={0};ssx3_world_map_value_assign(v,&empty);}
static int read_value(struct ssx3_wscript_process *p,struct ssx3_replay_frame *f,struct ssx3_world_map_value *v,struct ssx3_grid_metadata *m,unsigned depth)
{
 uint32_t type,x;int e=wordr(f,&type);if(e)return e;v->type=type;
 if(type==4)return read_map(p,f,&v->value.map,m,depth+1,32);
 if(type==5){e=wordr(f,&x);if(e)return e;e=ssx3_replay_frame_program_get(f,x,&v->value.program);if(e)return e;if(!ssx3_wscript_program_retain(v->value.program)){v->value.program=NULL;return EOVERFLOW;}return wordr(f,&v->auxiliary);}
 return wordr(f,&v->value.bits);
}
static int clear_map(struct ssx3_world_section_map *m,unsigned buckets)
{
 struct ssx3_world_section_map *fresh=NULL;int e=ssx3_world_section_map_open(&fresh,buckets);if(e)return e;
 struct ssx3_world_map_bucket *old=m->buckets;uint32_t mask=m->mask;m->buckets=fresh->buckets;m->mask=fresh->mask;fresh->buckets=old;fresh->mask=mask;ssx3_world_section_map_release(&fresh);return 0;
}
static int read_map_body(struct ssx3_wscript_process *p,struct ssx3_replay_frame *f,struct ssx3_world_section_map *map,struct ssx3_grid_metadata *meta,unsigned depth)
{
 if(depth>64)return EOVERFLOW;int e=clear_map(map,map->mask+1);if(e)return e;uint32_t ignored[2],count;e=rd(f,ignored,8);if(e)return e;e=wordr(f,&count);if(e)return e;if(count>f->bytes/16)return ERANGE;
 for(uint32_t i=0;i<count;i++){struct ssx3_world_map_value k={0},v={0};e=read_value(p,f,&k,meta,depth);if(!e)e=read_value(p,f,&v,meta,depth);if(!e)e=ssx3_world_section_map_assign(map,&k,&v);value_clear(&k);value_clear(&v);if(e)return e;}return 0;
}
static int read_map(struct ssx3_wscript_process *p,struct ssx3_replay_frame *f,struct ssx3_world_section_map **out,struct ssx3_grid_metadata *meta,unsigned depth,unsigned buckets)
{
 if(depth>64)return EOVERFLOW;int e=ssx3_world_section_map_open(out,buckets);if(e)return e;return read_map_body(p,f,*out,meta,depth);
}
static void prefix_write(struct ssx3_wscript_process *p,unsigned char *b)
{
 memset(b,0,0x28c);put(b,0,&p->selected_player,4);
 for(unsigned i=0;i<5;i++){size_t o=4+12*i;put(b,o,&p->frame_flags[i],1);put(b,o+4,p->frame_flag_arguments[i],8);}
 put(b,0x40,&p->event_count,4);for(unsigned i=0;i<32;i++){size_t o=0x44+12*i;put(b,o,&p->events[i].kind,4);put(b,o+4,&p->events[i].value,8);}
 put(b,0x1c4,&p->challenge_messages,0xc8);
}
static void prefix_read(struct ssx3_wscript_process *p,const unsigned char *b)
{
 get(b,0,&p->selected_player,4);for(unsigned i=0;i<5;i++){size_t o=4+12*i;get(b,o,&p->frame_flags[i],1);get(b,o+4,p->frame_flag_arguments[i],8);}
 get(b,0x40,&p->event_count,4);for(unsigned i=0;i<32;i++){size_t o=0x44+12*i;get(b,o,&p->events[i].kind,4);get(b,o+4,&p->events[i].value,8);}get(b,0x1c4,&p->challenge_messages,0xc8);
}
static int admit(struct ssx3_wscript_process *p)
{if(!p||!p->frame_constructed||!p->map_process||!p->map_process->parent)return EINVAL;if(p->vm_depth||p->vm_continuation||p->mission_frame.active||p->frame_transition_error||p->frame_transition_stage||p->challenge_ui_error||p->challenge_ui_stage||p->challenge_ui_stack_pending||p->challenge_failure.stage||p->cancel_sound.stage||p->challenge_enter_stage||p->course_exit_stage||(p->course_reset_stage&&p->course_reset_stage!=6)||p->mission_current||p->mission_child_current||p->current_object||p->current_trick)return EBUSY;return 0;}
static int list_write(struct ssx3_wscript_process *p,struct ssx3_replay_frame *f,struct ssx3_wscript_mission_node *n)
{
 uint32_t count=0;for(struct ssx3_wscript_mission_node *a=n;a;a=a->next){if(count==INT32_MAX)return EOVERFLOW;count++;}int e=wordw(f,count);if(e)return e;
 for(;n;n=n->next){if(n->definition.child_count>INT32_MAX)return EOVERFLOW;uint32_t words[4]={(uint32_t)n->state,(uint32_t)n->definition.child_count,(uint32_t)n->current_child,0};e=wordw(f,(uint32_t)n->definition.source_kind);if(e)return e;e=wr(f,words,16);if(e)return e;e=wordw(f,n->runtime_values!=NULL);if(e)return e;
  if(n->runtime_values){struct ssx3_grid_metadata *m=metadata(p,(unsigned)n->section);e=write_map(p,f,n->runtime_values,m,0);if(e)return e;}
  for(size_t i=0;i<n->definition.child_count;i++){e=wordw(f,(uint32_t)n->definition.children[i].state);if(e)return e;}}
 return 0;
}
int ssx3_wscript_replay_write(struct ssx3_wscript_process *p,struct ssx3_replay_frame *f)
{
 int e=admit(p);if(e)return e;if(!f)return EINVAL;if(p->event_count<0||p->event_count>32||p->challenge_messages.read<0||p->challenge_messages.read>=16||p->challenge_messages.write<0||p->challenge_messages.write>=16||p->challenge_reset_count<0||p->challenge_reset_count>64)return ERANGE;if(f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return ENOTSUP;unsigned char prefix[0x28c];prefix_write(p,prefix);e=wr(f,prefix,sizeof prefix);if(e)return e;
 int32_t tracker[67]={p->challenge_reset_selector,p->challenge_reset_value,p->challenge_reset_count};memcpy(tracker+3,p->challenge_reset_values,256);e=wr(f,tracker,sizeof tracker);if(e)return e;
 e=list_write(p,f,p->mission_active);if(e)return e;e=list_write(p,f,p->mission_pending);if(e)return e;
 uint32_t count=0;for(unsigned i=0;i<50;i++)if(p->map_process->sections.slots[i])count++;e=wordw(f,count);if(e)return e;
 for(unsigned i=0;i<50;i++){struct ssx3_world_section_map_owner *slot=p->map_process->sections.slots[i];if(slot){e=wordw(f,i);if(e)return e;struct ssx3_grid_metadata *m=metadata(p,i);e=write_map(p,f,slot->map,m,0);if(e)return e;}}return 0;
}
static void append(struct ssx3_wscript_mission_node **head,struct ssx3_wscript_mission_node *n)
{while(*head)head=&(*head)->next;n->next=NULL;*head=n;}
static struct ssx3_wscript_mission_node *take(struct ssx3_wscript_mission_node **head,int32_t id)
{while(*head&&(*head)->definition.source_kind!=id)head=&(*head)->next;if(!*head)return NULL;struct ssx3_wscript_mission_node *n=*head;*head=n->next;n->next=NULL;return n;}
static int read_list(struct ssx3_wscript_process *p,struct ssx3_replay_frame *f,struct ssx3_wscript_mission_node **destination)
{
 uint32_t count,id,w[4],present;int e=wordr(f,&count);if(e)return e;if(count>INT32_MAX||count>f->bytes/24)return ERANGE;
 for(uint32_t i=0;i<count;i++){
  e=wordr(f,&id);if(e)return e;struct ssx3_wscript_mission_node *n=take(&p->mission_standby,(int32_t)id);if(!n)return ENOENT;
  e=rd(f,w,16);if(e)goto failed;n->state=(int32_t)w[0];n->current_child=(int32_t)w[2];if(w[1]!=n->definition.child_count){e=ERANGE;goto failed;}
  ssx3_world_section_map_release(&n->runtime_values);e=wordr(f,&present);if(e)goto failed;
  if(present){struct ssx3_grid_metadata *m=metadata(p,(unsigned)n->section);e=read_map(p,f,&n->runtime_values,m,0,8);if(e)goto failed;}
  for(size_t j=0;j<n->definition.child_count;j++){e=wordr(f,&w[0]);if(e)goto failed;n->definition.children[j].state=(int32_t)w[0];}
  append(destination,n);continue;
 failed:n->next=p->mission_standby;p->mission_standby=n;return e;
 }
 return 0;
}
int ssx3_wscript_replay_restore(struct ssx3_wscript_process *p,struct ssx3_replay_frame *f)
{
 int e=admit(p);if(e)return e;if(!f)return EINVAL;if(f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return ENOTSUP;unsigned char prefix[0x28c];e=rd(f,prefix,sizeof prefix);if(e)return e;
 int32_t event_count,ring_read,ring_write;get(prefix,0x40,&event_count,4);get(prefix,0x1c4,&ring_read,4);get(prefix,0x1c8,&ring_write,4);if(event_count<0||event_count>32||ring_read<0||ring_read>=16||ring_write<0||ring_write>=16)return ERANGE;prefix_read(p,prefix);
 int32_t tracker[67];e=rd(f,tracker,sizeof tracker);if(e)return e;if(tracker[2]<0||tracker[2]>64)return ERANGE;p->challenge_reset_selector=tracker[0];p->challenge_reset_value=tracker[1];p->challenge_reset_count=tracker[2];memcpy(p->challenge_reset_values,tracker+3,256);
 while(p->mission_active){struct ssx3_wscript_mission_node *n=p->mission_active;p->mission_active=n->next;n->state=0;n->next=p->mission_standby;p->mission_standby=n;}
 while(p->mission_pending){struct ssx3_wscript_mission_node *n=p->mission_pending;p->mission_pending=n->next;n->state=0;n->next=p->mission_standby;p->mission_standby=n;}
 e=read_list(p,f,&p->mission_active);if(e)return e;e=read_list(p,f,&p->mission_pending);if(e)return e;
 for(unsigned i=0;i<50;i++){struct ssx3_world_section_map_owner *o=p->map_process->sections.slots[i];if(o){if(!o->map)return EINVAL;e=clear_map(o->map,64);if(e)return e;}}
 uint32_t count,id;e=wordr(f,&count);if(e)return e;if(count>50)return ERANGE;
 for(uint32_t i=0;i<count;i++){e=wordr(f,&id);if(e)return e;if(id>=50||!p->map_process->sections.slots[id]||!p->map_process->sections.slots[id]->map)return ERANGE;
  struct ssx3_grid_metadata *m=metadata(p,id);e=read_map_body(p,f,p->map_process->sections.slots[id]->map,m,0);if(e)return e;}
 p->current_object=NULL;p->current_impact=NULL;p->current_contact=NULL;p->mission_current=NULL;p->mission_child_current=NULL;return 0;
}
