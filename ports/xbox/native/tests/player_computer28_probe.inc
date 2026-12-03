#include "native_player_computer.h"
#include "native_player_manager_frame.h"
#include "native_player_lifecycle.h"
#include "native_player_reset.h"
#include "native_game_random.h"
#include "native_game_services.h"
#include "native_game_services_data.h"
#include "native_sound_gameplay_queries.h"
#include "native_ai_paths.h"
#include "native_player_input.h"
#include "native_player_track_frame.h"
#include "native_player_track_regions.h"
#include "native_player_collision.h"
#include "native_player_proximity.h"
#include "native_character_process.h"
#include "native_player_control.h"
#include "native_player_pair_response.h"
#include "native_player_frame.h"
static int finish28_wscript_pending(struct player_speech_fixture *);
static int rival28_retire_computers(struct player_speech_fixture *);

/* Private Race fixture: call in place of player_manager28_probe while the
 * already-loaded BAM World/AIPaths and paired Humans are live, but before
 * opening this probe's GameMode/HUD/Course/Input/actor-registry owners.
 * 15 is an explicit component selector, not a StateTwo/Four assertion. */
/* Use the actual Library controller setter; a color/equipment selection
 * intentionally produces an AI identity and cannot stand in for this. */
static int computer28_human_controllers(struct player_speech_fixture *f)
{
 struct ssx3_game_services_owner *services=f->sound->process->services;int native=0,e=0;
 if(!ssx3_game_services_select_provider(services,0,&native))return native?native:EIO;
 for(unsigned i=0;i<(unsigned)f->game.players->human_count;i++)if(!ssx3_game_services_character_controller(services,i,
  f->game.players->humans[i]->local_human_index,&native)){e=native?native:EIO;break;}
 if(!ssx3_game_services_select_provider(services,1,&native)&&!e)e=native?native:EIO;
 return e;
}
static int computer28_load_four(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 int e=ssx3_player_manager_rebuild_computers(m,services);if(e)return e;
 if(m->computer_count!=4||m->player_count!=6)return EIO;
 for(int i=0;i<4;i++)if(!m->owned_computers[i]||!m->computers[i]||m->players[i+2]!=m->computers[i]||
   ssx3_player_computer_player(m->owned_computers[i])!=m->computers[i]||m->computers[i]->selection_index!=i+2)return EIO;
 double deadline=active_draw_time()+60.0;
 for(;;){
  int ready=0;e=ssx3_player_manager_players_loaded(m,&ready);if(e)return e;if(ready)break;
  e=ssx3_player_manager_load_first_pending(m);if(e&&e!=EBUSY)return e;
  for(int i=0;i<4;i++)if(m->computers[i]->load_error)return m->computers[i]->load_error;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 return 0;
}
/* Real 12710(1) initializes proximity and tick, then resets admitted
 * non-Human Players with the actual course/service/AIPaths owners. */
static int computer28_course_reset(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 double deadline=active_draw_time()+60.0;int e;
 do{
  e=ssx3_player_manager_reset_for_course(m,services,1);
  if(e!=EBUSY||m->course_reset_error)break;
  int x=active_draw_pump(f);if(x)return x;if(active_draw_time()>deadline)return ETIMEDOUT;
 }while(1);
 if(e)return e;
 e=ssx3_player_manager_set_ranking(m,1);if(e)return e;
 for(int i=0;i<4;i++){
  struct ssx3_player *p=m->computers[i];
  if(!p||p->load_state!=7||p->local_human_index!=-1||!p->track.course_path||!p->track.other_path||
     p->physics.submode!=6||p->physics.input_failure)return EIO;
 }
 return 0;
}
/* Explicit real Physics entry requests exercise each connected packet owner.
 * These are component calls: Manager tick and completion are not supplied. */
static int computer28_packet_modes(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_player *p=m->computers[0];
 struct ssx3_player_reset_services services={0};int e=ssx3_player_manager_course_reset_inputs(m,&services);if(e)return e;
 const int modes[]={1,2,4,5,8};uint32_t tick=m->tick;
 for(size_t i=0;i<sizeof modes/sizeof modes[0];i++){
  e=ssx3_player_reset(p,&services);if(e){fprintf(stderr,"COMPUTER28_PACKET_RESET_STOP next_mode=%d error=%d reset=%d input=%d\n",modes[i],e,p->reset.failure,p->physics.input_failure);return e;}
  e=ssx3_player_physics_change_submode(p,&services,modes[i]);if(e){fprintf(stderr,"COMPUTER28_PACKET_ENTRY_STOP mode=%d error=%d orientation=%u\n",modes[i],e,p->reset.value_390);return e;}
  if(modes[i]==8&&f->sound->race_clock_previous_5c3c)return EIO;
  struct ssx3_replay_input_record packet;
  e=ssx3_player_read_input(p,&packet);
  if(e){fprintf(stderr,"COMPUTER28_PACKET_STOP actual_submode=%d error=%d\n",modes[i],e);return e;}
  if(m->tick!=tick||m->frame.active||p->physics.input_failure)return EIO;
  fprintf(stderr,"COMPUTER28_PACKET_MODE actual_mode=%d completed\n",modes[i]);
 }
 e=ssx3_player_reset(p,&services);if(e)return e;
 const struct ssx3_player_track_path *path=NULL;
 const struct ssx3_player_track_region *jump=NULL;
 for(size_t i=0;i<services.track->primary_count&&!jump;i++){
  const struct ssx3_player_track_path *candidate=&services.track->primary[i];
  for(size_t j=0;j<candidate->region_count;j++)if(candidate->regions[j].kind==16){path=candidate;jump=&candidate->regions[j];break;}
 }
 if(!jump)return ENODATA;
 float position[4],delta[4];e=ssx3_player_track_point(path,jump->begin,position,NULL);if(e)return e;
 for(unsigned i=0;i<4;i++)delta[i]=ssx3_native_original_sub_f32(position[i],p->motion.position[i]);
 e=ssx3_player_motion_displace(&p->motion,delta);if(e)return e;
 e=ssx3_player_track_reselect(p,&services,0);if(e){fprintf(stderr,"COMPUTER28_JUMP_RESELECT_STOP error=%d\n",e);return e;}
 e=ssx3_player_track_frame(p,&services);if(e){fprintf(stderr,"COMPUTER28_JUMP_TRACK_STOP error=%d\n",e);return e;}
 struct ssx3_player_track_region rows[12];
 float end=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(p->track.other_distance),300.0f);
 size_t count=ssx3_player_track_enumerate_regions(p->track.other_path,p->track.other_distance_previous,end,rows);
 int found=0;for(size_t i=0;i<count;i++)if(rows[i].kind==16)found=1;
 if(!found){fprintf(stderr,"COMPUTER28_JUMP_MISSING authored_path=%td selected_path=%td distance=%g regions=%zu\n",path-services.track->primary,p->track.other_path-services.track->primary,(double)p->track.other_distance,count);return ENODATA;}
 e=ssx3_player_physics_change_submode(p,&services,7);if(e)return e;
 struct ssx3_replay_input_record packet;e=ssx3_player_read_input(p,&packet);if(e)return e;
 if(m->tick!=tick||m->frame.active||p->physics.input_failure)return EIO;
 e=ssx3_player_reset(p,&services);if(e)return e;
 fprintf(stderr,"COMPUTER28_PACKETS_PASS real_reset_submode_entries virtual_1A330 modes1_2_4_5_7_8 actual_authored_kind16_displacement_track_frame paths_profiles_animation_and_contact no_Manager_tick_claim\n");
 return 0;
}
/* Real profile relationship producers use the already-loaded Race owners. */
static int computer28_relationship_setup(struct player_speech_fixture *,struct ssx3_player_computer **,struct ssx3_player **);
static int computer28_relationship_promote(struct player_speech_fixture *,struct ssx3_player_computer *,struct ssx3_player *);
static int computer28_relationship_restore(struct player_speech_fixture *);
static int computer28_place_relative(struct ssx3_player *p,struct ssx3_player *q,float along)
{
 float d[4];for(unsigned k=0;k<3;k++)d[k]=p->motion.position[k]+p->transform[4+k]*along-q->motion.position[k];d[3]=0;
 return ssx3_player_motion_displace(&q->motion,d);
}
/* Component velocity is applied by the real Player virtual; it also keeps
 * ContactPhysics synchronized when the current mode requires that owner. */
static int computer28_velocity(struct ssx3_player *p,const struct ssx3_player_reset_services *s,float speed)
{
 if(!p->player_class||!p->player_class->apply_impulse)return ENODATA;
 float impulse[4];for(unsigned i=0;i<3;i++)impulse[i]=p->transform[4+i]*speed-p->velocity[i];impulse[3]=-p->velocity[3];
 return p->player_class->apply_impulse(p,s,impulse);
}
/* Relationship inputs come from the live Original profile defaults and real
 * pair responses. Earned profile changes remain until fixture-owner retirement,
 * like the accepted scoring cases; this does not write an installed save. */
static int computer28_relationship_setup(struct player_speech_fixture *f,
 struct ssx3_player_computer **chosen,struct ssx3_player **other)
{
 struct ssx3_player_manager *m=f->game.players;
 struct ssx3_player_reset_services s={0};int e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)return e;
 /* Several real Computers can share one character/profile row. Promotion
  * then changes their relationships together; 14400 keeps the last target. */
 for(int i=0;i<m->computer_count;i++)for(int j=m->player_count-1;j>=0;j--){
  struct ssx3_player *p=m->computers[i],*q=m->players[j];
  if(!p||!q||p==q||q->local_human_index!=-1||ssx3_player_view_icon_class(q))continue;
  unsigned a=s.characters->active_selections[p->selection_index],b=s.characters->active_selections[q->selection_index];
  int32_t profile;if(a>=6||b>=6||!ssx3_character_selected_category(s.characters,(unsigned)q->selection_index,&profile)||profile<0||profile>=3)return ERANGE;
  int ca=s.characters->selections[a].character,cb=s.characters->selections[b].character;
  if(ca<0||ca>=10||cb<0||cb>=10)return ERANGE;
  const struct ssx3_character_mode_slot *row=&s.characters->profiles[profile][cb].mode_slots[ca];
  if(row->kind!=1&&row->kind!=3)continue; /* Kind0 is capped below chase level. */
  int level;e=ssx3_player_proximity_relationship(&s,(unsigned)p->selection_index,(unsigned)q->selection_index,&level);if(e)return e;
  if(level>=3)continue; /* Also excludes the rival override, which always returns3. */
  /* 14400 retains the last kind-4 roster member as its direction target. */
  int later_target=0;
  for(int k=j+1;k<m->player_count;k++)if(m->players[k]!=p){
   int later;e=ssx3_player_proximity_relationship(&s,(unsigned)p->selection_index,(unsigned)k,&later);if(e)return e;
   if(later==4)later_target=1;
  }
  if(later_target)continue;
  *chosen=m->owned_computers[i];*other=q;
  fprintf(stderr,"COMPUTER28_RELATION_INPUT players=%d/%d characters=%d/%d profile=%d kind=%u level=%d points=%u\n",
   p->selection_index,q->selection_index,ca,cb,profile,row->kind,level,row->flags);
  return 0;
 }
 return ENODATA;
}
static int computer28_relationship_promote(struct player_speech_fixture *f,
 struct ssx3_player_computer *c,struct ssx3_player *q)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_player *p=&c->player;
 struct ssx3_player_reset_services s={0};int e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)return e;
 for(unsigned attempt=0;attempt<256;attempt++){
  int level;e=ssx3_player_proximity_relationship(&s,(unsigned)p->selection_index,(unsigned)q->selection_index,&level);if(e)return e;
  if(level==4)return 0;
  struct ssx3_player *pair[2]={p,q};
  for(unsigned i=0;i<2;i++){
   e=ssx3_player_physics_change_mode(pair[i],&s,0);if(e)return e;
   e=ssx3_player_physics_change_submode(pair[i],&s,0);if(e)return e;
   e=ssx3_player_frame_pose(pair[i],&s);if(e)return e;
  }
  if(!p->motion.rider||!q->motion.rider||!p->motion.rider->count||!q->motion.rider->count)return ENODATA;
  float delta[4],displacement[4],point[4];int hit=0;
  for(unsigned i=0;i<3;i++)delta[i]=p->motion.rider->parts[0].center[i]+p->transform[4+i]*25.0f-q->motion.rider->parts[0].center[i];delta[3]=0;
  e=ssx3_player_motion_displace(&q->motion,delta);if(e)return e;
  e=ssx3_player_collision_pair(p->motion.rider,q->motion.rider,s.render_world->normalization_refinement,
   s.render_world->normalization_half,displacement,point,&hit);if(e)return e;if(!hit)return ENODATA;
  e=computer28_velocity(p,&s,500.0f);if(e)return e;
  e=computer28_velocity(q,&s,-300.0f);if(e)return e;
  /* The preceding completed Manager frame owns the proximity records;
   * the next full frame performs the regular six-tick refresh once. */
  e=ssx3_player_pair_frame(p,&s);if(e)return e;
  /* Training uses the already admitted Race packet input, not a fabricated
   * packet. Steering is tested separately after the earned relationship. */
  for(unsigned i=0;i<2;i++){e=ssx3_player_physics_change_mode(pair[i],&s,0);if(e)return e;
   e=ssx3_player_physics_change_submode(pair[i],&s,6);if(e)return e;}
  uint32_t tick=m->tick;int done=0;e=manager28_pump_frame(f,&done);if(e)return e;
  if(!done||m->frame.active||m->tick!=tick+1u)return EIO;
  e=finish28_wscript_pending(f);if(e)return e;
  if(attempt%16==15)fprintf(stderr,"COMPUTER28_RELATION_PROGRESS contacts=%u level=%d tick=%u\n",attempt+1,level,m->tick);
 }
 return ETIMEDOUT;
}
static int computer28_relationship_restore(struct player_speech_fixture *f)
{return finish28_wscript_pending(f);}

static int computer28_selected_frame(struct player_speech_fixture *f,struct ssx3_player_computer *c,
 struct ssx3_player *other,unsigned stage)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_player *p=&c->player;
 struct ssx3_player_reset_services s={0};int e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)return e;
 e=ssx3_player_physics_change_mode(p,&s,0);if(e)return e;
 e=ssx3_player_physics_change_submode(p,&s,0);if(e)return e;
 e=computer28_velocity(p,&s,600.0f);if(e)return e;
 e=computer28_velocity(other,&s,300.0f);if(e)return e;
 struct ssx3_game_random random_before=f->game.process->gameplay_random;
 int observed=0;
 for(unsigned frame=0;frame<90;frame++){
  /* Explicit component entry, as in the existing packet cases. The real
   * ground pass may leave this submode on each physical frame; do not assume
   * the initial request survives while waiting for the 12-tick selector. */
  e=ssx3_player_physics_change_mode(p,&s,0);if(e)return e;
  e=ssx3_player_physics_change_submode(p,&s,0);if(e)return e;
  /* Keep the explicit physical input on its actual selected path. Otherwise
   * these airborne component frames drift past 17F50's separation limit. */
  float displacement[4];for(unsigned k=0;k<3;k++)displacement[k]=p->track.other_nearest[k]-p->motion.position[k];displacement[3]=0;
  e=ssx3_player_motion_displace(&p->motion,displacement);if(e)return e;
  e=computer28_place_relative(p,other,250.0f);if(e)return e;
  uint16_t before=c->value_f96;int before_target=c->value_ed0,before_submode=p->physics.submode;float velocity[4];memcpy(velocity,p->velocity,16);
  uint32_t tick=m->tick;int done=0;e=manager28_pump_frame(f,&done);
  if(e||!done||m->tick!=tick+1u||m->frame.active){fprintf(stderr,"COMPUTER28_BRANCH_FRAME_STOP wanted=%u before=%u tick=%u error=%d input=%d\n",stage,before,tick,e,p->physics.input_failure);return e?e:EIO;}
  e=finish28_wscript_pending(f);if(e)return e;
  if(before==stage&&before_submode==0){
   if(!observed++)fprintf(stderr,"COMPUTER28_BRANCH_EFFECTS wanted=%u target=%d expected=%d active=%u distance=%g mode=%d submode=%d steer=%g step=%g speed_limit=%g velocity_changed=%d\n",
    stage,c->value_ed0,other->selection_index,p->proximity[other->selection_index].active,
    (double)p->proximity[other->selection_index].distance,p->physics.mode,p->physics.submode,
    (double)p->channels[SSX3_PLAYER_BEND_260].target,(double)p->channels[SSX3_PLAYER_BEND_260].step,
    (double)p->speed_limit_350,memcmp(velocity,p->velocity,16)!=0);
   if(p->physics.input_failure||!isfinite(p->speed_limit_350)||!player_dynamic_finite(p->velocity,4)||
      !isfinite(p->channels[SSX3_PLAYER_BEND_260].target))return EIO;
   /* A real recovery/contact can consume the frame before steering. Wait
    * for an actual control effect rather than failing at its first takeover. */
   /* 16450/160D0 apply their steering before 17F50 may release the target
    * in this same packet. Check the target consumed, not the next stage's. */
   if(before_target!=other->selection_index||!p->proximity[other->selection_index].active||
      p->proximity[other->selection_index].distance>1050.0f||!(p->speed_limit_350>0.0f)||
      !(p->channels[SSX3_PLAYER_BEND_260].step>0.0f)||!memcmp(velocity,p->velocity,16))continue;
   fprintf(stderr,"COMPUTER28_BRANCH stage=%u target=%d next_target=%d tick=%u steer=%g step=%g speed_limit=%g velocity_changed=%d rng_before=%08x rng_after=%08x\n",
    stage,before_target,c->value_ed0,m->tick,(double)p->channels[SSX3_PLAYER_BEND_260].target,(double)p->channels[SSX3_PLAYER_BEND_260].step,
    (double)p->speed_limit_350,memcmp(velocity,p->velocity,16)!=0,random_before.accumulator,f->game.process->gameplay_random.accumulator);
   return 0;
  }
 }
 fprintf(stderr,"COMPUTER28_BRANCH_TIMEOUT wanted=%u stage=%u target=%d mode=%d submode=%d separation=%g tick=%u\n",
  stage,c->value_f96,c->value_ed0,p->physics.mode,p->physics.submode,(double)p->track.other_separation,m->tick);
 return ETIMEDOUT;
}
/* Exercise the existing six-player Race owners.  Real proximity chooses the
 * target. Real pair outcomes provide the relationship change.
 * Every frame and proximity refresh is advanced by the real Manager. */
static int computer28_follow_branches(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_player_reset_services s={0};
 int e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)return e;
 struct ssx3_player_computer *c=NULL;struct ssx3_player *other=NULL;
 int relationship_open=0,positions_saved=0;float positions[6][4];
 e=computer28_relationship_setup(f,&c,&other);if(e)goto done;relationship_open=1;
 if(!c||!other||other==&c->player||ssx3_player_view_icon_class(other)){e=ENODATA;goto done;}
 struct ssx3_player *p=&c->player;
 for(int i=0;i<m->player_count;i++)memcpy(positions[i],m->players[i]->motion.position,16);positions_saved=1;
 /* Move non-participants through their actual motion owners, outside 17F50's
  * 700-unit window.  The target remains a real roster member. */
 for(int i=0;i<m->player_count;i++)if(m->players[i]!=p&&m->players[i]!=other){
  struct ssx3_player *q=m->players[i];float position[4],delta[4];int within=0;
  if(!p->track.other_path){e=ENODATA;goto done;}
  e=ssx3_player_track_point(p->track.other_path,p->track.other_distance+3000.0f+600.0f*i,position,&within);if(e)goto done;
  float dx=position[0]-p->motion.position[0],dy=position[1]-p->motion.position[1];
  if(!within||dx*dx+dy*dy<=1100.0f*1100.0f){e=ENODATA;goto done;}
  for(unsigned k=0;k<3;k++)delta[k]=position[k]-q->motion.position[k];delta[3]=0;
  e=ssx3_player_motion_displace(&q->motion,delta);if(e)goto done;
  e=ssx3_player_track_reselect(q,&s,0);if(e)goto done;
  e=ssx3_player_track_frame(q,&s);if(e)goto done;
 }
 e=computer28_selected_frame(f,c,other,2);if(e)goto done;
 f->stage="computer28 admitted relationship promotion";
 e=computer28_relationship_promote(f,c,other);if(e)goto done;
 {int kind;e=ssx3_player_proximity_relationship(&s,(unsigned)p->selection_index,(unsigned)other->selection_index,&kind);if(e)goto done;if(kind!=4){e=ENODATA;goto done;}}
 /* 17F50 retains direction while its target is retained.  Let the real
  * distance test release it and return to cruise before seeking again. */
 f->stage="computer28 release avoid target";
 e=ssx3_player_physics_change_mode(p,&s,0);if(e)goto done;
 e=ssx3_player_physics_change_submode(p,&s,0);if(e)goto done;
 for(unsigned frame=0;frame<30&&c->value_ed0>=0;frame++){
  e=ssx3_player_physics_change_mode(p,&s,0);if(e)goto done;
  e=ssx3_player_physics_change_submode(p,&s,0);if(e)goto done;
  e=computer28_place_relative(p,other,1500.0f);if(e)goto done;
  uint32_t tick=m->tick;int completed=0;e=manager28_pump_frame(f,&completed);
  if(e||!completed||m->tick!=tick+1u){if(!e)e=EIO;goto done;}
  e=finish28_wscript_pending(f);if(e)goto done;
 }
 if(c->value_ed0>=0){e=ETIMEDOUT;goto done;}
 f->stage="computer28 selected chase frame";
 e=computer28_selected_frame(f,c,other,3);if(e)goto done;
 fprintf(stderr,"COMPUTER28_FOLLOW_PASS real_pair_relationship selected_avoid_and_chase_frames explicit_component_mode0_entries no_production_riding_claim\n");
 done:
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(!e)e=x;}
 if(positions_saved)for(int i=0;i<m->player_count;i++){
  float d[4];for(unsigned k=0;k<4;k++)d[k]=positions[i][k]-m->players[i]->motion.position[k];
  int x=ssx3_player_motion_displace(&m->players[i]->motion,d);if(!e)e=x;
  x=ssx3_player_reset(m->players[i],&s);if(!e)e=x;
 }
 {int x=finish28_wscript_pending(f);if(!e)e=x;}
 if(relationship_open){int x=computer28_relationship_restore(f);if(!e)e=x;}
 return e;
}
/* Locate a real placement with no authored kind16 in the actual 300-unit
 * query. The undefined Source output must retain a failure, not a fake byte. */
static int computer28_missing_jump(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_player *p=m->computers[0];
 struct ssx3_player_reset_services services={0};int e=ssx3_player_manager_course_reset_inputs(m,&services);if(e)return e;
 e=ssx3_player_reset(p,&services);if(e)return e;
 struct ssx3_player_track_region regions[12];
 float end=ssx3_native_pc24_add_store(ssx3_native_pc24_load_extended(p->track.other_distance),300.0f);
 size_t n=ssx3_player_track_enumerate_regions(p->track.other_path,p->track.other_distance_previous,end,regions);
 for(size_t i=0;i<n;i++)if(regions[i].kind==16)return ENODATA;
 return ssx3_player_physics_change_submode(p,&services,7);
}
static int player_computer28_probe(struct player_speech_fixture *f)
{
 struct ssx3_native_gameplay_state *g=&f->game;struct ssx3_player_manager *m=g->players;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 struct ssx3_game_mode_selection *mode=&g->process->game_mode.selection;
 if(!m||!services||m->player_count!=2||m->human_count!=2||m->computer_count||m->computer_actor_count||
    m->mission_count||!m->focus||!m->danger||g->actor_registry||g->course||g->course_input||
    !g->world||!g->process->ai_paths.initialized||mode->session!=1)return ENODATA;
 struct ssx3_game_mode_selection saved_mode=*mode;
 const struct ssx3_character_process *characters=f->reset.characters;
 if(!characters||!f->reset.service_data)return ENODATA;
 struct ssx3_character_selection saved_selection[6];
 for(unsigned i=0;i<6;i++){
  unsigned j=characters->active_selections[i];if(j>=6)return ERANGE;
  saved_selection[i]=f->reset.service_data->current_selections[j];
 }
 int32_t saved_state=m->state,saved_ranking=m->ranking_kind;uint8_t saved_selector=m->state_flag_15;
 unsigned original_borrowers=g->player_borrowers;unsigned opened_modes=0,hud=0,course=0,input=0,queries=0,crowd=0,dynamic=0,registry=0,map_bound=0,changed=0;
 int native=0,accepted=0,e=0,done=0,old_path=0,new_path=0,rival_retired_human=0;uint32_t tick=0;
 #define C28_REQUIRE(x) do{if(!(x)){if(!e)e=EIO;goto cleanup;}}while(0)
 f->stage="computer28 actual saved/current Human selection commit";
 for(unsigned i=0;i<2;i++){
  e=color27_selection(services,i,saved_selection[i].character,saved_selection[i].variant);if(e)goto cleanup;
 }
 e=computer28_human_controllers(f);if(e)goto cleanup;
 f->stage="computer28 Race Source path selector before mode change";
 e=ssx3_ai_paths_select(&f->track_ids,services,mode,1,&old_path);if(e)goto cleanup;
 /* Real kind-0 setters: session1/category0 is enabled and admits four AI;
  * event0 is the authored Race. Restore the changed selection on all exits. */
 f->stage="computer28 Race category event variant";
 changed=1;
 if(!ssx3_game_services_mode_category(services,0,&accepted,&native)){e=native?native:EIO;goto cleanup;}
 C28_REQUIRE(accepted);accepted=0;native=0;
 if(!ssx3_game_services_mode_event(services,0,&accepted,&native)){e=native?native:EIO;goto cleanup;}
 C28_REQUIRE(accepted);accepted=0;native=0;
 if(!ssx3_game_services_mode_variant(services,4,&accepted,&native)){e=native?native:EIO;goto cleanup;}
 C28_REQUIRE(accepted&&mode->category==0&&mode->event==0&&mode->variant==4&&mode->course==saved_mode.course);
 e=ssx3_ai_paths_select(&f->track_ids,services,mode,1,&new_path);if(e)goto cleanup;
 C28_REQUIRE(old_path&&new_path&&old_path==new_path);
 /* Same BAM collision component, same course and same real section selector;
  * no full World/course-loading assertion is made here. */
 f->stage="computer28 real GameMode and Human reset";
 if(!g->process->game_mode.manager){e=ssx3_native_game_process_open_game_modes(g->process);if(e)goto cleanup;opened_modes=1;}
 /* CD870 needs a live previous owner, supplied by the process constructor.
  * Start Race here instead of resetting that owner to the invalid index -1. */
 e=ssx3_game_mode_select_race(&g->process->game_mode,0,m,services,characters,f->reset.service_data);if(e)goto cleanup;
 {
  struct ssx3_player_reset_services s={0};e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)goto cleanup;
  for(unsigned i=0;i<2;i++){e=ssx3_player_reset(m->humans[i],&s);if(e)goto cleanup;}
 }
 f->stage="computer28 Race HUD Course and real Sound context";
 struct ssx3_game_configuration *config=NULL;native=0;
 if(!ssx3_game_services_configuration(services,&config,&native)){e=native?native:EIO;goto cleanup;}
 e=ssx3_gameplay_hud_ui_open(&f->gameplay_hud,g,config);if(e)goto cleanup;hud=1;
 e=ssx3_native_gameplay_open_course(g);if(e)goto cleanup;course=1;
 e=ssx3_native_gameplay_open_course_input(g);if(e)goto cleanup;input=1;
 e=ssx3_sound_gameplay_queries_open(f->sound,g);if(e)goto cleanup;queries=1;
 e=ssx3_native_gameplay_open_crowd2d_sound(g,f->sound->process);if(e)goto cleanup;crowd=1;
 e=ssx3_native_gameplay_open_dynamic_objects(g);if(e)goto cleanup;dynamic=1;
 e=ssx3_native_gameplay_open_actor_registry(g);if(e)goto cleanup;registry=1;
 e=ssx3_wscript_bind_map(&f->world_scripts,&f->world.maps);if(e)goto cleanup;map_bound=1;
 e=ssx3_native_gameplay_bind_actor_script(g,&f->world_scripts);if(e)goto cleanup;
 f->stage="computer28 initialized Source rank-Sound state word";
 C28_REQUIRE(g->state_service.source_fields_initialized&&g->state_service.current!=4);
 f->stage="computer28 four real Computer allocations loads and 12710 reset";
 e=computer28_load_four(f);if(e)goto cleanup;
 e=computer28_course_reset(f);if(e)goto cleanup;
 C28_REQUIRE(g->player_borrowers==original_borrowers+4);
 /* Explicit component state request prevents Source state2 entry from
  * excluding Computers. This does not assert GameModule progression. */
 ssx3_player_manager_set_state(m,3);m->state_flag_15=1;
 /* Focus on the changed Race graph once the actual six owners are live.
  * The common cleanup below retires their real loans and parents. */
 if(getenv("SSX3_NATIVE_TEST_CAREER_AWARDS28")||getenv("SSX3_NATIVE_TEST_AUDIO46_CHARTUNE")){
  e=player_race_finish28_probe(f);goto cleanup;
 }
 float current[4],elapsed[4];
 for(unsigned i=0;i<4;i++){current[i]=m->computers[i]->physics.animation_state.current;elapsed[i]=m->computers[i]->physics.animation_state.elapsed;}
 struct ssx3_game_random before_rng=g->process->gameplay_random;
 f->stage="computer28 20 real six-rider mode6 frames";
 for(unsigned n=0;n<20;n++){
  tick=m->tick;done=0;e=manager28_pump_frame(f,&done);
  C28_REQUIRE(!e&&done&&!m->frame.active&&m->tick==tick+1u&&m->state_flag_15==1);
  for(unsigned i=0;i<4;i++)C28_REQUIRE(m->computers[i]->physics.submode==6&&!m->computers[i]->physics.input_failure);
  if(n==0)for(unsigned i=0;i<4;i++)C28_REQUIRE(m->computers[i]->physics.animation_state.current!=current[i]||m->computers[i]->physics.animation_state.elapsed!=elapsed[i]);
 }
 /* At the real tick-zero first frame, selection5 cannot take either constant
  * branch of 17AA0, so it must draw from the shared 202C70 owner. */
 C28_REQUIRE(memcmp(&before_rng,&g->process->gameplay_random,sizeof before_rng)!=0);
 fprintf(stderr,"COMPUTER28_RACE_MODE6_PASS actual_Race_setters real_four_Computer_factory_load_reset 20_real_frames six_roster ranking1 actual_202C70 before=%08x after=%08x axis5=%g component_selector\n",before_rng.accumulator,g->process->gameplay_random.accumulator,(double)m->owned_computers[3]->value_e70);
 f->stage="computer28 real connected packet modes";
 e=computer28_packet_modes(f);if(e)goto cleanup;
 f->stage="computer28 actual mode0 FA8 frames";
 {
  struct ssx3_player_reset_services s={0};e=ssx3_player_manager_course_reset_inputs(m,&s);if(e)goto cleanup;
  e=ssx3_player_physics_change_mode(m->computers[0],&s,0);if(e)goto cleanup;
  e=ssx3_player_physics_change_submode(m->computers[0],&s,0);if(e)goto cleanup;
 }
 for(unsigned n=0;n<10;n++){
  tick=m->tick;done=0;e=manager28_pump_frame(f,&done);
  C28_REQUIRE(!e&&done&&!m->frame.active&&m->tick==tick+1u&&m->state_flag_15==1);
 }
 fprintf(stderr,"COMPUTER28_FA8_PASS real_Physics_mode0_entry ten_selected_roster_frames native_stage=%u target=%d submode=%d\n",m->owned_computers[0]->value_f96,m->owned_computers[0]->value_ed0,m->computers[0]->physics.submode);
 f->stage="computer28 selected avoid and chase";
 e=computer28_follow_branches(f);if(e)goto cleanup;
 f->stage="computer28 authentic missing kind16 failure and retirement";
 e=computer28_missing_jump(f);if(e)goto cleanup;
 tick=m->tick;done=0;e=manager28_pump_frame(f,&done);
 C28_REQUIRE(e==ENOTSUP&&!done&&m->tick==tick&&m->frame.active&&m->state3_input.error==ENOTSUP&&
  m->computers[0]->physics.input_failure==ENOTSUP&&ssx3_player_manager_retire_computers_for_phase(m,0)==EBUSY);
 e=ssx3_player_manager_frame_abort(m);C28_REQUIRE(e==ENOTSUP&&!m->frame.active&&m->tick==tick);
 e=ssx3_player_manager_retire_computers_for_phase(m,0);
 C28_REQUIRE((!e||e==ENOTSUP)&&!m->computer_count&&m->player_count==2);e=0;
 f->stage="computer28 fresh four-owner factory reset reuse";
 e=computer28_load_four(f);if(e)goto cleanup;e=computer28_course_reset(f);if(e)goto cleanup;
 m->state_flag_15=1;tick=m->tick;done=0;e=manager28_pump_frame(f,&done);
 C28_REQUIRE(!e&&done&&m->tick==tick+1u);
 fprintf(stderr,"COMPUTER28_RACE_REUSE_PASS real_missing_kind16_retained_abort real_four_retirement factory_load_reset_and_frame\n");
 e=player_race_finish28_probe(f);if(e)goto cleanup;
 e=player_rival28_computer_probe(f,&rival_retired_human);if(e)goto cleanup;
 cleanup:
 if(e)fprintf(stderr,"COMPUTER28_RACE_STOP stage=%s error=%d frame=%u input=%u/%d construct=%u/%d tick=%u\n",f->stage,e,m->frame.stage,m->state3_input.stage,m->state3_input.error,m->phase_construct.stage,m->phase_construct.failure,m->tick);
 if(e)fprintf(stderr,"COMPUTER28_CONTEXT proximity_error=%d selector=%u module_word=%d initialized=%u first_id=%d second_id=%d\n",m->proximity_failure,m->state_flag_15,g->state_service.current,g->state_service.source_fields_initialized,f->reset.service_data->current_selections[characters->active_selections[0]].identity,f->reset.service_data->current_selections[characters->active_selections[1]].identity);
 if(m->frame.active){int x=ssx3_player_manager_frame_abort(m);if(m->frame.active)return x?x:EBUSY;}
 if(m->course_reset_stage){int x=ssx3_player_manager_cancel_course_reset(m);if(m->course_reset_stage)return x?x:EBUSY;if(!e)e=x;}
 if(m->phase_construct.kind){int x=ssx3_player_manager_cancel_phase_construction(m);if(m->phase_construct.kind)return x?x:EBUSY;if(!e)e=x;}
 if(m->computer_count){int x=getenv("SSX3_NATIVE_TEST_CAREER_AWARDS28")?rival28_retire_computers(f):ssx3_player_manager_retire_computers_for_phase(m,0);if(m->computer_count)return x?x:EBUSY;if(!e)e=x;}
 ssx3_player_manager_set_state(m,saved_state);m->state_flag_15=saved_selector;
 {int x=ssx3_player_manager_set_ranking(m,saved_ranking);if(!e)e=x;}
 if(registry){int x=ssx3_native_gameplay_close_actor_registry(g);if(!e)e=x;}
 if(dynamic){int x=ssx3_native_gameplay_close_dynamic_objects(g);if(!e)e=x;}
 if(crowd){int x=ssx3_native_gameplay_close_crowd2d(g);if(!e)e=x;}
 if(map_bound){int x=ssx3_wscript_unbind_map(&f->world_scripts);if(!e)e=x;}
 if(queries){int x=ssx3_sound_gameplay_queries_close(f->sound);if(!e)e=x;}
 if(input){int x=ssx3_native_gameplay_close_course_input(g);if(!e)e=x;}
 if(course){int x=ssx3_native_gameplay_close_course(g);if(!e)e=x;}
 if(hud){int x=ssx3_gameplay_hud_ui_close(&f->gameplay_hud);if(!e)e=x;}
 /* Preserve the process-owned GameMode allocation; its original parent owns
  * retirement. No stale retained pointer is restored after a close. */
 (void)opened_modes;
 if(changed){
  for(unsigned i=0;i<6;i++){int x=color27_selection(services,i,saved_selection[i].character,saved_selection[i].variant);if(!e)e=x;}
  native=0;accepted=0;if(!ssx3_game_services_mode_category(services,saved_mode.category,&accepted,&native)){if(!e)e=native?native:EIO;}else if(!accepted&&!e)e=ENODATA;
  native=0;accepted=0;if(!ssx3_game_services_mode_event(services,saved_mode.event,&accepted,&native)){if(!e)e=native?native:EIO;}
  native=0;accepted=0;if(!ssx3_game_services_mode_variant(services,saved_mode.variant,&accepted,&native)){if(!e)e=native?native:EIO;}else if(!accepted&&!e)e=ERANGE;
  if(m->human_count==2){int x=computer28_human_controllers(f);if(!e)e=x;}
  else if(m->human_count==1){int x=0;if(!ssx3_game_services_character_controller(services,0,m->humans[0]->local_human_index,&x)&&!e)e=x?x:EIO;}
  ssx3_game_mode_selection_set_base(mode,saved_mode.base);
  native=0;if(!ssx3_game_services_restore_active_selection_snapshot(services,&native)&&!e)e=native?native:EIO;
 }
 if(!e&&(m->player_count!=(rival_retired_human?1:2)||m->computer_count||g->player_borrowers!=original_borrowers-(unsigned)rival_retired_human))e=EIO;
 #undef C28_REQUIRE
 return e;
}
