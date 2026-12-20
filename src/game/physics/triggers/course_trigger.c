#include "services/errors/diagnostics.h"
#include "physics/triggers/course_trigger.h"
#include "physics/triggers/course_trigger_data.h"
#include "physics/triggers/course_trigger_event.h"
#include "physics/triggers/course_trigger_record.h"
#include "physics/triggers/course_trigger_query.h"
#include "physics/triggers/course_trigger_shape.h"
#include "player/state/owner.h"
#include "gameplay/world/world.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "gameplay/views/layout.h"
#include "gameplay/views/controller.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_player_course_trigger_node {struct ssx3_course_trigger_record *record;struct ssx3_player_course_trigger_node *next;uint8_t added,seen;};
int ssx3_player_course_trigger_open(struct ssx3_player_course_trigger *o,struct ssx3_native_gameplay_state *game)
{
 if(!o||!game)return EINVAL;
 if(o->constructed||o->records||o->active[0]||o->active[1])return EBUSY;
 *o=(struct ssx3_player_course_trigger){.format_state=7,.constructed=1,.game=game};
 if(game->views){if(!game->views->controllers[0])return ENODATA;ssx3_game_view_controller_clear_trigger(game->views->controllers[0]);}
 return 0;
}
static void clear_active(struct ssx3_player_course_trigger *o)
{
 for(unsigned i=0;i<2;i++){
  struct ssx3_player_course_trigger_node *n=o->active[i];while(n){struct ssx3_player_course_trigger_node *next=n->next;free(n);n=next;}
  o->active[i]=NULL;
 }
}
static int reset_views(struct ssx3_player_course_trigger *o)
{
 if(!o->game||!o->game->views)return 0;
 struct ssx3_native_game_view_layout *views=o->game->views;
 if(!views->controllers[0])return ENODATA;ssx3_game_view_controller_clear_trigger(views->controllers[0]);
 if(views->camera_count>1){if(!views->controllers[1])return ENODATA;ssx3_game_view_controller_clear_trigger(views->controllers[1]);}
 return 0;
}
static int unload(struct ssx3_player_course_trigger *o);
/* 6C780: decode, reset record linkage, then 6B590 publication. The native
 * world borrow protects intrusive nodes through partial load/close. */
int ssx3_player_course_trigger_load(struct ssx3_player_course_trigger *o,struct ssx3_gameplay_world *w,const void *wire,size_t bytes)
{
 if(!o||!o->constructed||!w||!w->constructing||w->closing||!wire)return EINVAL;
 if(o->closing)return EBUSY;
 /* 6C730 clears lists/stacks before 6BF20, then 6ADC0 and 5AE90. */
 clear_active(o);for(unsigned i=0;i<2;i++)o->event_count[i]=o->event_current[i]=0;
 int e=unload(o);if(e)return e;
 o->format_state=7;e=reset_views(o);if(e)return e;
 struct ssx3_course_trigger_data data={0};e=ssx3_course_trigger_data_decode(&data,wire,bytes);if(e)return e;
 if(w->course_trigger_borrowers==UINT_MAX){ssx3_course_trigger_data_close(&data);return EOVERFLOW;}
 if(data.count){o->records=calloc(data.count,sizeof *o->records);if(!o->records){ssx3_course_trigger_data_close(&data);return ENOMEM;}}
 o->record_count=o->record_capacity=data.count;o->parameter_word=data.parameter_word;o->secondary_count=data.secondary_count;o->world=w;++w->course_trigger_borrowers;
 for(size_t i=0;i<data.count;i++){e=ssx3_course_trigger_record_open(&o->records[i],&data.records[i],&w->spatial);if(e)break;}
 ssx3_course_trigger_data_close(&data);if(e)o->load_error=e;return e;
}
static int unload(struct ssx3_player_course_trigger *o)
{
 o->closing=1;
 if(o->world){
  for(size_t i=0;i<o->record_count;i++)if(o->records[i]){int e=ssx3_course_trigger_record_unpublish(o->records[i],&o->world->spatial);if(e)return e;}
 }
 for(unsigned i=0;i<2;i++)o->event_count[i]=o->event_current[i]=0;
 if(o->world){
  for(size_t i=0;i<o->record_count;i++){int e=ssx3_course_trigger_record_close(&o->records[i],&o->world->spatial);if(e)return e;}
  if(!o->world->course_trigger_borrowers)return EINVAL;--o->world->course_trigger_borrowers;o->world=NULL;
 }
 clear_active(o);
 int e=reset_views(o);if(e)return e;
 free(o->records);o->records=NULL;o->record_count=o->record_capacity=0;
 o->format_state=7;o->parameter_word=0;o->secondary_count=0;o->load_error=o->update_error=0;o->closing=0;return 0;
}
int ssx3_player_course_trigger_unload(struct ssx3_player_course_trigger *o)
{if(!o)return EINVAL;if(!o->constructed)return 0;return unload(o);}
int ssx3_player_course_trigger_restart(struct ssx3_player_course_trigger *o,unsigned *stage,size_t *index)
{
 if(!o||!o->constructed||!stage||!index||o->closing||o->load_error||o->update_error)return EINVAL;
 if(!*stage){clear_active(o);for(unsigned i=0;i<2;i++)o->event_count[i]=o->event_current[i]=0;*stage=1;}
 if(*stage==1){int e=reset_views(o);if(e)return e;*index=0;*stage=2;}
 if(*stage==2){while(*index<o->record_count){struct ssx3_course_trigger_record *r=o->records[*index];if(!r||!o->world)return ENODATA;
  if((r->data.flags&2)&&!r->inserted){if(!ssx3_scene_spatial_insert(o->world->spatial.roots,&r->item,2,&r->bounds))return EIO;r->inserted=1;++o->world->spatial.revision;}
  else if(!(r->data.flags&2)&&r->inserted){int e=ssx3_course_trigger_record_unpublish(r,&o->world->spatial);if(e)return e;}
  ++*index;}*stage=3;}return 0;
}
int ssx3_player_course_trigger_reset(struct ssx3_player_course_trigger *o)
{
 if(!o||!o->constructed)return EINVAL;
 clear_active(o);
 for(unsigned i=0;i<2;i++)o->event_count[i]=o->event_current[i]=0;
 return unload(o);
}
int ssx3_player_course_trigger_close(struct ssx3_player_course_trigger *o)
{
 if(!o)return EINVAL;if(!o->constructed)return 0;
 int e=unload(o);if(e)return e;
 *o=(struct ssx3_player_course_trigger){0};return 0;
}
struct mark_context {struct ssx3_player_course_trigger *owner;const struct ssx3_player *player;unsigned index;};
static int mark_record(void *context,struct ssx3_scene_spatial_item *item)
{
 struct mark_context *m=context;if(item->kind!=4)return 0;
 struct ssx3_course_trigger_record *record=(struct ssx3_course_trigger_record *)((char *)item - offsetof(struct ssx3_course_trigger_record,item));
 int inside=0;int e=ssx3_course_trigger_shape_contains(&record->data,m->owner->game->world->render,&m->owner->game->process->player,m->player->motion.position,&inside);if(e||!inside)return e;
 struct ssx3_player_course_trigger_node *n=m->owner->active[m->index];
 for(;n;n=n->next)if(n->record==record){n->seen=1;return 0;}
 n=malloc(sizeof *n);if(!n)return ENOMEM;
 *n=(struct ssx3_player_course_trigger_node){record,m->owner->active[m->index],1,1};m->owner->active[m->index]=n;return 0;
}
/* 6C9B0 visits the live World even when the global record list is empty. */
int ssx3_player_course_trigger_update_bound(struct ssx3_player_course_trigger *o,struct ssx3_native_gameplay_state *game,const struct ssx3_player *p)
{
 if(!p)return EINVAL;if(!p->view_icon_class||!p->animation_events_enabled)return 0;
 if(!o||!o->constructed||o->closing||o->load_error||o->update_error||!game||!game->world)return ENODATA;
 if(o->world&&o->world!=game->world)return EINVAL;
 int index=p->local_human_index;if(index<0||index>=2)return ERANGE;
 for(struct ssx3_player_course_trigger_node *n=o->active[index];n;n=n->next)n->added=n->seen=0;
 struct ssx3_scene_spatial_box box;
 memcpy(box.minimum,p->motion.position,sizeof box.minimum);memcpy(box.maximum,p->motion.position,sizeof box.maximum);
 struct mark_context context={o,p,(unsigned)index};
 int e=ssx3_course_trigger_query_roots(game->world->spatial.roots,&box,mark_record,&context);if(e)goto fail;
 struct ssx3_player_course_trigger_node **slot=&o->active[index];
 while(*slot){
  struct ssx3_player_course_trigger_node *n=*slot;if(n->seen){slot=&n->next;continue;}
  uint32_t id=(uint32_t)n->record->data.id,count=o->event_count[index],j=0;
  while(j<count&&o->event_ids[index][j]!=id)++j;
  if(j<count){for(unsigned k=j+1;k<count;k++)o->event_ids[index][k-1]=o->event_ids[index][k];o->event_count[index]=--count;}
  const struct ssx3_course_trigger_event *event=NULL;
  if(!count)event=&n->record->data.exit;
  else if(o->event_ids[index][count-1]!=o->event_current[index]){
   uint32_t top=o->event_ids[index][count-1];
   for(struct ssx3_player_course_trigger_node *q=o->active[index];q;q=q->next)if((uint32_t)q->record->data.id==top){event=&q->record->data.enter;break;}
  }
  if(event){e=ssx3_course_trigger_event_dispatch(event,p,game);if(e)goto fail;}
  *slot=n->next;free(n);
 }
 for(struct ssx3_player_course_trigger_node *n=o->active[index];n;n=n->next)if(n->added){
  uint32_t count=o->event_count[index];if(count>=6){e=EOVERFLOW;goto fail;}
  uint32_t id=(uint32_t)n->record->data.id;o->event_ids[index][count]=id;o->event_count[index]=count+1;o->event_current[index]=id;
  e=ssx3_course_trigger_event_dispatch(&n->record->data.enter,p,game);if(e)goto fail;
 }
 return 0;
 fail:o->update_error=e;return e;
}

int ssx3_player_course_trigger_update(struct ssx3_player_course_trigger *o,
 const struct ssx3_gameplay_world *world,const struct ssx3_player *p)
{
 if(!p)return EINVAL;
 if(!p->view_icon_class||!p->animation_events_enabled)return 0;
 if(!o||!o->constructed||!world||!o->game||o->game->world!=world)return ENODATA;
 return ssx3_player_course_trigger_update_bound(o,o->game,p);
}

int ssx3_player_course_trigger_publish_mask(struct ssx3_player_course_trigger *o,uint32_t mask,size_t *cursor)
{
 if(!o||!o->constructed||!cursor)return EINVAL;
 if(o->closing||o->load_error)return o->load_error?o->load_error:EBUSY;
 if(*cursor>o->record_count)return EINVAL;
 if(!o->record_count)return 0;
 if(!o->world||o->world->closing||!o->records)return ENODATA;
 while(*cursor<o->record_count){struct ssx3_course_trigger_record *r=o->records[*cursor];if(!r)return ENODATA;
  int e=(r->data.flags&mask)?ssx3_course_trigger_record_publish(r,&o->world->spatial):ssx3_course_trigger_record_unpublish(r,&o->world->spatial);
  if(e){
   ssx3_diagnostic("trigger error=%d mask=%u row=%zu id=%d inserted=%u flags=%x shape=%d scale=%g,%g,%g",
    e,mask,*cursor,r->data.id,r->inserted,(unsigned)r->data.flags,r->data.shape,
    (double)r->data.scale[0],(double)r->data.scale[1],(double)r->data.scale[2]);
   return e;
  }
  ++*cursor;
 }
 return 0;
}
