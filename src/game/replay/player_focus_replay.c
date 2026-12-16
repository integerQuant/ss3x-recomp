#include "replay/player_focus_replay.h"
#include "player/state/focus.h"
#include "grid/actors/actor_change_queue.h"
#include "grid/actors/script_actor_ops.h"
#include "replay/grid_replay_object.h"
#include "grid/objects/object.h"
#include "replay/replay_frames.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static void focus_word(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static uint32_t focus_read_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int focus_fail(struct ssx3_player_focus_replay_restore *o,int e)
{if(!o->error)o->error=e?e:EIO;return o->error;}
int ssx3_player_focus_replay_write(const struct ssx3_player_focus_list *focus,const struct ssx3_grid_actor_change_queue *q,struct ssx3_replay_frame *f)
{
 if(!focus||!q||q->focus!=focus||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(focus->snapshot_active||focus->frame.stage||q->update_failure)return EBUSY;
 if(focus->count>6||focus->state>q->capacity||focus->state>512||(!q->objects&&focus->state))return ENODATA;
 unsigned char published=0;
 for(size_t i=0;i<focus->count;i++){
  if(!focus->entries[i].box)return ENODATA;
  if(focus->entries[i].registered_published)published|=1u<<i;
  else if(f->timing!=SSX3_FRAME_RECOVERY||focus->current>=0)return ENODATA;
 }
 unsigned char p[4];uint32_t bits;memcpy(&bits,&focus->current,4);focus_word(p,bits);int e=ssx3_replay_frame_write(f,p,4);if(e)return e;
 if(f->timing==SSX3_FRAME_RECOVERY){
  unsigned char state[3]={(unsigned char)focus->count,published,focus->enabled};
  e=ssx3_replay_frame_write(f,state,sizeof state);if(e)return e;
 }
 for(size_t i=0;i<focus->count;i++)if(published&(1u<<i)){e=ssx3_replay_frame_write(f,focus->entries[i].registered_position,16);if(e)return e;}
 focus_word(p,focus->state);e=ssx3_replay_frame_write(f,p,4);if(e)return e;
 for(size_t i=0;i<focus->state;i++){if(!q->objects[i])return ENODATA;focus_word(p,q->objects[i]->draw.lighting_subject.handle);e=ssx3_replay_frame_write(f,p,4);if(e)return e;}
 return 0;
}
int ssx3_player_focus_replay_restore(struct ssx3_player_focus_replay_restore *o,struct ssx3_player_focus_list *focus,struct ssx3_grid_actor_change_queue *q,const struct ssx3_grid_script_actor_services *s,struct ssx3_replay_frame *f,int *completed)
{
 if(!o||!focus||!q||q->focus!=focus||!s||!s->world||!f||!completed||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;*completed=0;
 if(o->stage&&(o->focus!=focus||o->queue!=q||o->frame!=f))return EBUSY;if(o->error)return o->error;
 if(!o->stage){if(focus->snapshot_active||focus->frame.stage||q->update_failure)return EBUSY;if(focus->count>6||focus->state>q->capacity||(!q->objects&&focus->state))return ENODATA;
  focus->snapshot_active=1;o->focus=focus;o->queue=q;o->frame=f;o->stage=1;}
 unsigned char p[4];int e;
 if(o->stage==1){
  e=ssx3_replay_frame_read(f,p,4);if(e)return focus_fail(o,e);
  uint32_t bits=focus_read_word(p);int32_t current;memcpy(&current,&bits,4);
  unsigned all=(1u<<focus->count)-1u,published=all;uint8_t enabled=1;
  if(f->timing==SSX3_FRAME_RECOVERY){
   unsigned char state[3];e=ssx3_replay_frame_read(f,state,sizeof state);if(e)return focus_fail(o,e);
   if(state[0]!=focus->count||(state[1]&~all)||(current>=0&&state[1]!=all))return focus_fail(o,EILSEQ);
   published=state[1];enabled=state[2];
  }
  for(size_t i=0;i<focus->count;i++){
   struct ssx3_player_focus_entry *entry=&focus->entries[i];if(!entry->box)return focus_fail(o,ENODATA);
   if(published&(1u<<i)){e=ssx3_replay_frame_read(f,entry->registered_position,16);if(e)return focus_fail(o,e);}
   entry->registered_published=(published>>i)&1u;
  }
  focus->current=current;focus->enabled=enabled;o->stage=3;
 }
 if(o->stage==3){e=ssx3_replay_frame_read(f,p,4);if(e)return focus_fail(o,e);o->count=focus_read_word(p);if(o->count>512)return focus_fail(o,ERANGE);
  if(o->count){o->objects=calloc(o->count,sizeof *o->objects);o->flags=calloc(o->count,sizeof *o->flags);if(!o->objects||!o->flags)return focus_fail(o,ENOMEM);}o->stage=4;}
 while(o->read<o->count){e=ssx3_replay_frame_read(f,p,4);if(e)return focus_fail(o,e);
  struct ssx3_grid_object *object=ssx3_grid_replay_object(s->world,s->object_pool,focus_read_word(p));if(!object)return focus_fail(o,ENODATA);
  if(!ssx3_grid_object_query_retain(object))return focus_fail(o,EBUSY);o->objects[o->read]=object;o->flags[o->read]=object->draw.lighting_subject.flags;
  object->draw.lighting_subject.flags=(object->draw.lighting_subject.flags&~0x200u)|0x100u;object->spatial.kind=object->draw.lighting_subject.flags;++o->read;
 }
 for(size_t i=0;i<focus->state;i++)ssx3_grid_object_query_release(q->objects[i]);free(q->objects);q->objects=o->objects;q->capacity=o->count;focus->state=(uint32_t)o->count;
 o->objects=NULL;free(o->flags);focus->snapshot_active=0;memset(o,0,sizeof *o);*completed=1;return 0;
}
int ssx3_player_focus_replay_abort_continue(struct ssx3_player_focus_replay_restore *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!o->stage)return EINVAL;out->operation_error=o->error;
 for(size_t i=o->read;i>0;i--){struct ssx3_grid_object *object=o->objects?o->objects[i-1]:NULL;if(object){uint32_t now=object->draw.lighting_subject.flags;
  object->draw.lighting_subject.flags=now^((now^o->flags[i-1])&0x300u);object->spatial.kind=object->draw.lighting_subject.flags;ssx3_grid_object_query_release(object);}}
 free(o->objects);free(o->flags);o->focus->snapshot_active=0;memset(o,0,sizeof *o);out->completed=1;return 0;
}
