#include "player/presentation/particle_presentation.h"
#include "player/state/owner.h"
#include "frontend/scenes/particles.h"
#include "frontend/scenes/scene_pose.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/textures/texture_table.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct particle_copy {
 struct ssx3_menu_particle_effect effect;
 int32_t index,selector;
 unsigned colored;
};
struct ssx3_player_particle_sample {
 size_t refs;
 unsigned attached_visible;
 struct particle_copy *tracks[21];
 struct ssx3_player_forearm_glow glow;
 struct ssx3_player_anger_view anger[2];
 int32_t head,anger_texture,glow_texture;
 struct ssx3_player_spark spark;
 struct ssx3_particle_curve curve;
 struct ssx3_player_spark_tuning tuning;
 struct particle_copy entries[];
};
int ssx3_particle_tracks_copy(float (*out)[4],size_t rows,const float (*a)[4],const float (*b)[4],
 const float (*color)[4],size_t capacity,int32_t count)
{
 if(!out||!a||!b||count<=0||(size_t)count>capacity)return EINVAL;
 size_t n=(size_t)count,tracks=color?3:2;
 if(n>SIZE_MAX/sizeof *out/tracks)return EOVERFLOW;
 if(n>rows/tracks)return ENOSPC;
 memcpy(out,a,n*sizeof *out);memcpy(out+n,b,n*sizeof *out);
 if(color)memcpy(out+2*n,color,n*sizeof *out);
 return 0;
}
struct particle_source {
 const struct ssx3_menu_particle_effect *effect;
 const float (*color)[4];
 int32_t index,selector;
 unsigned active;
};
static int measure_track(struct particle_source *src,const struct ssx3_menu_particle_effect *e,
 const struct ssx3_game_derived_particle *d,unsigned active,const struct ssx3_renderer *r,size_t *count,size_t *rows)
{
 if(!e||!e->enabled||!e->active_entries)return 0;
 uint32_t bits=(uint32_t)ssx3_float_to_game_int(e->texture_frame)+(uint32_t)e->texture_selector_base;
 if(bits>=SSX3_EFFECT_ASSET_COUNT)return ERANGE;
 int32_t selector=r->effect_assets->selectors[bits];if(selector<0)return 0;
 if(d&&(!d->extra_track||d->base!=e))return ENODATA;
 if(!e->first_track||!e->second_track||e->track_count<=0||(size_t)e->track_count>e->track_capacity)return EINVAL;
 size_t tracks=d?3:2;
 if((size_t)e->track_count>(SIZE_MAX-*rows)/tracks)return EOVERFLOW;
 *rows+=(size_t)e->track_count*tracks;++*count;
 *src=(struct particle_source){e,d?d->extra_track:NULL,(int32_t)bits,selector,active};
 return 0;
}
void ssx3_player_particle_release(struct ssx3_player_particle_sample **slot)
{
 if(!slot||!*slot)return;
 struct ssx3_player_particle_sample *s=*slot;*slot=NULL;
 if(!--s->refs)free(s);
}
int ssx3_player_particle_capture(const struct ssx3_player *p,const struct ssx3_player_effects_process *t,
 struct ssx3_renderer *r,struct ssx3_player_particle_sample **out)
{
 if(!p||!t||!r||!r->effect_assets||!out||*out)return EINVAL;
 const struct ssx3_player_effects *fx=&p->physics.effects;
 const struct ssx3_menu_particle_collection *list=p->attached_effects.collection;
 if(!list||list->player!=p||list->actor||list->close_phase||list->close_busy||
    !fx->spark.emitter||!fx->spark.emitter->base||(!p->view_icon_class&&!fx->anger.views)||
    (fx->spark.flags[0]&&!fx->spark.board_spark))return ENODATA;
 struct particle_source src[21]={0};size_t count=0,rows=0;
 const struct ssx3_game_derived_particle *d=fx->spark.emitter;
 int e=measure_track(&src[0],d->base,d,0,r,&count,&rows);if(e)return e;
 unsigned active=p->effect_owner_active||(list->view&&list->view->owner_active);
 for(unsigned i=0;i<10;i++){
  d=&fx->spray.emitter[i];if(!d->base)return ENODATA;
  e=measure_track(&src[1+i],d->base,d,0,r,&count,&rows);if(e)return e;
  e=measure_track(&src[11+i],list->effect[i],NULL,active,r,&count,&rows);if(e)return e;
 }
 size_t bytes=sizeof(struct ssx3_player_particle_sample)+count*sizeof(struct particle_copy);
 if(rows>(SIZE_MAX-bytes)/sizeof(float[4]))return EOVERFLOW;
 struct ssx3_player_particle_sample *s=malloc(bytes+rows*sizeof(float[4]));if(!s)return ENOMEM;
 memset(s,0,sizeof *s);
 s->refs=1;s->head=p->load_prefix.binding.head;
 s->glow=fx->glow;s->glow_texture=r->effect_assets->selectors[24];
 if(!p->view_icon_class){
  memcpy(s->anger,fx->anger.views,sizeof s->anger);s->anger_texture=r->effect_assets->selectors[23];
 }
 s->spark=fx->spark;s->spark.emitter=NULL;s->spark.emitter_data=NULL;s->spark.board_spark=NULL;
 s->tuning=t->spark;
 if(s->spark.flags[0]){
  s->curve=*fx->spark.board_spark;s->spark.board_spark=&s->curve;
 }
 s->attached_visible=list->view&&list->view->effects_visible;
 float (*tracks)[4]=(void *)((unsigned char *)s+bytes);
 struct particle_copy *copy=s->entries;
 for(unsigned i=0;i<21;i++)if(src[i].effect){
  const struct ssx3_menu_particle_effect *base=src[i].effect;
  e=ssx3_particle_tracks_copy(tracks,rows,base->first_track,base->second_track,src[i].color,base->track_capacity,base->track_count);
  if(e){free(s);return e;}
  copy->index=src[i].index;copy->selector=src[i].selector;copy->colored=src[i].color!=NULL;
  copy->effect=*base;copy->effect.ops=NULL;copy->effect.preset=NULL;copy->effect.derived_owner=NULL;
  copy->effect.first_track=tracks;copy->effect.second_track=tracks+base->track_count;
  copy->effect.track_capacity=(size_t)base->track_count;copy->effect.owner_active=src[i].active;
  size_t used=(size_t)base->track_count*(copy->colored?3u:2u);rows-=used;tracks+=used;
  s->tracks[i]=copy++;
 }
 *out=s;return 0;
}
void ssx3_player_particle_drop(struct ssx3_particle_readers *readers)
{
 if(!readers)return;
 while(readers->count)ssx3_renderer_texture_release_reader(&readers->textures[--readers->count]);
 ssx3_player_particle_release(&readers->sample);
}
static int hold(struct ssx3_particle_readers *readers,struct ssx3_renderer *r,int32_t selector)
{
 if(selector<0)return 0;
 if(selector>=2048||readers->count>=sizeof readers->textures/sizeof readers->textures[0])return ERANGE;
 for(unsigned i=0;i<readers->count;i++)if(readers->textures[i]==r->textures.entry[selector])return 0;
 struct ssx3_game_texture **slot=&readers->textures[readers->count];
 if(!ssx3_renderer_texture_retain_reader(r,selector,slot)||!*slot)return ENODATA;
 ++readers->count;return 0;
}
int ssx3_player_particle_acquire(struct ssx3_particle_readers *readers,struct ssx3_player_particle_sample *s,struct ssx3_renderer *r)
{
 if(!readers||readers->sample||readers->count||!s||!r||!r->effect_assets)return EINVAL;
 if(s->refs==SIZE_MAX)return EOVERFLOW;
 for(unsigned i=0;i<21;i++){
  const struct particle_copy *copy=s->tracks[i];
  if(copy&&r->effect_assets->selectors[copy->index]!=copy->selector)return ESTALE;
 }
 if(s->glow.active&&r->effect_assets->selectors[24]!=s->glow_texture)return ESTALE;
 int anger=!ssx3_native_float_equal(s->anger[0].intensity,0)||!ssx3_native_float_equal(s->anger[1].intensity,0);
 if(anger&&r->effect_assets->selectors[23]!=s->anger_texture)return ESTALE;
 ++s->refs;readers->sample=s;
 int e=0;
 for(unsigned i=0;i<21;i++)if(s->tracks[i]){
  const struct particle_copy *copy=s->tracks[i];
  e=hold(readers,r,copy->selector);if(e)goto fail;
  for(unsigned j=1;j<4;j++){
   e=hold(readers,r,copy->effect.state.texture_id[j]);if(e)goto fail;
  }
 }
 for(unsigned i=0;i<2;i++)if(s->spark.flags[i])for(unsigned j=0;j<4;j++){
  e=hold(readers,r,s->spark.state[i].texture_id[j]);if(e)goto fail;
 }
 if(s->glow.active){e=hold(readers,r,s->glow_texture);if(e)goto fail;}
 if(anger){
  e=hold(readers,r,s->anger_texture);if(e)goto fail;
 }
 return 0;
fail:
 ssx3_player_particle_drop(readers);return e;
}
static int submit_track(const struct particle_copy *copy,struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_menu_particle_modes *modes)
{
 if(!copy)return 0;
 if(r->effect_assets->selectors[copy->index]!=copy->selector)return ESTALE;
 struct ssx3_menu_particle_effect effect=copy->effect;
 if(copy->colored){
  struct ssx3_game_derived_particle d={.base=&effect,.extra_track=effect.second_track+effect.track_count};
  return ssx3_game_derived_particle_draw(&d,7,r,banks,modes);
 }
 ssx3_menu_particle_draw_effect(&effect,7,r,banks,modes);
 return r->native_error;
}
int ssx3_player_particle_advance(struct ssx3_player *p,enum ssx3_particle_pass pass,struct ssx3_renderer *r,
 const struct ssx3_menu_particle_modes *modes)
{
 if(!p||!r||!modes)return EINVAL;
 struct ssx3_player_effects *fx=&p->physics.effects;
 struct ssx3_menu_particle_collection *list=p->attached_effects.collection;
 int draw;
 if(pass==SSX3_PASS_ATTACHED){
  if(!list||list->player!=p||list->actor||list->close_phase||list->close_busy)return ENODATA;
  if(!p->effect_draw_visible&&!(list->view&&list->view->effects_visible))return 0;
  unsigned active=p->effect_owner_active||(list->view&&list->view->owner_active);
  for(unsigned i=0;i<10;i++)if(list->effect[i]){
   list->effect[i]->owner_active=active;
   int e=ssx3_menu_particle_prepare(list->effect[i],7,r,modes,&draw);if(e)return e;
  }
 }else if(p->effect_draw_visible&&(pass==SSX3_PASS_SPARK||pass==SSX3_PASS_SPRAY)){
  for(unsigned i=0;i<(pass==SSX3_PASS_SPARK?1u:10u);i++){
   struct ssx3_game_derived_particle *d=pass==SSX3_PASS_SPARK?fx->spark.emitter:&fx->spray.emitter[i];
   if(!d||!d->base)return ENODATA;
   if(d->base->active_entries>0){
    int e=ssx3_menu_particle_prepare(d->base,7,r,modes,&draw);if(e)return e;
   }
  }
 }
 return 0;
}
int ssx3_player_particle_submit(const struct ssx3_particle_readers *readers,enum ssx3_particle_pass pass,unsigned view,unsigned visible,
 const struct ssx3_menu_pose_snapshot *pose,struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_menu_particle_modes *modes)
{
 if(!readers||!readers->sample||!pose||!r||!r->effect_assets||!banks||!modes||view>=2)return EINVAL;
 const struct ssx3_player_particle_sample *s=readers->sample;
 if(!visible&&!(pass==SSX3_PASS_ATTACHED&&s->attached_visible))return 0;
 int e;
 switch(pass){
 case SSX3_PASS_SPARK:
  e=submit_track(s->tracks[0],r,banks,modes);if(e)return e;
  return ssx3_player_spark_geometry(&s->spark,&s->tuning,r,banks);
 case SSX3_PASS_ANGER:
  if(ssx3_native_float_equal(s->anger[view].intensity,0))return 0;
  if(s->head<0||(size_t)s->head>=pose->count||!pose->current)return ENODATA;
  if(r->effect_assets->selectors[23]!=s->anger_texture)return ESTALE;
  return ssx3_player_anger_submit(&s->anger[view],pose->current[s->head]+12,r,banks);
 case SSX3_PASS_GLOW:
  if(s->glow.active&&r->effect_assets->selectors[24]!=s->glow_texture)return ESTALE;
  return ssx3_player_forearm_glow_draw(&s->glow,r,banks);
 case SSX3_PASS_SPRAY:
 case SSX3_PASS_ATTACHED:
  for(unsigned i=0;i<10;i++){
   e=submit_track(s->tracks[(pass==SSX3_PASS_SPRAY?1:11)+i],r,banks,modes);if(e)return e;
  }
  return 0;
 default:return EINVAL;
 }
}
