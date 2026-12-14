#include "replay/player_replay_aux.h"
#include "replay/replay_frames.h"
#include "frontend/scenes/mesh_scene.h"
#include "gameplay/metrics/metrics.h"
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int ssx3_player_replay_scene_write(struct ssx3_replay_frame *f,const struct ssx3_menu_mesh_scene *s)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!s||(s->pose_count&&!s->bone_transforms))return EINVAL;
 if(s->pose_count>UINT32_MAX/32u)return EOVERFLOW;
 return ssx3_replay_frame_write(f,s->bone_transforms,(uint32_t)s->pose_count*32u);
}
int ssx3_player_replay_scene_read(struct ssx3_replay_frame *f,struct ssx3_menu_mesh_scene *s)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!s||(s->pose_count&&!s->bone_transforms))return EINVAL;
 if(s->pose_count>UINT32_MAX/32u)return EOVERFLOW;
 return ssx3_replay_frame_read(f,s->bone_transforms,(uint32_t)s->pose_count*32u);
}
#define TRICK_FIELDS(X) \
 X(flags) X(previous_air) X(previous_ground) X(air_state) X(ground_state) \
 X(score) X(multiplier) X(chain_score) X(air_time) X(ground_time) X(secondary_time) \
 X(rotation_primary) X(rotation_secondary) X(value_34) X(value_38) X(value_3c) X(value_40) \
 X(value_44) X(value_48) X(value_4c) X(value_50) X(flag_54) X(recent_tricks) \
 X(value_64) X(mode_68) X(value_6c) X(value_70) X(value_74) X(value_78) X(bonus_score) \
 X(value_80) X(value_84) X(value_88) X(value_8c) X(value_90)
#define RESULT_FIELDS(X) \
 X(rotation_degrees) X(source_fc) X(source_100) X(trick_count) X(source_108) X(source_10c) \
 X(source_110) X(source_114) X(wipeouts) X(knockdowns) X(wipeout_secondary) X(statistic_34) \
 X(statistic_24) X(chain_trick_total) X(trick_categories) X(longest_chain_count) X(longest_chain_score) \
 X(best_trick_score) X(best_trick_first) X(best_trick_second) X(total_score) X(base_score) \
 X(wipeout_cost) X(contact_cost) X(source_138) X(grab_time) X(source_144) X(source_148) \
 X(source_14c) X(source_150) X(maximum_speed) X(maximum_filtered_speed) X(total_speed) \
 X(speed_samples)
struct pack {unsigned char *bytes;size_t size,used;int read;};
static int member(struct pack *p,void *v,size_t n)
{
 if(n>p->size-p->used)return EOVERFLOW;
 if(p->read)memcpy(v,p->bytes+p->used,n);else memcpy(p->bytes+p->used,v,n);
 p->used+=n;return 0;
}
#define PACK_FIELD(field) do {e=member(&pack,&v->field,sizeof v->field);if(e)return e;} while(0);
static int metrics_pack(struct ssx3_rider_metrics *m,unsigned char bytes[0x1a4],int read)
{
 struct pack pack={bytes,0x1a4,0,read};int e;
 struct ssx3_rider_trick_state *v=&m->trick;TRICK_FIELDS(PACK_FIELD)
 e=member(&pack,&m->chain_count,4);if(e)return e;
 e=member(&pack,&m->chain_bonus,4);if(e)return e;
 e=member(&pack,&m->chain_deadline,4);if(e)return e;
 for(unsigned i=0;i<10;i++){
  e=member(&pack,&m->history[i].first,4);if(e)return e;
  e=member(&pack,&m->history[i].second,4);if(e)return e;
 }
 e=member(&pack,&m->history_cursor,4);if(e)return e;
 {struct ssx3_game_result *v=&m->statistics;RESULT_FIELDS(PACK_FIELD)}
 e=member(&pack,&m->filtered_speed,4);if(e)return e;
 e=member(&pack,&m->statistics.source_130,4);if(e)return e;
 return member(&pack,&m->statistics.source_134,4);
}
#undef PACK_FIELD
int ssx3_player_replay_metrics_write(struct ssx3_replay_frame *f,const struct ssx3_rider_metrics *m)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!m)return EINVAL;
 unsigned char bytes[0x1a4]={0};struct ssx3_rider_metrics v=*m;
 int e=metrics_pack(&v,bytes,0);if(e)return e;
 return ssx3_replay_frame_write(f,bytes,sizeof bytes);
}
int ssx3_player_replay_metrics_read(struct ssx3_replay_frame *f,struct ssx3_rider_metrics *m)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!m)return EINVAL;
 unsigned char bytes[0x1a4];int e=ssx3_replay_frame_read(f,bytes,sizeof bytes);if(e)return e;
 struct ssx3_rider_metrics v=*m;e=metrics_pack(&v,bytes,1);if(e)return e;
 m->trick=v.trick;m->chain_count=v.chain_count;m->chain_bonus=v.chain_bonus;
 m->chain_deadline=v.chain_deadline;memcpy(m->history,v.history,sizeof m->history);
 m->history_cursor=v.history_cursor;m->statistics=v.statistics;m->filtered_speed=v.filtered_speed;
 return 0;
}
#include "frontend/animation/owner.h"
static int block(struct ssx3_replay_frame *f,void *bytes,uint32_t n,int read)
{return read?ssx3_replay_frame_read(f,bytes,n):ssx3_replay_frame_write(f,bytes,n);}
static int animation_fields(struct ssx3_replay_frame *f,struct ssx3_menu_animation_owner *o,int read)
{
 unsigned char b[0x50]={0};int e;
 if(read){e=block(f,b,sizeof b,1);if(e)return e;}
 if(!read){
  memcpy(b,o->current,24);b[0x18]=o->transform_enabled;
  memcpy(b+0x1c,&o->transform_parameter,4);memcpy(b+0x20,o->mask,8);memcpy(b+0x30,o->transform,32);
  return block(f,b,sizeof b,0);
 }
 memcpy(o->current,b,24);o->transform_enabled=b[0x18];
 memcpy(&o->transform_parameter,b+0x1c,4);memcpy(o->mask,b+0x20,8);memcpy(o->transform,b+0x30,32);return 0;
}
static int node_fields(struct ssx3_replay_frame *f,struct ssx3_menu_animation_node *n,int read)
{
 int e;unsigned char channels[0x54]={0};
 e=block(f,&n->identifier,4,read);if(e)return e;
 if(read){e=block(f,channels,sizeof channels,1);if(e)return e;}
 for(unsigned i=0;i<3;i++){
  unsigned char *c=channels+i*0x1c;
  if(read){
   memcpy(&n->channel[i].clip_selector,c,4);memcpy(&n->channel[i].time,c+4,4);
   memcpy(&n->channel[i].speed,c+8,4);memcpy(&n->channel[i].end_time,c+12,4);
   memcpy(&n->channel[i].weight,c+16,4);n->channel[i].enabled=c[20];memcpy(&n->channel[i].mode,c+24,4);
  }else{
   memcpy(c,&n->channel[i].clip_selector,4);memcpy(c+4,&n->channel[i].time,4);
   memcpy(c+8,&n->channel[i].speed,4);memcpy(c+12,&n->channel[i].end_time,4);
   memcpy(c+16,&n->channel[i].weight,4);c[20]=n->channel[i].enabled;memcpy(c+24,&n->channel[i].mode,4);
  }
 }
 if(!read){e=block(f,channels,sizeof channels,0);if(e)return e;}
#define NODE_BLOCK(field,size) do {e=block(f,&n->field,size,read);if(e)return e;} while(0)
 NODE_BLOCK(transform,0x20);NODE_BLOCK(transform_enabled,1);NODE_BLOCK(priority,4);NODE_BLOCK(mask,8);
 NODE_BLOCK(transform_parameter,4);NODE_BLOCK(gain,4);NODE_BLOCK(target_gain,4);NODE_BLOCK(transition_remaining,4);
 NODE_BLOCK(transition_removes,1);NODE_BLOCK(fade_out,4);NODE_BLOCK(fade_in,4);
 {unsigned char events[16];
  if(!read){memcpy(events,&n->event_active,8);memcpy(events+8,&n->event_new,8);}
  e=block(f,events,16,read);if(e)return e;
  if(read){memcpy(&n->event_active,events,8);memcpy(&n->event_new,events+8,8);}
 }
 NODE_BLOCK(events_wrapped,1);NODE_BLOCK(changed,1);
#undef NODE_BLOCK
 return 0;
}
static void clear_list(struct ssx3_menu_animation_list *l)
{
 while(l->head){
  struct ssx3_menu_animation_node *n=l->head;l->head=n->next;
  while(n->modifiers){struct ssx3_menu_animation_modifier *m=n->modifiers;n->modifiers=m->next;free(m);}
  free(n);
 }
 l->count=0;
}
int ssx3_player_replay_animation_write(struct ssx3_replay_frame *f,const struct ssx3_menu_animation_owner *o)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!o||!o->lists||!o->scene)return EINVAL;
 int e=animation_fields(f,(struct ssx3_menu_animation_owner *)o,0);if(e)return e;
 for(unsigned i=0;i<6;i++){
  const struct ssx3_menu_animation_list *l=&o->lists[i];
  e=ssx3_replay_frame_write(f,&l->count,4);if(e)return e;
  const struct ssx3_menu_animation_node *n=l->head;
  for(uint32_t j=0;j<l->count;j++){
   if(!n)return EINVAL;
   e=node_fields(f,(struct ssx3_menu_animation_node *)n,0);if(e)return e;
   uint32_t count=0;
   for(const struct ssx3_menu_animation_modifier *m=n->modifiers;m;m=m->next){if(count==UINT32_MAX)return EOVERFLOW;count++;}
   e=ssx3_replay_frame_write(f,&count,4);if(e)return e;
   for(const struct ssx3_menu_animation_modifier *m=n->modifiers;m;m=m->next){
    unsigned char raw[16]={0};memcpy(raw,&m->key,4);raw[4]=m->is_filter;memcpy(raw+8,&m->value,4);
    e=ssx3_replay_frame_write(f,raw,16);if(e)return e;
   }
   n=n->next;
  }
  if(n)return EINVAL;
 }
 return 0;
}
int ssx3_player_replay_animation_read(struct ssx3_replay_frame *f,struct ssx3_menu_animation_owner *o)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!o||!o->lists||!o->scene)return EINVAL;
 struct ssx3_menu_animation_owner staged=*o;
 int e=animation_fields(f,&staged,1);if(e)return e;
 memcpy(o->current,staged.current,sizeof o->current);o->transform_enabled=staged.transform_enabled;
 o->transform_parameter=staged.transform_parameter;memcpy(o->mask,staged.mask,sizeof o->mask);
 memcpy(o->transform,staged.transform,sizeof o->transform);
 for(unsigned i=0;i<6;i++){
  struct ssx3_menu_animation_list *l=&o->lists[i];clear_list(l);
  uint32_t count;e=ssx3_replay_frame_read(f,&count,4);if(e)return e;
  struct ssx3_menu_animation_node **tail=&l->head;
  for(uint32_t j=0;j<count;j++){
   uint32_t remaining;e=ssx3_replay_frame_remaining(f,&remaining);if(e)return e;if(!remaining)return ENODATA;
   struct ssx3_menu_animation_node *n=calloc(1,sizeof *n);if(!n)return ENOMEM;
   e=node_fields(f,n,1);if(e){free(n);return e;}
   uint32_t modifiers;e=ssx3_replay_frame_read(f,&modifiers,4);
   if(e){free(n);return e;}
   struct ssx3_menu_animation_modifier **mtail=&n->modifiers;
   for(uint32_t k=0;k<modifiers;k++){
    e=ssx3_replay_frame_remaining(f,&remaining);if(e)break;if(!remaining){e=ENODATA;break;}
    struct ssx3_menu_animation_modifier *m=calloc(1,sizeof *m);if(!m){e=ENOMEM;break;}
    *mtail=m;mtail=&m->next;
    unsigned char raw[16];e=ssx3_replay_frame_read(f,raw,16);if(e)break;
    memcpy(&m->key,raw,4);m->is_filter=raw[4];memcpy(&m->value,raw+8,4);
   }
   if(e){
    while(n->modifiers){struct ssx3_menu_animation_modifier *m=n->modifiers;n->modifiers=m->next;free(m);}
    free(n);return e;
   }
   *tail=n;tail=&n->next;l->count++;
  }
 }
 return 0;
}
#include "physics/contacts/contact_physics.h"
#define CONTACT_FIELDS(X) X(contact_point) X(origin) X(axis) X(previous_position) X(sample_position) X(sample_direction) X(initial_position) X(initial_direction) X(contact_selector) X(contact_coordinates) X(surface_kind) X(surface_detail) X(depth) X(depth_reference) X(scalar_9c) X(scalar_a4) X(extent) X(state)
#define CONTACT_PACK(field) do {e=member(&pack,&v->field,sizeof v->field);if(e)return e;} while(0);
static int contact_pack(struct ssx3_player_contact_physics *v,unsigned char bytes[0xb0],int read)
{struct pack pack={bytes,0xb0,0,read};int e;CONTACT_FIELDS(CONTACT_PACK) return pack.used>0xaf?EOVERFLOW:0;}
#undef CONTACT_PACK
int ssx3_player_replay_contact_write(struct ssx3_replay_frame *f,const struct ssx3_player_contact_physics *p)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!p)return EINVAL;
 unsigned char bytes[0xb0]={0};
 int e=contact_pack((struct ssx3_player_contact_physics *)p,bytes,0);if(e)return e;
 bytes[0xaf]=(unsigned char)((p->replay_initialized&7u)|(p->configured?8u:0u));
 return ssx3_replay_frame_write(f,bytes,sizeof bytes);
}
int ssx3_player_replay_contact_read(struct ssx3_replay_frame *f,struct ssx3_player_contact_physics *p)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!p)return EINVAL;
 unsigned char bytes[0xb0];int e=ssx3_replay_frame_read(f,bytes,sizeof bytes);if(e)return e;
 if(bytes[0xaf]&0xf0u)return EBADMSG;
 struct ssx3_player_contact_physics v={0};e=contact_pack(&v,bytes,1);if(e)return e;
 v.configured=(bytes[0xaf]>>3)&1u;v.replay_initialized=bytes[0xaf]&7u;
 memcpy(p,&v,sizeof v);return 0;
}
#include "player/state/owner.h"
#include "player/state/lifecycle.h"
#include "frontend/scenes/scene_lifetime.h"
static int auxiliary_owner(struct ssx3_player *p)
{
 struct ssx3_player_script *script=NULL;int e=ssx3_player_script_owned(p,&script);if(e)return e;
 struct ssx3_player_initial_animation *rider=&p->load_prefix.animation;
 if(!rider->animation||rider->player!=p||!p->scene_lifetime||!p->contact_physics||!p->metrics||p->metrics->player!=p)return ENODATA;
 if(!rider->animation->scene||rider->animation->scene!=ssx3_menu_scene_lifetime_scene(p->scene_lifetime))return ENODATA;
 return 0;
}
int ssx3_player_replay_aux_write(struct ssx3_replay_frame *f,const struct ssx3_player *p)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!p)return EINVAL;
 int e=auxiliary_owner((struct ssx3_player *)p);if(e)return e;
 const struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 e=ssx3_player_replay_animation_write(f,a);if(e)return e;
 e=ssx3_player_replay_scene_write(f,a->scene);if(e)return e;
 e=ssx3_player_replay_contact_write(f,p->contact_physics);if(e)return e;
 return ssx3_player_replay_metrics_write(f,p->metrics);
}
int ssx3_player_replay_aux_read(struct ssx3_replay_frame *f,struct ssx3_player *p)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1||!p)return EINVAL;
 int e=auxiliary_owner(p);if(e)return e;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 e=ssx3_player_replay_animation_read(f,a);if(e)return e;
 e=ssx3_player_replay_scene_read(f,a->scene);if(e)return e;
 e=ssx3_player_replay_contact_read(f,p->contact_physics);if(e)return e;
 return ssx3_player_replay_metrics_read(f,p->metrics);
}
