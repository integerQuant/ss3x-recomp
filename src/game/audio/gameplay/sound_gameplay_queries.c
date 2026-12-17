#include "audio/gameplay/sound_gameplay_queries.h"
#include "audio/gameplay/sound_gameplay_events.h"
#include "audio/process/sound_process.h"
#include "services/process/process_callbacks.h"
#include "audio/gameplay/sound_scene_consumers.h"
#include "audio/music/countdown_music.h"
#include "audio/gameplay/sound_gameplay_begin_tail.h"
#include "audio/gameplay/sound_gameplay_mode.h"
#include "audio/sequence/frontend_sequence.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "gameplay/world/world.h"
#include "scene/settings/setting_world.h"
#include "scene/settings/setting_map.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "player/state/lifecycle.h"
#include "player/animation/events.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "services/game/game_services_data.h"
#include "player/state/reset.h"
#include "services/numeric/renderer_numeric.h"
#include "audio/music/voice.h"
#include "platform/common/frame_profile.h"
#include <errno.h>
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
struct sound_query {struct ssx3_scene_setting_link link;float elapsed,x,y;unsigned channel,kind;struct ssx3_sound_spatial_value value;};
struct ssx3_sound_gameplay_queries {struct ssx3_scene_setting_world *settings;struct sound_query q[6];unsigned count,stage,index,aborting,music_owned,music_pending,scene_owned;struct ssx3_sound_cancel_outcome cancel;int error,cleanup_error;struct ssx3_player *active_player;struct ssx3_player_manager *manager;};
static float frombits(uint32_t b){float f;memcpy(&f,&b,4);return f;}
static void reset(struct sound_query *q){q->value.first[0]=-1;if(q->kind==0)q->value.second[0]=-1;q->elapsed=0.0f;}
static void apply(struct sound_query *q,const struct ssx3_scene_setting_record *r,float t)
{
 float square=ssx3_native_original_mul_f32(t,t),inverse=ssx3_native_original_sub_f32(1.0f,square);
 for(unsigned i=0;i<(q->kind==0?2u:1u);i++){
  int32_t *pair=i?q->value.second:q->value.first;
  float old=ssx3_native_original_i32_f32(pair[0]),incoming=ssx3_native_original_i32_f32(r->sound_pair[i]);
  double a=ssx3_native_pc24_mul_pair_extended(old,inverse),b=ssx3_native_pc24_mul_pair_extended(incoming,square);
  uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_add_registers(a,b));memcpy(&pair[0],&bits,4);pair[1]=r->sound_pair[i];
 }
}
static int update(struct sound_query *q,float x,float y)
{
 struct ssx3_scene_setting_world *world=q->link.world;if(!world||!world->layers||world->current_layer>=world->layer_count)return ENODATA;
 int first=ssx3_native_float_equal(q->elapsed,frombits(0xc7c34f80));
 if(!first){float before[2]={q->x,q->y},after[2]={x,y};q->elapsed=ssx3_native_original_setting_movement(before,after,q->elapsed);}
 q->x=x;q->y=y;
 const struct ssx3_scene_setting_world_layer *l=&world->layers[world->current_layer];
 if(l->kind!=3||!l->channels||l->entry_count<=0){reset(q);return 0;}
 if(q->channel>=l->channel_capacity)return ENODATA;
 const struct ssx3_scene_setting_asset *asset=l->channels[q->channel];
 if(!asset||!asset->layer.map){reset(q);return 0;}
 int32_t i=ssx3_scene_setting_map_lookup(asset->layer.map,x,y);if(i<0){reset(q);return 0;}
 if((size_t)i>=asset->record_count)return ERANGE;
 const struct ssx3_scene_setting_record *r=&asset->records[i];
 if(r->kind!=q->kind)return 0;if(!r->valid)return ENODATA;
 if(q->value.first[0]==r->sound_pair[0]&&(q->kind!=0||q->value.second[0]==r->sound_pair[1]))q->elapsed=0.0f;
 if(first){apply(q,r,-1.0f);q->elapsed=0.0f;return 0;}
 enum ssx3_numeric_order duration=ssx3_native_original_compare_f32(r->transition,0.0f),elapsed=ssx3_native_original_compare_f32(q->elapsed,r->transition);
 if(duration!=SSX3_NUM_LESS&&duration!=SSX3_NUM_UNORDERED&&elapsed!=SSX3_NUM_LESS&&elapsed!=SSX3_NUM_UNORDERED){apply(q,r,1.0f);q->elapsed=0.0f;}
 else apply(q,r,ssx3_native_original_negate_f32(r->transition));return 0;
}
int ssx3_sound_gameplay_queries_start(struct ssx3_native_sound_context *o,struct ssx3_native_gameplay_state *g,int *completed)
{
 if(!o||!g||!completed||!o->process||!o->process->services||!g->players||!g->process)return EINVAL;*completed=0;
 if(ssx3_native_game_process_current()!=g->process||g->process->gameplay!=g)return ENODATA;
 if(o->scene18_speech_retired)return o->scene18_latched_error?o->scene18_latched_error:ECANCELED;
 if(o->scene18_latched_error&&(o->scene18.stage||o->scene18_retry_timers||o->gameplay_events.callback3_phase||o->gameplay_events.callback_error))return o->scene18_latched_error;
 if(g->process->game_mode.selection.session<0||g->process->game_mode.selection.session>2)return ENOTSUP;
 if(o->gameplay_query_start.aborting)return EBUSY;
 if(o->gameplay_query_start.error||o->gameplay_query_start.cleanup_error)return o->gameplay_query_start.error?o->gameplay_query_start.error:o->gameplay_query_start.cleanup_error;
 if(!o->gameplay_query_start.stage){if(o->gameplay_reset.stage)return EBUSY;o->gameplay_query_start.stage=1;}
 if(o->gameplay_query_start.stage==1){
  int present=0,e=ssx3_game_services_kind_access(o->process->services,13,&present);
  if(e||!present){o->gameplay_query_start.error=e?e:ENODATA;return o->gameplay_query_start.error;}
  struct ssx3_player *p=g->players->players[0];if(!p||p->selection_index<0||p->selection_index>=2){o->gameplay_query_start.error=ENODATA;return ENODATA;}
  e=ssx3_player_service_kind_access(p,1,&present);if(e||!present){o->gameplay_query_start.error=e?e:ENODATA;return o->gameplay_query_start.error;}
  int native=0;int32_t character;struct ssx3_character_process *characters=NULL;
  if(!ssx3_game_services_characters(o->process->services,&characters,&native)){o->gameplay_query_start.error=native?native:EIO;return o->gameplay_query_start.error;}
  struct ssx3_player_reset_services parents={0};e=ssx3_player_manager_course_reset_inputs(g->players,&parents);
  if(e||!parents.service_data||!characters){o->gameplay_query_start.error=e?e:ENODATA;return o->gameplay_query_start.error;}
  unsigned selected=characters->active_selections[p->selection_index];if(selected>=6){o->gameplay_query_start.error=ERANGE;return ERANGE;}
  character=parents.service_data->current_selections[selected].character;
  if(character<0||character>=10){o->gameplay_query_start.error=ERANGE;return ERANGE;}
  struct ssx3_game_song_profile profile;
  if(!ssx3_game_services_song_profile(o->process->services,0,(unsigned)character,&profile,&native)){o->gameplay_query_start.error=native?native:EIO;return o->gameplay_query_start.error;}
  o->gameplay_query_start.character=character;o->gameplay_query_start.profile_mode=profile.mode;o->gameplay_query_start.enabled=profile.enabled;
  o->gameplay_query_start.stage=2;
 }
 if(o->gameplay_query_start.stage==2){int done=0;
  int e=ssx3_sound_gameplay_set_output_mode(o,&o->gameplay_query_start.mode_op,o->gameplay_query_start.profile_mode,&done);
  if(e&&o->gameplay_query_start.mode_op.music_pending)return e;
  if(e){o->gameplay_query_start.error=e;return e;}if(!done)return EBUSY;o->gameplay_query_start.stage=3;
 }
 if(o->gameplay_query_start.stage==3){int done=0;
  int e=ssx3_sound_gameplay_set_request_list(o,&o->gameplay_query_start.mode_op,o->gameplay_query_start.enabled,&done);
  if(e&&o->gameplay_query_start.mode_op.music_pending)return e;
  if(e){o->gameplay_query_start.error=e;return e;}if(!done)return EBUSY;o->gameplay_query_start.stage=4;
 }
 if(o->gameplay_query_start.stage==4){
  int keep=o->music.playlist_enabled&&o->music.current_sequence&&o->music.current_sequence->last_value==401;
  if(!keep){int retained=0;struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_countdown_music_owned_continue(o,1,g->process->game_mode.selection.session?36:0,0,&o->gameplay_query_start,&retained,&child);
   o->gameplay_query_start.music_owned=retained;o->gameplay_query_start.music_pending=child.pending;
   if(child.operation_error&&!o->gameplay_query_start.error)o->gameplay_query_start.error=child.operation_error;if(child.cleanup_error&&!o->gameplay_query_start.cleanup_error)o->gameplay_query_start.cleanup_error=child.cleanup_error;
   if(e||!child.completed||o->gameplay_query_start.error||o->gameplay_query_start.cleanup_error){if(e&&!child.pending&&!o->gameplay_query_start.error&&!o->gameplay_query_start.cleanup_error)o->gameplay_query_start.error=e;return e?e:o->gameplay_query_start.error?o->gameplay_query_start.error:o->gameplay_query_start.cleanup_error?o->gameplay_query_start.cleanup_error:EBUSY;}
  }
  o->gameplay_query_start.stage=5;
 }
 if(o->gameplay_query_start.stage==5){memset(o->player_sound_enabled,0,sizeof o->player_sound_enabled);o->gameplay_query_start.stage=6;}
 if(o->gameplay_query_start.stage==6){int e=ssx3_sound_gameplay_queries_open(o,g);
  if(e){o->gameplay_query_start.error=e;return e;}o->gameplay_query_start.stage=7;}
 /* 10C110 continues after query construction through the 10C25E stores,
  * 10C273 call, 10CEE0, 10A6D0 and 119400. Do not claim that enclosing
  * startup completed before those real Sound effects have been admitted. */
 if(o->gameplay_query_start.stage==7){
  int e=ssx3_native_audio_actor_lock(o->inherited.clock.actor);if(e)return e;
  o->spatial_music_flag_5e2d=0;o->spatial_music_count_5b8c=50;o->source_5b90=0;
  o->gameplay_query_start.stage=8;
  e=ssx3_native_audio_actor_unlock(o->inherited.clock.actor);if(e)return e;
 }
 if(o->gameplay_query_start.stage==8){
  ssx3_sound_settings_monitor(&o->settings,3,ssx3_process_sound_monitor_release_seconds,1.0f);
  o->spatial_sound_counter_5e3c=0;o->gameplay_query_start.stage=9;
 }
 if(o->gameplay_query_start.stage==9){int present=0;int e=ssx3_game_services_kind_access(o->process->services,0,&present);
  if(e||!present){o->gameplay_query_start.error=e?e:ENODATA;return o->gameplay_query_start.error;}
  if(g->process->game_mode.selection.session==0){e=ssx3_sound_gameplay_events_snapshot(o,g);if(e){o->gameplay_query_start.error=e;return e;}}
  o->gameplay_query_start.stage=10;
 }
 if(o->gameplay_query_start.stage==10){int done=0;int e=ssx3_sound_gameplay_begin_tail(o,g,&done);
  if(e==EBUSY&&o->gameplay_begin_tail.stage&&!o->gameplay_begin_tail.error)return e;
  if(e){
   struct ssx3_player_manager *m=o->gameplay_begin_tail.manager;unsigned i=o->gameplay_begin_tail.index;
   struct ssx3_player *p=m&&m->player_count>0&&m->player_count<=6&&i<(unsigned)m->player_count?m->players[i]:NULL;
   struct ssx3_player_animation_sound_operation *op=p?ssx3_player_rider_sound_operation(p):NULL;
   fprintf(stderr,"SOUND_BEGIN_TAIL_FAILURE error=%d tail=%u/%d index=%u player_stage=%u launch_owned=%u reset=%u/%d/first%d special=%d/%d/%u event=%u/%d/%d player=%d/%d/%d op=%u/%u/%u/%d/%d context=%d speech=%d\n",e,o->gameplay_begin_tail.stage,o->gameplay_begin_tail.error,i,o->gameplay_begin_tail.player_stage,o->gameplay_begin_tail.launch_owned,o->gameplay_reset.stage,o->gameplay_reset.error,o->gameplay_reset.first_error,o->player_special.launch_error,o->player_special.retirement_error,o->player_special.launch_active,o->gameplay_events.startup_phase,o->gameplay_events.error,o->gameplay_events.callback_error,p?p->selection_index:-1,p?p->local_human_index:-1,p?p->physics.mode:-1,op?op->active:0,op?op->frame_active:0,op?op->started:0,op?op->error:0,op?op->fault:0,o->inherited.context.depth,o->scene18_latched_error);
   o->gameplay_query_start.error=e;return e;
  }if(!done)return EBUSY;
  if(ssx3_frame_profile_enabled()){
   ssx3_frame_profile_log("NATIVE_COURSE_AUDIO course=%d character=%d mode=%d requests=%llx song=%d playlist=%u enabled=%u sequence=%d paused=%u\n",
    g->process->game_mode.selection.course,o->gameplay_query_start.character,o->gameplay_query_start.profile_mode,
    (unsigned long long)o->gameplay_query_start.enabled,o->music.current_song,(unsigned)o->music.active_playlist,
    (unsigned)o->music.playlist_enabled,o->music.current_sequence!=NULL,(unsigned)o->music_pause_active);
  }
  memset(&o->gameplay_query_start,0,sizeof o->gameplay_query_start);*completed=1;return 0;}
 return EINVAL;
}
static void query_start_child(struct ssx3_native_sound_context *o,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!o->gameplay_query_start.cancel.operation_error)o->gameplay_query_start.cancel.operation_error=child->operation_error;
 if(child->cleanup_error&&!o->gameplay_query_start.cancel.cleanup_error)o->gameplay_query_start.cancel.cleanup_error=child->cleanup_error;
}
int ssx3_sound_gameplay_queries_abort_start_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o)return EINVAL;
 if(!o->process||!o->process->callbacks||!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(!o->gameplay_query_start.stage){out->completed=1;return 0;}
 if(!o->gameplay_query_start.aborting){o->gameplay_query_start.aborting=1;o->gameplay_query_start.cancel.operation_error=o->gameplay_query_start.error?o->gameplay_query_start.error:o->gameplay_query_start.mode_op.error;o->gameplay_query_start.cancel.cleanup_error=o->gameplay_query_start.cleanup_error?o->gameplay_query_start.cleanup_error:o->gameplay_query_start.mode_op.cleanup_error;}
 int e=0;
 if(o->gameplay_query_start.aborting==1){
  if(o->gameplay_query_start.stage==10&&o->gameplay_begin_tail.stage){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_sound_gameplay_begin_tail_abort_continue(o,&child);query_start_child(o,&child);if(!child.completed)goto pending;}
  o->gameplay_query_start.aborting=2;
 }
 if(o->gameplay_query_start.aborting==2){
  if(o->gameplay_query_start.music_owned||o->gameplay_query_start.mode_op.music_owned){struct ssx3_sound_cancel_outcome child={0};const void *caller=o->gameplay_query_start.music_owned?(const void *)&o->gameplay_query_start:(const void *)&o->gameplay_query_start.mode_op;
   e=ssx3_sound_countdown_music_one_owned_abort_continue(o,caller,&child);query_start_child(o,&child);
   if(!child.completed){*out=o->gameplay_query_start.cancel;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
   o->gameplay_query_start.music_owned=o->gameplay_query_start.mode_op.music_owned=0;}
  o->gameplay_query_start.aborting=3;
 }
 if(o->gameplay_queries){e=ssx3_sound_gameplay_queries_close(o);if(e)goto pending;}
 *out=o->gameplay_query_start.cancel;out->completed=1;memset(&o->gameplay_query_start,0,sizeof o->gameplay_query_start);return out->cleanup_error;
pending:
 *out=o->gameplay_query_start.cancel;return e?e:EBUSY;
}
int ssx3_sound_gameplay_queries_abort_start(struct ssx3_native_sound_context *o)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_gameplay_queries_abort_start_continue(o,&out);return out.completed&&out.operation_error?out.operation_error:e;}

int ssx3_sound_gameplay_queries_open(struct ssx3_native_sound_context *o,struct ssx3_native_gameplay_state *g)
{
 if(!o||!g||!g->world||!g->world->light_settings||o->gameplay_queries)return EINVAL;
 if(g->world->closing)return EBUSY;
 /* 170370 does not retain its World receiver; 17011F links each query
  * into the explicit scene-settings parent list. Production uses the real
  * process global; a component supplies the same long-lived parent directly.
  * The intrusive links retain that parent through World layer teardown. */
 struct ssx3_sound_gameplay_queries *v=calloc(1,sizeof *v);if(!v)return ENOMEM;
 v->settings=g->world->light_settings;o->gameplay_queries=v;
 static const unsigned channel[6]={0,0,2,2,1,1};
 static const unsigned kind[6]={0,0,2,2,1,1};
 for(unsigned i=0;i<6;i++){struct sound_query *q=&v->q[i];q->channel=channel[i];q->kind=kind[i];
  q->x=q->y=frombits(0x4f7f8000);q->elapsed=frombits(0xc7c34f80);
  q->value.first[0]=q->value.first[1]=q->value.second[0]=q->value.second[1]=-1;
  int e=ssx3_scene_setting_world_bind_query(g->world->light_settings,&q->link,&q->elapsed);if(e){v->error=e;return e;}++v->count;
 }
 o->spatial_music_kind_5e20=o->spatial_music_value_5e24=-1;o->spatial_music_pending_5e2c=1;return 0;
}
int ssx3_sound_gameplay_queries_close(struct ssx3_native_sound_context *o)
{
 if(!o)return EINVAL;struct ssx3_sound_gameplay_queries *v=o->gameplay_queries;if(!v)return 0;
 if(v->stage)return EBUSY;
 for(unsigned i=0;i<v->count;i++)ssx3_scene_setting_world_unbind_query(&v->q[i].link);
 if(!v->settings)return EINVAL;
 free(v);o->gameplay_queries=NULL;return 0;
}
static int release_player(struct ssx3_native_sound_context *o,struct ssx3_sound_gameplay_queries *v)
{
 if(!v->manager||!v->manager->sound_start_borrowers)return EINVAL;
 int e=ssx3_native_sound_context_release_player(o);if(e)return e;
 --v->manager->sound_start_borrowers;v->manager=NULL;v->active_player=NULL;v->stage=0;return 0;
}
int ssx3_sound_gameplay_query_player_continue(struct ssx3_native_sound_context *o,struct ssx3_player *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!p)return EINVAL;
 struct ssx3_sound_gameplay_queries *v=o->gameplay_queries;if(!v||v->count!=6)return ENODATA;
 out->operation_error=v->error;out->cleanup_error=v->cleanup_error;if(v->aborting)return ECANCELED;if(v->error||v->cleanup_error)return v->error?v->error:v->cleanup_error;
 if(p->local_human_index<0||p->local_human_index>1){out->completed=1;return 0;}
 if(v->active_player&&v->active_player!=p)return EBUSY;
 if(!v->stage){
  struct ssx3_player_manager *m=p->manager_owner;
  if(!m||!m->constructed||!m->gameplay||(!m->gameplay->world||m->gameplay->world->closing||m->gameplay->world->light_settings!=v->settings))return ENODATA;
  if(m->populated_init.stage)return EBUSY;
  if(m->sound_start_borrowers==UINT_MAX)return EOVERFLOW;
  int loan=ssx3_native_sound_context_acquire_player(o);if(loan)return loan;
  ++m->sound_start_borrowers;v->manager=m;v->active_player=p;v->index=(unsigned)p->local_human_index;v->stage=1;
 }
 int mode=o->settings.output_mode;unsigned i=v->index;float x=p->motion.position[0],y=p->motion.position[1];int e;
 if(mode!=0&&mode!=1&&mode!=2&&mode!=3){int loan=release_player(o,v);if(loan)return loan;out->completed=1;return 0;}
 if(v->stage==1){e=update(&v->q[(mode==2?2:0)+i],x,y);if(e){v->error=e;out->operation_error=e;return e;}v->stage=2;}
 if(v->stage==2){int done=0;
  int scene_active=o->scene18.stage||o->scene11.stage||o->scene_marker.stage;
  if(scene_active&&!v->scene_owned)return EBUSY;
  int retained=0;struct ssx3_sound_cancel_outcome child={0};
  if(mode==2)e=ssx3_sound_scene_alternate_owned(o,p,&v->q[2+i].value,v,&retained,&child,&done);
  else e=ssx3_sound_scene_music_owned(o,p,&v->q[i].value,v,&retained,&child,&done);
  if(o->scene18.stage||o->scene11.stage||o->scene_marker.stage)v->scene_owned=1;else v->scene_owned=0;
  v->music_owned=retained;v->music_pending=child.pending;if(child.operation_error&&!v->error)v->error=child.operation_error;if(child.cleanup_error&&!v->cleanup_error)v->cleanup_error=child.cleanup_error;
  out->operation_error=v->error;out->cleanup_error=v->cleanup_error;out->pending=retained&&child.pending&&!v->error&&!v->cleanup_error;
  if(out->pending)return e?e:EBUSY;
  if(e||v->error||v->cleanup_error){if(e&&!v->error&&!v->cleanup_error)v->error=e;out->operation_error=v->error;out->cleanup_error=v->cleanup_error;return e?e:v->error?v->error:v->cleanup_error;}if(!done)return EBUSY;
  v->stage=mode==2?5:3;
 }
 if(v->stage==3){e=update(&v->q[4+i],x,y);if(e){v->error=e;out->operation_error=e;return e;}v->stage=4;}
 if(v->stage==4){e=ssx3_sound_scene_environment(o,p,&v->q[4+i].value);
  if(e){v->error=e;out->operation_error=e;return e;}v->stage=5;}
 if(v->stage==5){int loan=release_player(o,v);if(loan)return loan;out->completed=1;return 0;}
 return EINVAL;
}
int ssx3_sound_gameplay_query_player(struct ssx3_native_sound_context *o,struct ssx3_player *p,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_gameplay_query_player_continue(o,p,&out);*consumed=(int)(out.completed||out.operation_error!=0);return e;
}
int ssx3_sound_gameplay_query_snapshot(const struct ssx3_native_sound_context *o,unsigned *stage,unsigned *index,struct ssx3_sound_spatial_value *value)
{
 if(!o||!stage||!index||!value||!o->gameplay_queries)return EINVAL;
 const struct ssx3_sound_gameplay_queries *v=o->gameplay_queries;
 if(!v->stage||v->index>=2)return ENODATA;
 unsigned q=(o->settings.output_mode==2?2u:0u)+v->index;
 *stage=v->stage;*index=v->index;*value=v->q[q].value;return 0;
}
int ssx3_sound_gameplay_query_player_abort_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o)return EINVAL;
 if(!o->process||!o->process->callbacks||!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 struct ssx3_sound_gameplay_queries *v=o->gameplay_queries;if(!v||!v->stage){out->completed=1;return 0;}
 if(!v->aborting){v->aborting=1;v->cancel.operation_error=v->error;v->cancel.cleanup_error=v->cleanup_error;}
 *out=v->cancel;
 if(v->scene_owned){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_sound_scene18_cancel_continue(o,&child);
  if(child.operation_error&&!v->cancel.operation_error)v->cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!v->cancel.cleanup_error)v->cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=v->cancel;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}v->scene_owned=0;
 }
 if(v->music_owned){struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_countdown_music_one_owned_abort_continue(o,v,&child);
  if(child.operation_error&&!v->cancel.operation_error)v->cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!v->cancel.cleanup_error)v->cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=v->cancel;out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}v->music_owned=v->music_pending=0;
 }
 int e=release_player(o,v);if(e){*out=v->cancel;return e;}
 *out=v->cancel;out->completed=1;v->cancel=(struct ssx3_sound_cancel_outcome){0};v->aborting=0;v->error=v->cleanup_error=0;return out->cleanup_error;
}
int ssx3_sound_gameplay_query_player_abort(struct ssx3_native_sound_context *o)
{
 if(!o||!o->gameplay_queries||!o->gameplay_queries->stage)return EINVAL;
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_gameplay_query_player_abort_continue(o,&out);
 return out.operation_error?out.operation_error:e;
}
int ssx3_sound_gameplay_query_value(const struct ssx3_native_sound_context *o,unsigned local,struct ssx3_sound_spatial_value *value)
{
 if(!o||!value||local>=2||!o->gameplay_queries)return EINVAL;
 const struct ssx3_sound_gameplay_queries *v=o->gameplay_queries;if(v->count!=6)return ENODATA;
 unsigned q=(o->settings.output_mode==2?2u:0u)+local;*value=v->q[q].value;return 0;
}
