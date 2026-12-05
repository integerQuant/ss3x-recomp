#include "native_gameplay_world.h"
#include "native_grid_world.h"
#include "native_grid_descriptor.h"
#include "native_grid_capacity.h"
#include "native_player_owner.h"
#include "native_player_lifecycle.h"
#include "native_player_jump_frame.h"
#include "native_player_reset.h"
#include "native_player_transition.h"
#include "native_player_world_owner.h"
#include "native_player_nearby_query.h"
#include "native_player_nearby_impact.h"
#include "native_player_world_query.h"
#include "native_player_ground_probe.h"
#include "native_player_ground_reaction.h"
#include "native_player_ground_frame.h"
#include "native_player_frame.h"
#include "native_player_wall_contact.h"
#include "native_player_wall_submode.h"
#include "native_menu_animation_owner.h"
#include "native_gameplay_owner.h"
#include "native_game_process_context.h"
#include "native_player_route_math.h"
#include "native_menu_scene_lifetime.h"
#include "native_menu_mesh_scene.h"
#include "native_renderer_owner.h"
#include "native_renderer_matrix.h"
#include "native_renderer_numeric.h"
#include "native_grid_object.h"
#include "native_grid_record12.h"
#include "native_player_impact.h"
#include "native_player_collision_response.h"
#include <errno.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int player_bam40_load_file(struct ssx3_grid_world *w,struct ssx3_grid_world_load *load,
 size_t group,unsigned kind,unsigned selector,const char *dir,int required)
{
 char name[512];snprintf(name,sizeof name,"%s/%u-%08x.bin",dir,kind,selector);
 FILE *f=fopen(name,"rb");if(!f)return required?ENOENT:0;
 if(fseek(f,0,SEEK_END)){fclose(f);return EIO;}long n=ftell(f);
 if(n<0||fseek(f,0,SEEK_SET)){fclose(f);return EIO;}
 void *bytes=malloc((size_t)n? (size_t)n:1);if(!bytes){fclose(f);return ENOMEM;}
 if(fread(bytes,1,(size_t)n,f)!=(size_t)n){free(bytes);fclose(f);return EIO;}
 fclose(f);int ok=ssx3_grid_world_load(w,load,group,kind,selector,bytes,(size_t)n,0);free(bytes);
 if(!ok)fprintf(stderr,"Player resource load group=%zu kind=%u selector=%08x record12_error=%d record16_error=%d\n",
  group,kind,selector,load->record12_error,load->record16_error);
 return ok?0:EIO;
}

/* Join to the existing test_group_audio fixture after a real Player load.
 * The descriptor, world, renderer, animation and Player all belong to that
 * fixture. dir contains the exact group-129 archive extraction described in
 * ROUTE-REVIEW.md; no renderer, actor, or query result is fabricated. */
static int player_bam40_probe(struct ssx3_gameplay_world *game,
 const struct ssx3_grid_descriptor *d,struct ssx3_player *p,
 const struct ssx3_player_reset_services *services,const char *dir,int score_scope)
{
 if(!game||!d||!p||!services||!dir||!p->scene_lifetime||!p->nearby.scene||
    !services->world||!services->animations||!services->render_world)return EINVAL;
 struct ssx3_grid_world *w=&game->parent.grid.world;
 if(!d->sections||!d->groups||d->section_count<=40||d->group_count<=129||
    !w->categories||!w->groups||w->category_count<=40||w->group_count<=129||
    d->sections[40].group_index!=129||
    w->categories[40]||w->groups[129].entries)return EINVAL;
 struct ssx3_grid_world_load load={0};int opened=0,group=0,capacity=0,error=0,touched=0,translated=0;const char *stage="open";float applied[4]={0};
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(services->world->world!=game||services->render_world!=game->render||
    p->nearby.scene!=w->spatial_owner||!scene||!scene->bone_transforms||p->load_prefix.binding.board_root<0||
    (size_t)p->load_prefix.binding.board_root>=scene->pose_count)return ENODATA;
 if(!w->capacity)return ENODATA;
 error=ssx3_grid_capacity_open_section(w->capacity,40,"BAM40");if(error)return error;capacity=1;
 if(!ssx3_grid_world_open_category(w,40,d->sections[40].resource_counts)){error=ENOMEM;goto done;}
 opened=1;
 if(!ssx3_grid_world_open_group(w,129,d->groups[129].records)){error=ENOMEM;goto done;}group=1;
 const unsigned kinds[]={0,2,3,8,12};
 for(unsigned k=0;k<5;k++){
  unsigned kind=kinds[k];
  for(size_t i=0;i<w->categories[40]->count[kind];i++){
   if(i>0xffffffu){error=EOVERFLOW;goto done;}
   error=player_bam40_load_file(w,&load,129,kind,((unsigned)i<<8)|40,dir,kind==3||kind==8||kind==12);
   if(error)goto done;
  }
 }
 error=player_bam40_load_file(w,&load,129,16,40,dir,1);if(error)goto done;
 struct ssx3_grid_path *path=w->categories[40]->slots[8][0].object;
 if(!path||!path->ready||path->count<2||!(path->metadata_packed&1)){error=EIO;goto done;}
 float center[4];ssx3_player_route_sample(&path->nodes[0],0.5f,center);
 for(unsigned i=0;i<4;i++)if(!isfinite(center[i])){error=ERANGE;goto done;}
 /* Reset and mode entry use the actual Player, animation and Physics owners.
  * The actual 29400 displace moves its collision spheres with the Player. */
 error=ssx3_player_reset(p,services);if(error)goto done;touched=1;
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 error=ssx3_player_physics_change_mode(p,services,0);if(!error)error=ssx3_player_physics_change_submode(p,services,0);if(error)goto done;
 float *board=scene->bone_transforms[p->load_prefix.binding.board_root];float delta[4];
 for(unsigned i=0;i<3;i++)delta[i]=center[i]-(board[i]+p->motion.position_990[i]);
 delta[3]=0.0f;error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;memcpy(applied,delta,sizeof applied);translated=1;
 struct ssx3_scene_spatial_box box;
 memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);
 memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
 int captured=0;for(int32_t i=0;i<p->nearby.other_count;i++)
  if(p->nearby.other[i]==&path->nodes[0].spatial)captured=1;
 if(!captured||path->lifetime.references<2){error=EIO;goto done;}
 struct ssx3_player_ground_contact contact={0};int hit=0;
 error=ssx3_player_ground_probe(p,scene,services->render_world,
  p->load_prefix.animation.animation,services->animations,&contact,&hit);if(error)goto done;
 int authored=0;
 if(contact.path)for(size_t i=0;i<w->categories[40]->count[8];i++)
  if(w->categories[40]->slots[8][i].object==contact.path)authored=1;
 if(!hit||!authored||contact.surface_index!=contact.path->metadata_high){error=EIO;goto done;}
 /*45D10/45C90 use the same loaded HEAD pose and real queried contact.
  *This qualifies configuration/entry only, not29660's wall predicates or
  *the still-guarded mode5 frame. Preserve the enclosing route case's input. */
 float velocity[4];memcpy(velocity,p->velocity,sizeof velocity);
 error=ssx3_player_wall_configure(&p->physics.wall_contact,p,scene,services->render_world,0.5f,&contact);
 if(!error)error=ssx3_player_wall_enter(&p->physics.wall_contact,p);
 if(!error&&(p->physics.wall_contact.duration!=0.5f||p->physics.wall_contact.elapsed!=0.0f||
    memcmp(p->physics.wall_contact.normal,contact.normal,sizeof contact.normal)||
    memcmp(p->physics.wall_contact.contact_position,contact.point,sizeof contact.point)))error=EIO;
 memcpy(p->velocity,velocity,sizeof velocity);if(error)goto done;
 /*The same actual route/material now drives2B240, its scoring/landing
  *effects and the distinct mode4/submode7 owners. No contact is injected. */
 stage="reaction-loop";
 for(unsigned mode=0;mode<4;mode++){
  if(mode){
   error=ssx3_player_reset(p,services);if(error)goto done;
   /*Reset changes root/node state; evaluate its actual Rider before using
    *bone coordinates in a second spatial query. */
   error=ssx3_player_frame_pose(p,services);if(error)goto done;
   error=ssx3_player_physics_change_mode(p,services,mode==1?1:0);if(!error)error=ssx3_player_physics_change_submode(p,services,0);if(error)goto done;
   board=scene->bone_transforms[p->load_prefix.binding.board_root];
   for(unsigned i=0;i<3;i++)delta[i]=center[i]-(board[i]+p->motion.position_990[i]);
   delta[3]=0;error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;memcpy(applied,delta,sizeof applied);translated=1;
   memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
   error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
   error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
  }
  int reacted=0;
  if(mode==2||mode==3){
   error=ssx3_player_physics_change_submode(p,services,mode==2?1:3);if(error)goto done;
   const struct ssx3_replay_input_record packet={0};
   error=mode==2?ssx3_player_ground_lean_frame(p,services,&packet):ssx3_player_trick_return_frame(p,services,&packet);if(error)goto done;
   reacted=p->physics.mode==4&&p->physics.submode==(mode==2?1:3);
  }else if(!mode){
   const struct ssx3_replay_input_record packet={0};
   error=ssx3_player_ground_frame(p,services,&packet);if(error)goto done;
   reacted=p->physics.mode==4&&p->physics.submode==7;
  }else {error=ssx3_player_ground_reaction(p,services,&services->module->process->player,&reacted);if(error)goto done;}
  if(!reacted||p->physics.mode!=4||p->physics.submode!=(mode==2?1:mode==3?3:7)||p->reset.value_390<1||p->reset.value_390>4||
     (mode<2&&(p->physics.landing.index!=-1||p->physics.landing.value!=0.0f))){fprintf(stderr,"BAM40 reaction input_mode=%u hit=%d mode=%d submode=%d class=%u landing=%d/%g\n",mode,reacted,p->physics.mode,p->physics.submode,p->reset.value_390,p->physics.landing.index,p->physics.landing.value);fprintf(stderr,"BAM40 velocity=%g,%g,%g,%g board=%g,%g,%g position990=%g,%g,%g route=%g,%g,%g query=%d\n",p->velocity[0],p->velocity[1],p->velocity[2],p->velocity[3],board[0],board[1],board[2],p->motion.position_990[0],p->motion.position_990[1],p->motion.position_990[2],center[0],center[1],center[2],p->nearby.other_count);error=EIO;goto done;}
  if(mode==0){
   /* Packet action byte -1 is the real no-selection representation. */
   const struct ssx3_replay_input_record landing={0x01fe0000u,0};
   error=ssx3_player_landing_frame(p,services,&landing);if(error)goto done;
   if(p->physics.submode!=7){error=EIO;goto done;}
   stage="special-score";
 if(mode==0){
    /* The existing score fixture uses prepared trick scalars; the score,
     * 2F040 charge, reaction and special entry below are real operations. */
    ssx3_rider_metrics_clear_trick(p->metrics);
    p->metrics->trick.score=1.0f;p->metrics->trick.multiplier=1.0f;
    float gain=0.0f;
    error=ssx3_player_finish_jump_score(p,0,0,&gain);if(error)goto done;
    if(!(gain>0.0f)){error=EIO;goto done;}
    error=ssx3_player_apply_score_gain(p,gain,1);if(error)goto done;
    if(!(p->effect_intensity_35c>0.0f)||(p->effect_value_ad4&2u)==0){error=EIO;goto done;}
    const struct ssx3_replay_input_record select={0,0};
    stage="special-enter";
 error=ssx3_player_landing_frame(p,services,&select);if(error)goto done;
    if(p->physics.submode!=12||p->physics.special_trick.phase!=0||p->physics.special_trick.index!=0){error=EIO;goto done;}
    /* Move the real Player out of the route contact so 2B240 naturally
     * declines while its authored Rider entry and exit clips advance. */
    float away[4]={4096.0f,0.0f,0.0f,0.0f};
    error=ssx3_player_motion_displace(&p->motion,away);if(error)goto done;
    for(unsigned i=0;i<4;i++)applied[i]+=away[i];
    memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
    error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
    error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
    const struct ssx3_replay_input_record release={0x007f8000u,0};
    if(score_scope){
    const struct ssx3_replay_input_record row0_hold={0,0};
    unsigned special_hold=0;int loop0=0;float special_start=p->metrics->trick.value_64;
    while(p->physics.submode==12&&special_hold++<360){
     error=ssx3_player_frame_pose(p,services);if(error)goto done;
     error=ssx3_player_special_trick_frame(p,services,&row0_hold);if(error)goto done;
     ssx3_player_channels_update(p->channels);
     if(p->physics.special_trick.phase==1){
      uint32_t choice=p->load_prefix.animation.animation->current[2];
      if(choice==0xd9u||choice==0xdau)loop0=1;
      error=ssx3_player_metrics_frame(p);if(error)goto done;
      if(loop0&&ssx3_native_original_compare_f32(p->metrics->trick.value_64,special_start)==SSX3_NUM_GREATER)break;
     }
    }
    if(!loop0||ssx3_native_original_compare_f32(p->metrics->trick.value_64,special_start)!=SSX3_NUM_GREATER){error=EIO;goto done;}
    }
    unsigned trick_ticks=0;int saw_exit=0;
    stage="special-frame";
 while(p->physics.submode==12&&trick_ticks++<360){
     error=ssx3_player_frame_pose(p,services);if(error)goto done;
     error=ssx3_player_special_trick_frame(p,services,&release);if(error)goto done;
     if(p->physics.special_trick.phase==2)saw_exit=1;
     ssx3_player_channels_update(p->channels);
    }
    if(p->physics.submode==12||!saw_exit){error=EIO;goto done;}
    if(score_scope){
    /* Rows 1..3 are selected by the actual landing packet. Row 0's real
     * exit returns to landing 7 with its earned charge still owned. */
    for(uint32_t row=1;row<4;row++){
     if(p->physics.mode!=4||p->physics.submode!=7||
        !(p->effect_intensity_35c>0.0f)||(p->effect_value_ad4&2u)==0){error=EIO;goto done;}
     const struct ssx3_replay_input_record choose={row<<17,0};
     error=ssx3_player_landing_frame(p,services,&choose);if(error)goto done;
     if(p->physics.submode!=12||p->physics.special_trick.index!=(int32_t)row){error=EIO;goto done;}
     const struct ssx3_replay_input_record hold_row={row<<15,0};
     unsigned holding=0;int loop=0;float before=p->metrics->trick.value_64;
     while(p->physics.submode==12&&holding++<360){
      error=ssx3_player_frame_pose(p,services);if(error)goto done;
      error=ssx3_player_special_trick_frame(p,services,&hold_row);if(error)goto done;
      ssx3_player_channels_update(p->channels);
      if(p->physics.special_trick.phase==1){
       uint32_t choice=p->load_prefix.animation.animation->current[2],base=0xd5u+row*8u;
       if(choice==base+4u||choice==base+5u)loop=1;
       error=ssx3_player_metrics_frame(p);if(error)goto done;
       if(loop&&ssx3_native_original_compare_f32(p->metrics->trick.value_64,before)==SSX3_NUM_GREATER)break;
      }
     }
     if(!loop||ssx3_native_original_compare_f32(p->metrics->trick.value_64,before)!=SSX3_NUM_GREATER){error=EIO;goto done;}
     unsigned frames=0;int exited=0;
     while(p->physics.submode==12&&frames++<360){
      error=ssx3_player_frame_pose(p,services);if(error)goto done;
      error=ssx3_player_special_trick_frame(p,services,&release);if(error)goto done;
      if(p->physics.special_trick.phase==2)exited=1;
      ssx3_player_channels_update(p->channels);
     }
     if(p->physics.submode==12||!exited){error=EIO;goto done;}
    }
    fprintf(stderr,"PLAYER_SPECIAL_ROWS rows=0,1,2,3 authored_entry_loop_exit=1 metrics=1\n");
    /* The authored special finishes above produced the live chain and its
     * deadline. Let the real mode-0 metrics frames expire it naturally. */
    stage="score-chain-expiry";
    if(p->metrics->chain_count<2||!p->metrics->chain_bonus||
       ssx3_native_original_compare_f32(p->metrics->chain_deadline,0.0f)!=SSX3_NUM_GREATER){error=EIO;goto done;}
    uint32_t earned_bonus=p->metrics->chain_bonus,before_total;memcpy(&before_total,&p->metrics->statistics.total_score,4);
    error=ssx3_player_physics_change_submode(p,services,13);if(!error)error=ssx3_player_physics_change_mode(p,services,0);
    if(!error)error=ssx3_player_physics_change_submode(p,services,0);if(error)goto done;
    unsigned expiry_frames=0;
    while(p->metrics->chain_count&&expiry_frames++<180){error=ssx3_player_metrics_frame(p);if(error)goto done;}
    uint32_t after_total;memcpy(&after_total,&p->metrics->statistics.total_score,4);
    if(p->metrics->chain_count||p->metrics->chain_bonus||after_total!=before_total+earned_bonus||
       p->metrics->hud[7].value!=p->metrics->statistics.total_score||
       p->metrics->statistics.total_score==p->metrics->live_score){error=EIO;goto done;}
    fprintf(stderr,"PLAYER_SCORE_CHAIN expiry_frames=%u bonus=%u total=%d live=%d\n",expiry_frames,earned_bonus,
     p->metrics->statistics.total_score,p->metrics->live_score);
    stage="score-reset-retained";
    int32_t retained_live=p->metrics->live_score;float retained_scale=p->metrics->score_scale;
    for(unsigned lane=0;lane<4;lane++)delta[lane]=-applied[lane];
    error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;
    translated=0;memset(applied,0,sizeof applied);
    error=ssx3_player_frame_pose(p,services);if(error)goto done;
    memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
    error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
    error=ssx3_player_reset(p,services);if(error)goto done;
    if(p->metrics->live_score!=retained_live||!ssx3_native_float_equal(p->metrics->score_scale,retained_scale)||
       p->metrics->statistics.total_score!=retained_live||!ssx3_native_float_equal(p->metrics->trick.score,0.0f)||
       p->metrics->chain_count||p->metrics->chain_bonus){error=EIO;goto done;}
    fprintf(stderr,"PLAYER_SCORE_RESET retained_live=%d score_scale=%g\n",retained_live,retained_scale);
    }
   }
  }
  error=ssx3_player_physics_change_submode(p,services,13);if(error)goto done;
  error=ssx3_player_physics_change_mode(p,services,0);if(error)goto done;
  if(p->channels[SSX3_PLAYER_CHANNEL_9].target!=1.0f||p->camera_flag_609){fprintf(stderr,"BAM40 mode4 exit target=%g camera=%u\n",p->channels[SSX3_PLAYER_CHANNEL_9].target,p->camera_flag_609);error=EIO;goto done;}
  /*Undo this fixture's actual translation before the next reset. The full
   *24BA0 phase normally clears the per-frame displacement; that phase is
   *not being claimed by this bounded operation. */
  if(translated){for(unsigned i=0;i<4;i++)delta[i]=-applied[i];
   error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;translated=0;}

 }
 /*Two explicit component input speeds take the actual low/fast wall entry
  *branches over the loaded route. Rider progression is real; no completion
  *flag, query result or manager tick is supplied by the fixture. */
 stage="wall-loop";
 for(unsigned fast=0;fast<2;fast++){
  error=ssx3_player_reset(p,services);if(!error)error=ssx3_player_frame_pose(p,services);if(error)goto done;
  error=ssx3_player_physics_change_mode(p,services,0);if(!error)error=ssx3_player_physics_change_submode(p,services,0);if(error)goto done;
  float tangent[4];ssx3_player_curve_tangent(path->nodes[0].coefficients,0.5f,tangent);
  float magnitude=sqrtf(tangent[0]*tangent[0]+tangent[1]*tangent[1]+tangent[2]*tangent[2]);
  if(!isfinite(magnitude)||magnitude<=0){error=EIO;goto done;}
  for(unsigned i=0;i<3;i++){
   tangent[i]/=magnitude;delta[i]=(center[i]-tangent[i]*150.0f)-p->motion.position[i];
   p->velocity[i]=tangent[i]*(fast?3000.0f:500.0f);
  }
  delta[3]=p->velocity[3]=0.0f;
  error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;memcpy(applied,delta,sizeof applied);translated=1;
  memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
  error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
  error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
  const struct ssx3_replay_input_record held={0x2000u,0};
  error=ssx3_player_ground_frame(p,services,&held);if(error)goto done;
  struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
  if(p->physics.mode!=5||p->physics.submode!=11||p->reset.value_394!=1||
     p->physics.wall_submode.fast!=fast||!a||!a->lists||!a->lists[2].head||
     a->transform_parameter!=UINT32_C(0x3f800000)){
   fprintf(stderr,"BAM40 wall admission fast=%u mode=%d submode=%d state=%u\n",fast,p->physics.mode,p->physics.submode,p->reset.value_394);error=EIO;goto done;
  }
  int balance=0,departure=0,flight=0;unsigned ticks=0;
  while(p->physics.submode==11&&ticks++<360){
   error=ssx3_player_frame_pose(p,services);if(error)goto wall_failure;
   struct ssx3_replay_input_record input=held;
   if(p->reset.value_394==2){++balance;if(balance>8)input.first=0;else input.first|=15u<<14;}
   error=ssx3_player_wall_submode_frame(p,services,&input);if(error)goto wall_failure;
   if(p->physics.submode==11&&p->physics.mode==5){
    if(p->reset.value_394>=3)++departure;
    error=ssx3_player_wall_frame(p,services);if(error)goto wall_failure;
    if(p->contact_physics->state==1||p->contact_physics->state==3)++flight;
   }
   if(!error)continue;
   wall_failure:fprintf(stderr,"BAM40 wall frame error=%d fast=%u tick=%u state=%u mode=%d submode=%d selection=%x\n",error,fast,ticks,p->reset.value_394,p->physics.mode,p->physics.submode,a->current[2]);goto done;
  }
  /*The fast entry can finish before the wall body's duration expires. Its
   *real mode1 handoff therefore need not enter15010's flight sampler. */
  if(p->physics.submode==11||!departure||(!fast&&(!flight||!balance))){
   fprintf(stderr,"BAM40 wall progress fast=%u ticks=%u balance=%d departure=%d flight=%d mode=%d submode=%d\n",fast,ticks,balance,departure,flight,p->physics.mode,p->physics.submode);error=EIO;goto done;
  }
  stage="air-frame";
 if(p->physics.submode==4){
   const struct ssx3_replay_input_record air={0x00ff0000u,0};
   unsigned input_ticks=0;
   while(p->physics.submode==4&&input_ticks++<360){
    error=ssx3_player_air_input_frame(p,services,&air);if(error)goto done;
    ssx3_player_channels_update(p->channels);
    error=ssx3_player_frame_pose(p,services);if(error)goto done;
   }
   if(p->physics.submode==4){error=EIO;goto done;}
  }
  /*The component drove real motion; undo only its explicit initial move.
   *Reset below consumes the actual changed Player/Rider/Physics owners. */
  for(unsigned i=0;i<4;i++)delta[i]=-applied[i];
  error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;translated=0;
 }
 stage="recovery-frame";
 /* Exercise the real contact-recovery state owner after an ordinary reset. */
 error=ssx3_player_reset(p,services);if(!error)error=ssx3_player_frame_pose(p,services);if(error)goto done;
 error=ssx3_player_physics_change_mode(p,services,0);if(!error)error=ssx3_player_physics_change_submode(p,services,10);if(error)goto done;
 unsigned recovery_ticks=0;
 while(p->physics.contact_recovery_phase!=3&&recovery_ticks++<360){
  error=ssx3_player_contact_recovery_frame(p,services);if(error)goto done;
  ssx3_player_channels_update(p->channels);
  error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 if(p->physics.contact_recovery_phase!=3){error=EIO;goto done;}
 uint32_t update7_selected=0;
 if(score_scope){
 stage="jump-update7-authored";
 /* A real jump packet changes the actual orientation channels and selects
  * a category-12 clip; no channel clock or completion bit is supplied. */
 error=ssx3_player_reset(p,services);if(!error)error=ssx3_player_frame_pose(p,services);
 if(!error)error=ssx3_player_physics_change_mode(p,services,0);
 if(!error)error=ssx3_player_physics_change_submode(p,services,2);if(error)goto done;
 memset(applied,0,sizeof applied);translated=0;
 const float jump_away[4]={4096.0f,0.0f,0.0f,0.0f};
 error=ssx3_player_motion_displace(&p->motion,jump_away);if(error)goto done;
 for(unsigned i=0;i<4;i++)applied[i]+=jump_away[i];translated=1;
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
 const struct ssx3_replay_input_record jump_held={(31u<<15)|(31u<<21)|0x2000u,0};
 unsigned jump_frames=0;int sampled7=0;
 while(p->physics.submode==2&&jump_frames++<180){
  error=ssx3_player_jump_frame(p,services,&jump_held);if(error)goto done;
  ssx3_player_channels_update(p->channels);error=ssx3_player_frame_pose(p,services);if(error)goto done;
  struct ssx3_menu_animation_owner *owner=p->load_prefix.animation.animation;
  uint32_t selected=owner->current[2];
  if(selected<SSX3_ANIMATION_SELECTION_COUNT&&services->animations->metadata[selected].update_kind==7){
   struct ssx3_menu_animation_node *node=owner->lists[2].head;
   while(node&&node->identifier!=selected)node=node->next;
   if(!node){error=EIO;goto done;}
   float first=p->channels[SSX3_PLAYER_ANIMATION_314].current,second=p->channels[SSX3_PLAYER_ANIMATION_320].current;
   first=fabsf(first);second=fabsf(second);float magnitude=first>second?first:second;
   if(!ssx3_native_float_equal(node->channel[0].time,ssx3_native_original_mul_f32(node->channel[0].end_time,magnitude))){error=EIO;goto done;}
   update7_selected=selected;sampled7=1;break;
  }
 }
 if(!sampled7){error=EIO;goto done;}
 fprintf(stderr,"PLAYER_RIDER_UPDATE7 frames=%u sampled=1\n",jump_frames);
 const float jump_back[4]={-4096.0f,0.0f,0.0f,0.0f};
 error=ssx3_player_motion_displace(&p->motion,jump_back);if(error)goto done;
 for(unsigned i=0;i<4;i++)applied[i]+=jump_back[i];translated=0;memset(applied,0,sizeof applied);
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
 }
 stage="air-rotation-entry";
 /* Exercise 3D650 through the real rotation entry, authored clips and
  * Rider evaluation. Packets are explicit component inputs; neither Rider
  * events nor rotation phase/state are supplied by the fixture. */
 error=ssx3_player_reset(p,services);if(!error)error=ssx3_player_frame_pose(p,services);
 if(!error)error=ssx3_player_physics_change_mode(p,services,0);
 if(!error)error=ssx3_player_physics_change_submode(p,services,5);if(error)goto done;
 const struct ssx3_replay_input_record spin_packet={0x1fff0000u,0};
 const struct ssx3_replay_input_record spin_release={0x00ff0000u,0};
 unsigned spin_frames=0;int spin_started=0,spin_motion=0;
 while(p->physics.submode==5&&spin_frames++<60){
  error=ssx3_player_rotation_frame(p,services,&spin_packet);if(error)goto done;
  if(p->physics.rotation_pose.state!=3)spin_started=1;
  if(!ssx3_native_float_equal(p->physics.rotation_pose.angle_history[1],0.0f)||
     !ssx3_native_float_equal(p->physics.rotation_pose.angle_history[0],0.0f))spin_motion=1;
  ssx3_player_channels_update(p->channels);
  error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 if(p->physics.submode!=5||!spin_started||!spin_motion){
  fprintf(stderr,"BAM40 air spin submode=%d state=%d started=%d motion=%d frames=%u\n",
   p->physics.submode,p->physics.rotation_pose.state,spin_started,spin_motion,spin_frames);error=EIO;goto done;
 }
 stage="air-rotation-release";
 for(unsigned i=0;i<90&&p->physics.submode==5;i++){
  error=ssx3_player_rotation_frame(p,services,&spin_release);if(error)goto done;
  ssx3_player_channels_update(p->channels);
  error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 if(p->physics.submode!=5){error=EIO;goto done;}
 if(score_scope)for(unsigned list=0;list<6;list++)for(struct ssx3_menu_animation_node *n=p->load_prefix.animation.animation->lists[list].head;n;n=n->next)
  if(n->identifier==update7_selected){error=EBUSY;goto done;}
 fprintf(stderr,"PLAYER_AIR_ROTATION frames=%u state=%d selection=%x\n",spin_frames,
  p->physics.rotation_pose.state,p->load_prefix.animation.animation->current[2]);
 stage="air-trick-authored";
 /* Group 0 chooses actual catalog row 27FD98 and its authored clips. Wait
  * for real Rider event bits to trigger score start, then release it through
  * the packet and allow the real exit clip/fade to retire. */
 const struct ssx3_replay_input_record authored_trick={0,0};
 if(!p->metrics){error=ENODATA;goto done;}
 uint32_t trick_count_before=p->metrics->trick.value_44, held_count_before=p->metrics->trick.value_48;
 const struct ssx3_character_threshold *trick_row=ssx3_character_threshold(services->characters,4);
 if(!trick_row||trick_row->first<=0||trick_row->second<=0){error=ENODATA;goto done;}
 float score_before=p->metrics->trick.score;
 unsigned trick_frames=0;int scored=0;
 while(p->physics.submode==5&&trick_frames++<360){
  score_before=p->metrics->trick.score;
  error=ssx3_player_rotation_frame(p,services,&authored_trick);if(error)goto done;
  if(p->physics.rotation_pose.trick_phase==2){scored=1;break;}
  ssx3_player_channels_update(p->channels);
  error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 if(!scored){fprintf(stderr,"BAM40 air trick phase=%d selection=%x frames=%u\n",
  p->physics.rotation_pose.trick_phase,p->load_prefix.animation.animation->current[2],trick_frames);error=EIO;goto done;}
 double hold=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(trick_row->second),0x1.111112p-6f);
 float expected_hold=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(hold,10000.0f));
 if(ssx3_native_original_compare_f32(p->metrics->trick.score,score_before)!=SSX3_NUM_GREATER||
    !ssx3_native_float_equal(p->metrics->trick.value_34,expected_hold)){error=EIO;goto done;}
 if(score_scope){
 stage="score-frame-hold";
 float prior_time=p->metrics->trick.value_38,prior_score=p->metrics->trick.score;
 float frame_step=ssx3_native_original_mul_f32(p->reset.value_36c,0x1.111112p-6f);
 error=ssx3_player_metrics_frame(p);if(error)goto done;
 if(!ssx3_native_float_equal(p->metrics->trick.value_38,ssx3_native_original_add_f32(prior_time,frame_step))||
    ssx3_native_original_compare_f32(p->metrics->trick.score,prior_score)!=SSX3_NUM_GREATER||
    p->metrics->hud[7].value!=p->metrics->statistics.total_score||
    p->metrics->active_effects[0]||p->metrics->active_effects[1]||!p->metrics->effects_dirty){error=EIO;goto done;}
 fprintf(stderr,"PLAYER_SCORE_FRAME hold_rate=%g elapsed=%g live=%d total=%d hud7=%d\n",
  expected_hold,p->metrics->trick.value_38,p->metrics->live_score,p->metrics->statistics.total_score,p->metrics->hud[7].value);
 }
 /* Continue the same real group with its held packet. Authored event bits
  * advance phases 3 and 4; no completion or timer is supplied here. */
 stage="air-trick-held";
 const struct ssx3_replay_input_record held_trick={0x4000u,0};
 float held_score_before=p->metrics->trick.score;
 unsigned held_frames=0;int saw_phase3=0,saw_phase4=0,saw_milestone=0;
 while(p->physics.submode==5&&held_frames++<600){
  error=ssx3_player_rotation_frame(p,services,&held_trick);if(error)goto done;
  if(p->physics.rotation_pose.trick_phase==3)saw_phase3=1;
  if(p->physics.rotation_pose.trick_phase==4){
   saw_phase4=1;if(!score_scope)break;
   uint32_t previous_bonus=p->metrics->trick.bonus_score;
   error=ssx3_player_metrics_frame(p);if(error)goto done;
   if(p->metrics->trick.value_84){
    double award=ssx3_native_pc24_mul_pair_extended(4000.0f,p->metrics->score_scale);
    uint32_t expected=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_add_registers(award,0.5));
    if(p->metrics->hud[32].kind!=32||(uint32_t)p->metrics->hud[32].value!=expected||
       p->metrics->trick.bonus_score!=previous_bonus+expected){error=EIO;goto done;}
    saw_milestone=1;break;
   }
  }
  ssx3_player_channels_update(p->channels);
  error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 if(!saw_phase3||!saw_phase4||(score_scope&&!saw_milestone)||ssx3_native_original_compare_f32(p->metrics->trick.score,held_score_before)!=SSX3_NUM_GREATER){fprintf(stderr,"BAM40 held trick phase=%d selection=%x frames=%u seen3=%d milestone=%d\n",
  p->physics.rotation_pose.trick_phase,p->load_prefix.animation.animation->current[2],held_frames,saw_phase3,saw_milestone);error=EIO;goto done;}
 if(score_scope)fprintf(stderr,"PLAYER_AIR_TRICK_HELD frames=%u phase3=%d phase4=%d milestone=1 bonus=%u\n",held_frames,saw_phase3,saw_phase4,p->metrics->trick.bonus_score);
 else fprintf(stderr,"PLAYER_AIR_TRICK_HELD frames=%u phase3=%d phase4=%d\n",held_frames,saw_phase3,saw_phase4);
 unsigned retire_frames=0;
 while(p->physics.submode==5&&p->physics.rotation_pose.trick_phase!=0&&retire_frames++<360){
  error=ssx3_player_rotation_frame(p,services,&spin_release);if(error)goto done;
  ssx3_player_channels_update(p->channels);
  error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 if(p->physics.submode!=5||p->physics.rotation_pose.trick_phase!=0||
    p->metrics->trick.value_44!=trick_count_before||p->metrics->trick.value_48!=held_count_before+1u){
  fprintf(stderr,"BAM40 air trick retirement submode=%d phase=%d frames=%u\n",
   p->physics.submode,p->physics.rotation_pose.trick_phase,retire_frames);error=EIO;goto done;
 }
 fprintf(stderr,"PLAYER_AIR_TRICK start_frames=%u retire_frames=%u\n",trick_frames,retire_frames);
 /* Preserve the original base-trick action-change exit as a separate
  * natural cycle: this increments the base score's own end counter. */
 stage="air-trick-base-release";
 uint32_t base_end_before=p->metrics->trick.value_44;unsigned base_frames=0;int base2=0;
 while(p->physics.submode==5&&base_frames++<360){
  error=ssx3_player_rotation_frame(p,services,&authored_trick);if(error)goto done;
  if(p->physics.rotation_pose.trick_phase==2){base2=1;break;}
  ssx3_player_channels_update(p->channels);error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 base_frames=0;
 while(base2&&p->physics.submode==5&&p->physics.rotation_pose.trick_phase!=0&&base_frames++<360){
  error=ssx3_player_rotation_frame(p,services,&spin_release);if(error)goto done;
  ssx3_player_channels_update(p->channels);error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 if(!base2||p->physics.rotation_pose.trick_phase!=0||p->metrics->trick.value_44!=base_end_before+1u){error=EIO;goto done;}
 fprintf(stderr,"PLAYER_AIR_BASE_RELEASE frames=%u end_count=1\n",base_frames);
 /* Group 5 has no overlay; release its held start during phase 3 and
  * let the installed clip's own event complete the early-release path. */
 stage="air-trick-no-overlay-release";
 const struct ssx3_game_trick_group *plain_row=ssx3_game_services_trick_group(5);
 if(!plain_row||plain_row->field[1]!=0x1b6u||plain_row->field[4]!=0x1b6u){error=ENODATA;goto done;}
 const struct ssx3_replay_input_record plain_start={5u<<16,0},plain_held={(5u<<16)|0x4000u,0};
 uint32_t plain_end_before=p->metrics->trick.value_48;
 unsigned plain_frames=0;int plain2=0,plain3=0,plain5=0;
 while(p->physics.submode==5&&plain_frames++<360){
  error=ssx3_player_rotation_frame(p,services,&plain_start);if(error)goto done;
  if(p->physics.rotation_pose.trick_phase==2){plain2=1;break;}
  ssx3_player_channels_update(p->channels);error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 plain_frames=0;
 while(plain2&&p->physics.submode==5&&plain_frames++<360){
  error=ssx3_player_rotation_frame(p,services,&plain_held);if(error)goto done;
  if(p->physics.rotation_pose.trick_phase==3){plain3=1;break;}
  ssx3_player_channels_update(p->channels);error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 plain_frames=0;
 while(plain3&&p->physics.submode==5&&plain_frames++<360){
  error=ssx3_player_rotation_frame(p,services,&spin_release);if(error)goto done;
  if(p->physics.rotation_pose.trick_phase==5)plain5=1;
  if(p->physics.rotation_pose.trick_phase==0&&p->metrics->trick.value_48==plain_end_before+1u)break;
  ssx3_player_channels_update(p->channels);error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 if(!plain2||!plain3||p->physics.rotation_pose.trick_phase!=0||p->metrics->trick.value_48!=plain_end_before+1u){
  fprintf(stderr,"BAM40 no-overlay early release reached=%d/%d/%d phase=%d selection=%x frames=%u\n",
   plain2,plain3,plain5,p->physics.rotation_pose.trick_phase,p->load_prefix.animation.animation->current[2],plain_frames);error=EIO;goto done;
 }
 fprintf(stderr,"PLAYER_AIR_TRICK_EARLY_RELEASE group=5 no_overlay=1 phase5_seen=%d frames=%u\n",plain5,plain_frames);
 stage="air-special-charge";
 if(score_scope){
  /* Finish the score grown by actual 34850 and authored Rider calls. */
  if(ssx3_native_original_compare_f32(p->metrics->trick.score,0.0f)!=SSX3_NUM_GREATER){error=EIO;goto done;}
 }else{
  /* Original build-86 explicit score input for the baseline branch. */
  ssx3_rider_metrics_clear_trick(p->metrics);
  p->metrics->trick.score=1.0f;p->metrics->trick.multiplier=1.0f;
 }
 float air_charge=0.0f;error=ssx3_player_finish_jump_score(p,0,0,&air_charge);if(error)goto done;
 if(!(air_charge>0.0f)){error=EIO;goto done;}
 error=ssx3_player_apply_score_gain(p,air_charge,1);if(error)goto done;
 if(!(p->effect_intensity_35c>0.0f)||(p->effect_value_ad4&1u)==0){error=EIO;goto done;}
 if(score_scope){fprintf(stderr,"PLAYER_SCORE_EARNED_CHARGE gain=%g charge=%g\n",air_charge,p->effect_intensity_35c);goto done;}
 stage="air-special-restart";
 const struct ssx3_replay_input_record special_start={0,0},special_held={0x4000u,0},special_next={(1u<<16)|0x4000u,0};
 unsigned special_frames=0;int special2=0,special3=0,special20=0,special5=0,special_restart=0;
 while(p->physics.submode==5&&special_frames++<360){
  error=ssx3_player_rotation_frame(p,services,&special_start);if(error)goto done;
  if(p->physics.rotation_pose.trick_phase==2){special2=1;break;}
  ssx3_player_channels_update(p->channels);error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 special_frames=0;
 while(special2&&p->physics.submode==5&&special_frames++<360){
  error=ssx3_player_rotation_frame(p,services,&special_held);if(error)goto done;
  struct ssx3_menu_animation_owner *owner=p->load_prefix.animation.animation;uint32_t kind=0;
  if(!ssx3_animation_process_category(services->animations,owner,2,&kind)){error=ENODATA;goto done;}
  if(kind==0x14u)special20=1;
  if(p->physics.rotation_pose.trick_phase==3&&special20){special3=1;break;}
  ssx3_player_channels_update(p->channels);error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 special_frames=0;
 while(special3&&p->physics.submode==5&&special_frames++<360){
  error=ssx3_player_rotation_frame(p,services,&special_next);if(error)goto done;
  if(p->physics.rotation_pose.trick_phase==5)special5=1;
  if(p->physics.rotation_pose.trick_phase==3&&p->physics.rotation_pose.selection==1){special_restart=1;break;}
  ssx3_player_channels_update(p->channels);error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 if(!special2||!special3||!special20||!special_restart){
  fprintf(stderr,"BAM40 special trick reached=%d/%d/%d phase5=%d restart=%d phase=%d selection=%d frames=%u\n",
   special2,special3,special20,special5,special_restart,p->physics.rotation_pose.trick_phase,p->physics.rotation_pose.selection,special_frames);error=EIO;goto done;
 }
 uint32_t special_end_before=p->metrics->trick.value_44+p->metrics->trick.value_48+p->metrics->trick.value_4c;
 special_frames=0;int special4=0;
 while(p->physics.submode==5&&special_frames++<360){
  error=ssx3_player_rotation_frame(p,services,&special_next);if(error)goto done;
  if(p->physics.rotation_pose.trick_phase==4){special4=1;break;}
  ssx3_player_channels_update(p->channels);error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 if(!special4){error=EIO;goto done;}
 special_frames=0;
 while(p->physics.submode==5&&p->physics.rotation_pose.trick_phase!=0&&special_frames++<360){
  error=ssx3_player_rotation_frame(p,services,&spin_release);if(error)goto done;
  ssx3_player_channels_update(p->channels);error=ssx3_player_frame_pose(p,services);if(error)goto done;
 }
 uint32_t special_end_after=p->metrics->trick.value_44+p->metrics->trick.value_48+p->metrics->trick.value_4c;
 if(p->physics.rotation_pose.trick_phase!=0||special_end_after!=special_end_before+1u){error=EIO;goto done;}
 fprintf(stderr,"PLAYER_AIR_SPECIAL category20=1 phase5_seen=%d restart=1 phase4=1 end_count=1 retire_frames=%u\n",special5,special_frames);
 stage="air-offset-authored";
 const struct ssx3_replay_input_record offset_packet={0x00ff0000u,0x0001f000u};
 unsigned offset_frames=0;int offset_seen=0;
 while(p->physics.submode==5&&offset_frames++<180){
  error=ssx3_player_rotation_frame(p,services,&offset_packet);
  if(error){fprintf(stderr,"BAM40 air offset packet error=%d frame=%u phase=%d trick=%d selection=%x resolved=%x offsets=%g/%g\n",
   error,offset_frames,p->physics.rotation_pose.state,p->physics.rotation_pose.trick_phase,
   p->load_prefix.animation.animation->current[2],p->load_prefix.animation.selected,p->physics.rotation_pose.angle_offset[0],
   p->physics.rotation_pose.angle_offset[1]);goto done;}
  ssx3_player_channels_update(p->channels);
  error=ssx3_player_frame_pose(p,services);
  if(error){fprintf(stderr,"BAM40 air offset pose error=%d frame=%u selection=%x\n",error,offset_frames,
   p->load_prefix.animation.animation->current[2]);goto done;}
  struct ssx3_menu_animation_owner *owner=p->load_prefix.animation.animation;
  uint32_t selection=owner->current[2];
  if(selection>=0x129u&&selection<=0x130u&&owner->lists[2].head&&
     owner->lists[2].head->channel[1].enabled){offset_seen=1;break;}
 }
 if(!offset_seen){fprintf(stderr,"BAM40 air offset state=%d selection=%x frames=%u\n",
  p->physics.rotation_pose.state,p->load_prefix.animation.animation->current[2],offset_frames);error=EIO;goto done;}
 fprintf(stderr,"PLAYER_AIR_OFFSET frames=%u selection=%x\n",offset_frames,p->load_prefix.animation.animation->current[2]);
 stage="air-direction-auxiliary";
 const struct ssx3_replay_input_record direction_right={0x00ff0000u,1u<<18};
 const struct ssx3_replay_input_record direction_left={0x00ff0000u,3u<<18};
 error=ssx3_player_rotation_frame(p,services,&direction_right);if(error)goto done;
 if(!p->animation_state_398){error=EIO;goto done;}
 error=ssx3_player_rotation_frame(p,services,&direction_left);if(error)goto done;
 if(!p->animation_state_398){error=EIO;goto done;}
 error=ssx3_player_reset(p,services);if(!error)error=ssx3_player_frame_pose(p,services);
 if(!error)error=ssx3_player_physics_change_mode(p,services,0);
 if(!error)error=ssx3_player_physics_change_submode(p,services,5);if(error)goto done;
 const struct ssx3_replay_input_record auxiliary_press={0x00ff8000u,0x000007c0u};
 const struct ssx3_replay_input_record auxiliary_release={0x00ff0000u,0x000007c0u};
 error=ssx3_player_rotation_frame(p,services,&auxiliary_press);if(error)goto done;
 if(p->physics.rotation_pose.phase!=2){error=EIO;goto done;}
 error=ssx3_player_rotation_frame(p,services,&auxiliary_release);if(error)goto done;
 if(p->physics.rotation_pose.phase!=1){error=EIO;goto done;}
 stage="air-stance-and-recovery";
 error=ssx3_player_reset(p,services);if(!error)error=ssx3_player_frame_pose(p,services);
 if(!error)error=ssx3_player_physics_change_mode(p,services,0);
 if(!error)error=ssx3_player_physics_change_submode(p,services,5);if(error)goto done;
 uint8_t stance_before=p->current_stance;
 /* Explicit reverse travel is the component input to the genuine 2E4B0
  * stance producer reached by 3D650. */
 for(unsigned i=0;i<4;i++)p->velocity[i]=-150.0f*p->surface_tangent[i];
 error=ssx3_player_rotation_frame(p,services,&spin_release);if(error)goto done;
 if(p->current_stance==stance_before||p->load_prefix.animation.animation->current[2]!=0x120u){error=EIO;goto done;}
 const struct ssx3_replay_input_record recover_air={0x00ff1000u,0};
 error=ssx3_player_rotation_frame(p,services,&recover_air);if(error)goto done;
 if(p->physics.mode!=3||p->physics.submode!=9){error=EIO;goto done;}
 fprintf(stderr,"PLAYER_AIR_INPUT direction=both auxiliary=2_to_1 reverse_stance=1 packet_recovery=1\n");
 error=ssx3_player_reset(p,services);if(error)goto done;
 stage="static-object-response";
 /* Place the real rider on an authored triangle of BAM40 object 0. This
  * triangle, its part matrix and material are all borrowed from the live
  * resource owners; the collision result is produced by 2C1C0 itself. */
 struct ssx3_grid_object *object=w->categories[40]->slots[3][0].object;
 if(!object||!object->material||!object->material->parts||!object->model||object->actor||
    object->model->model.part_count!=1||!object->model->model.groups||!object->model->model.parts||!object->model->model.groups[0]||
    !object->material->definition){error=ENODATA;goto done;}
 const struct ssx3_grid_record12_output *mesh=ssx3_grid_record12_output(object->material->definition);
 if(!mesh||mesh->subtype!=1||!mesh->count||!mesh->value.entries[0].count){error=ENODATA;goto done;}
 const struct ssx3_grid_collision_mesh *triangles=&mesh->value.entries[0].mesh;
 const struct ssx3_grid_collision_triangle *tri=&triangles->triangles[0];
 if(tri->vertex[0]>=triangles->vertex_count||tri->vertex[1]>=triangles->vertex_count||
    tri->vertex[2]>=triangles->vertex_count){error=ERANGE;goto done;}
 float local[4],matrix[16],part[16],target[4];
 for(unsigned lane=0;lane<3;lane++)local[lane]=
  (triangles->vertices[tri->vertex[0]][lane]+triangles->vertices[tri->vertex[1]][lane]+
   triangles->vertices[tri->vertex[2]][lane])*(object->draw.scale/3.0f);
 local[3]=1.0f;memcpy(part,object->model->model.parts[0].transform,sizeof part);
 for(unsigned lane=0;lane<3;lane++)part[12+lane]*=object->draw.scale;
 memcpy(matrix,object->draw.lighting_subject.transform,sizeof matrix);ssx3_native_matrix_multiply(matrix,part);
 ssx3_native_project_vector(target,local,matrix);
 error=ssx3_player_reset(p,services);if(!error)error=ssx3_player_frame_pose(p,services);
 if(!error)error=ssx3_player_physics_change_mode(p,services,0);
 if(!error)error=ssx3_player_physics_change_submode(p,services,0);if(error)goto done;
 if(!p->motion.rider||!p->motion.rider->configured){error=ENODATA;goto done;}
 for(unsigned lane=0;lane<3;lane++)applied[lane]=target[lane]-p->motion.rider->root.center[lane];
 applied[3]=0.0f;error=ssx3_player_motion_displace(&p->motion,applied);if(error)goto done;translated=1;
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
 /* Qualify a real fast object impact and the authored 40830 wrap before
  * the separate publication-loan retirement case below. The direction comes
  * from 28FE0's actual loaded BAM40 contact; the component speed is explicit. */
 stage="bailout-authored-contact";
 struct ssx3_player_world_query bailout_query;struct ssx3_world_contact bailout_contact;
 float bailout_distance;int bailout_found=0;
 error=ssx3_player_nearby_collect_impacts(&p->nearby,p->motion.rider,services->world,
  services->module->process->player.impact_zero_direction,&bailout_query);
 if(!error)error=ssx3_player_nearby_select_impact(p,&bailout_query,&bailout_contact,&bailout_distance,&bailout_found);
 if(error)goto done;if(!bailout_found||!bailout_contact.object){error=EIO;goto done;}
 float projected[3],projection=0.0f,norm=0.0f;
 for(unsigned i=0;i<3;i++)projection+=bailout_contact.normal[i]*p->surface_normal[i];
 for(unsigned i=0;i<3;i++){projected[i]=bailout_contact.normal[i]-projection*p->surface_normal[i];norm+=projected[i]*projected[i];}
 if(!(norm>0.0f)||!isfinite(norm)){error=EIO;goto done;}norm=sqrtf(norm);
 for(unsigned i=0;i<3;i++)p->velocity[i]=-projected[i]/norm*5000.0f;p->velocity[3]=0.0f;
 error=ssx3_player_collision_frame(p,scene,services,NULL);if(error)goto done;
 struct ssx3_menu_animation_owner *bailout_animation=p->load_prefix.animation.animation;
 if(p->physics.mode!=2||p->physics.submode!=8||!bailout_animation||!bailout_animation->lists||!bailout_animation->lists[2].head){
  fprintf(stderr,"BAM40 bailout entry mode=%d submode=%d selection=%x\n",p->physics.mode,p->physics.submode,
   bailout_animation?bailout_animation->current[2]:0);error=EIO;goto done;}
 struct ssx3_menu_animation_node *bailout_node=bailout_animation->lists[2].head;
 uint32_t bailout_initial_selection=bailout_node->identifier;
 for(struct ssx3_menu_animation_modifier *m=bailout_node->modifiers;m;m=m->next)
  if(m->key==63u){fprintf(stderr,"BAM40 bailout clip has authored/filter 63\n");error=ENOTSUP;goto done;}
 stage="bailout-authored-progression";
 const struct ssx3_replay_input_record neutral_bailout={0,0};
 unsigned bailout_ticks=0;int wrapped=0;
 while(p->physics.submode==8&&p->physics.bailout.phase==0&&bailout_ticks++<600){
  error=ssx3_player_frame_pose(p,services);if(error)goto done;
  struct ssx3_menu_animation_node *head=bailout_animation->lists[2].head;
  if(!head){error=EIO;goto done;}
  if(head->events_wrapped)wrapped=1;
  error=ssx3_player_bailout_frame(p,services,&neutral_bailout);if(error)goto done;
 }
 if(!wrapped||p->physics.submode!=8||p->physics.bailout.phase==0){
  fprintf(stderr,"BAM40 bailout phase=%d submode=%d wrapped=%d frames=%u\n",p->physics.bailout.phase,p->physics.submode,wrapped,bailout_ticks);error=EIO;goto done;}
 fprintf(stderr,"PLAYER_BAILOUT_AUTHORED phase=%d frames=%u wrapped=%d\n",p->physics.bailout.phase,bailout_ticks,wrapped);
 stage="bailout-path-ground-response";
 /* Move the live hips to the midpoint of the already loaded BAM40 path.
  * Mode 2's actual 2AB50 path declines, so 2B780 itself constructs the
  * response and 29EF0 publishes the real Board impact. */
 int32_t hips_index=p->load_prefix.binding.hips;
 if(hips_index<0||(size_t)hips_index>=scene->pose_count){error=ENODATA;goto done;}
 for(unsigned i=0;i<3;i++)delta[i]=center[i]-scene->bone_transforms[hips_index][i];delta[3]=0.0f;
 error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;
 for(unsigned i=0;i<4;i++)applied[i]+=delta[i];
 stage="bailout-path-ground-pose";
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
 stage="bailout-path-ground-nearby";
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
 struct ssx3_player_ground_contact hips_contact;int hips_hit=0;
 stage="bailout-path-ground-query";
 error=ssx3_player_nearby_nearest_ground(&p->nearby,services->render_world,
  scene->bone_transforms[hips_index],300.0f,1,&hips_contact,&hips_hit);if(error)goto done;
 if(!hips_hit||hips_contact.path!=path){
  fprintf(stderr,"BAM40 hips path found=%d expected=%p selected=%p hips=%g/%g/%g target=%g/%g/%g\n",
   hips_hit,(void *)path,hips_hit?(void *)hips_contact.path:NULL,
   scene->bone_transforms[hips_index][0],scene->bone_transforms[hips_index][1],scene->bone_transforms[hips_index][2],
   center[0],center[1],center[2]);error=EIO;goto done;}
 float path_velocity_before[4];memcpy(path_velocity_before,p->velocity,sizeof path_velocity_before);
 stage="bailout-path-ground-caller";
 error=ssx3_player_collision_ground_prefix(p,scene,services);if(error)goto done;
 if(!p->physics.bailout.flag_54||!memcmp(path_velocity_before,p->velocity,sizeof path_velocity_before)){
  fprintf(stderr,"BAM40 path response flag=%u velocity_changed=%d\n",p->physics.bailout.flag_54,
   memcmp(path_velocity_before,p->velocity,sizeof path_velocity_before)!=0);error=EIO;goto done;
 }
 fprintf(stderr,"PLAYER_PATH_GROUND_RESPONSE authored_path=1 velocity_changed=1 impact=1\n");
 /* Revisit the same authored object in the genuine Board phase: the second
  * 2C1C0 response must publish its real post-response velocity through
  * 2ACE0/29EF0, and 40BC0 consumes that actual impact once. */
 stage="bailout-mode2-impact";
 if(p->physics.mode!=2||p->physics.bailout.phase!=2||p->physics.board.state!=0){error=EIO;goto done;}
 for(unsigned i=0;i<3;i++)delta[i]=target[i]-p->motion.rider->root.center[i];delta[3]=0.0f;
 error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;
 for(unsigned i=0;i<4;i++)applied[i]+=delta[i];
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
 for(unsigned i=0;i<3;i++)p->velocity[i]=-projected[i]/norm*5000.0f;p->velocity[3]=0.0f;
 error=ssx3_player_collision_frame(p,scene,services,NULL);if(error)goto done;
 if(!p->physics.bailout.flag_54||memcmp(p->physics.bailout.impact_velocity_60,p->velocity,sizeof p->velocity)){
  fprintf(stderr,"BAM40 bailout impact publication flag=%u\n",p->physics.bailout.flag_54);error=EIO;goto done;}
 error=ssx3_player_bailout_frame(p,services,&neutral_bailout);if(error)goto done;
 if(p->physics.bailout.flag_54){error=EIO;goto done;}
 /* Hold the genuine packet input until the real charged 40BC0 branch
  * reaches its authored loop wrap, score transition and both loop stops. */
 stage="bailout-charged-recovery";
 /* 40BC0 chooses phase 3 only when the live Player has neither a pose
  * override nor material 0x12. Verify the actual authored collision result
  * and the original 0x148..0x151 bailout selection before asserting it. */
 if(p->pose_override||p->surface_material_index==0x12||
    bailout_initial_selection<0x148u||bailout_initial_selection>0x151u){
  fprintf(stderr,"BAM40 bailout recovery precondition pose=%u surface=%d initial_selection=%x\n",
   p->pose_override,p->surface_material_index,bailout_initial_selection);error=EIO;goto done;
 }
 const struct ssx3_replay_input_record charge_bailout={0x2000u,0};
 unsigned charge_frames=0;
 while(p->physics.submode==8&&p->physics.bailout.phase==2&&charge_frames++<600){
  error=ssx3_player_frame_pose(p,services);if(error)goto done;
  error=ssx3_player_bailout_frame(p,services,&charge_bailout);if(error)goto done;
 }
 enum ssx3_numeric_order charged=ssx3_native_original_compare_f32(p->physics.bailout.value_70,1.0f);
 if(p->physics.submode!=8||p->physics.bailout.phase!=3||
    (charged!=SSX3_NUM_EQUAL&&charged!=SSX3_NUM_GREATER)||
    p->loop_sound[0]!=-1||p->loop_sound[1]!=-1){
  fprintf(stderr,"BAM40 bailout charged phase=%d submode=%d rate=%g loops=%d/%d frames=%u\n",
   p->physics.bailout.phase,p->physics.submode,p->physics.bailout.value_70,
   p->loop_sound[0],p->loop_sound[1],charge_frames);error=EIO;goto done;
 }
 stage="bailout-recovery-exit";
 unsigned exit_frames=0;
 while(p->physics.submode==8&&p->physics.bailout.phase==3&&exit_frames++<600){
  error=ssx3_player_frame_pose(p,services);if(error)goto done;
  error=ssx3_player_bailout_frame(p,services,&neutral_bailout);if(error)goto done;
 }
 if(p->physics.submode!=0||p->physics.mode!=0||p->loop_sound[0]!=-1||p->loop_sound[1]!=-1){
  fprintf(stderr,"BAM40 bailout exit phase=%d mode=%d submode=%d frames=%u\n",
   p->physics.bailout.phase,p->physics.mode,p->physics.submode,exit_frames);error=EIO;goto done;
 }
 fprintf(stderr,"PLAYER_BAILOUT_RECOVERY charge_frames=%u exit_frames=%u loops_retired=1\n",charge_frames,exit_frames);
 stage="bailout-getup-entry";
 /* The actual category-0x16 bailout clip makes enter_bailout call 48770 on its
  * real Board owner. This independent component input is a low-speed
  * bailout using the retained authored contact above. */
 error=ssx3_player_reset(p,services);if(!error)error=ssx3_player_frame_pose(p,services);
 /* The component input begins in the real ground Physics owner; 48610
  * therefore derives Board.state zero from its actual previous mode. */
 if(!error)error=ssx3_player_physics_change_mode(p,services,0);if(error)goto done;
 for(unsigned i=0;i<4;i++)p->velocity[i]=0.0f;
 struct ssx3_player_bailout_contact getup_contact={.strength=1.0f};
 memcpy(getup_contact.point,bailout_contact.point,sizeof getup_contact.point);
 memcpy(getup_contact.normal,bailout_contact.normal,sizeof getup_contact.normal);
 error=ssx3_player_bailout(p,services,0x169u,0,0,&getup_contact);if(error)goto done;
 if(p->physics.mode!=2||p->physics.submode!=8||!p->pose_override){error=EIO;goto done;}
 stage="bailout-getup-progression";
 unsigned getup_frames=0;int saw_getup=0;
 while(p->physics.mode==2&&p->physics.submode==8&&getup_frames++<900){
  error=ssx3_player_frame_pose(p,services);if(error)goto done;
  if(p->physics.bailout.phase==4)saw_getup=1;
  error=ssx3_player_bailout_frame(p,services,&neutral_bailout);if(error)goto done;
 }
 if(!saw_getup||p->physics.mode!=3||p->physics.submode!=9||p->loop_sound[0]!=-1||p->loop_sound[1]!=-1){
  fprintf(stderr,"BAM40 getup phase=%d mode=%d submode=%d saw4=%d frames=%u loops=%d/%d\n",
   p->physics.bailout.phase,p->physics.mode,p->physics.submode,saw_getup,getup_frames,p->loop_sound[0],p->loop_sound[1]);error=EIO;goto done;
 }
 fprintf(stderr,"PLAYER_BAILOUT_GETUP selection=169 phase4=%d frames=%u mode=%d submode=%d\n",
  saw_getup,getup_frames,p->physics.mode,p->physics.submode);
 /* Return through actual Player reset, then restore the same authored
  * contact setup for the independent publication-loan retirement test. */
 for(unsigned i=0;i<4;i++)delta[i]=-applied[i];
 error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;translated=0;
 error=ssx3_player_reset(p,services);if(!error)error=ssx3_player_frame_pose(p,services);
 if(!error)error=ssx3_player_physics_change_mode(p,services,0);
 if(!error)error=ssx3_player_physics_change_submode(p,services,0);if(error)goto done;
 for(unsigned i=0;i<3;i++)applied[i]=target[i]-p->motion.rider->root.center[i];applied[3]=0.0f;
 error=ssx3_player_motion_displace(&p->motion,applied);if(error)goto done;translated=1;
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
 stage="mode1-object-response";
 /* Repeat the actual BAM40 impact through the live mode 1 owner. This uses
  * the same authored normal and explicit component speed as the accepted
  * mode 2 case; all response, bailout phase and Rider events are produced
  * by their ordinary owners. */
 error=ssx3_player_physics_change_mode(p,services,1);if(error)goto done;
 for(unsigned i=0;i<3;i++)p->velocity[i]=-projected[i]/norm*5000.0f;p->velocity[3]=0.0f;
 stage="mode1-object-caller";
 error=ssx3_player_collision_frame(p,scene,services,NULL);if(error)goto done;
 uint32_t airborne_selection=p->load_prefix.animation.animation->current[2];
 if(p->physics.mode!=2||p->physics.submode!=8||airborne_selection<0x152u||airborne_selection>0x169u){
  fprintf(stderr,"BAM40 mode1 impact mode=%d submode=%d selection=%x\n",p->physics.mode,p->physics.submode,airborne_selection);error=EIO;goto done;
 }
 stage="mode1-bailout-progression";
 unsigned airborne_frames=0;int reached_ground_phase=0,reached_air_phase=0,reached_getup=0;
 const struct ssx3_replay_input_record airborne_charge={0x2000u,0};
 while(p->physics.mode==2&&p->physics.submode==8&&airborne_frames++<600){
  stage="mode1-bailout-pose";
  error=ssx3_player_frame_pose(p,services);if(error)goto done;
  if(p->physics.bailout.phase==1)reached_ground_phase=1;
  if(p->physics.bailout.phase==2)reached_air_phase=1;
  if(p->physics.bailout.phase==4)reached_getup=1;
  stage="mode1-bailout-packet";
  error=ssx3_player_bailout_frame(p,services,&airborne_charge);if(error)goto done;
 }
 if((p->physics.mode==2&&p->physics.submode==8)||!reached_ground_phase){
  fprintf(stderr,"BAM40 mode1 bailout phase=%d board=%d frames=%u\n",p->physics.bailout.phase,p->physics.board.state,airborne_frames);error=EIO;goto done;
 }
 if(p->loop_sound[0]!=-1||p->loop_sound[1]!=-1){error=EIO;goto done;}
 fprintf(stderr,"PLAYER_MODE1_IMPACT selection=%x ground=%d air=%d getup=%d frames=%u\n",
  airborne_selection,reached_ground_phase,reached_air_phase,reached_getup,airborne_frames);
 stage="mode1-landing-response";
 /* 3FEE0's real Board recovery supplies mode 1/submode 5 and selection
  * 0x11F. Reuse the same authored object and select its live contact; no
  * category, normal, matrix or completion is installed by the fixture. */
 if(p->physics.mode!=1||p->physics.submode!=5){error=EIO;goto done;}
 for(unsigned i=0;i<3;i++)delta[i]=target[i]-p->motion.rider->root.center[i];delta[3]=0.0f;
 error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;
 for(unsigned i=0;i<4;i++)applied[i]+=delta[i];
 stage="mode1-landing-pose";
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
 stage="mode1-landing-nearby";
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
 struct ssx3_player_world_query land_query;struct ssx3_world_contact land_contact;
 float land_distance;int land_found=0;
 stage="mode1-landing-query";
 error=ssx3_player_nearby_collect_impacts(&p->nearby,p->motion.rider,services->world,
  services->module->process->player.impact_zero_direction,&land_query);
 if(!error)error=ssx3_player_nearby_select_impact(p,&land_query,&land_contact,&land_distance,&land_found);
 if(error)goto done;
 if(!land_found||!land_contact.object){error=ENODATA;goto done;}
 /* Explicit component setup: rotate the real Player about the cross product
  * of its current board axis and the actual authored contact normal. The
  * real 20DB0/1F050 operation and Rider pose rebuild publish the new basis. */
 float *board_axis=p->board_transform+8;
 float turn_axis[4]={board_axis[1]*land_contact.normal[2]-board_axis[2]*land_contact.normal[1],
  board_axis[2]*land_contact.normal[0]-board_axis[0]*land_contact.normal[2],
  board_axis[0]*land_contact.normal[1]-board_axis[1]*land_contact.normal[0],0.0f};
 float turn_length=sqrtf(turn_axis[0]*turn_axis[0]+turn_axis[1]*turn_axis[1]+turn_axis[2]*turn_axis[2]);
 float turn_dot=board_axis[0]*land_contact.normal[0]+board_axis[1]*land_contact.normal[1]+board_axis[2]*land_contact.normal[2];
 if(!(turn_length>0.001f)||!isfinite(turn_length)){error=ERANGE;goto done;}
 for(unsigned i=0;i<3;i++)turn_axis[i]/=turn_length;
 error=ssx3_player_turn_axis(p,services->render_world,turn_axis,atan2f(turn_length,turn_dot));if(error)goto done;
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 for(unsigned i=0;i<3;i++)delta[i]=target[i]-p->motion.rider->root.center[i];delta[3]=0.0f;
 error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;
 for(unsigned i=0;i<4;i++)applied[i]+=delta[i];
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
 error=ssx3_player_nearby_collect_impacts(&p->nearby,p->motion.rider,services->world,
  services->module->process->player.impact_zero_direction,&land_query);
 if(!error)error=ssx3_player_nearby_select_impact(p,&land_query,&land_contact,&land_distance,&land_found);
 if(error)goto done;
 if(!land_found||!land_contact.object){error=ENODATA;goto done;}
 uint32_t land_category=0;
 if(!ssx3_animation_process_category(services->animations,p->load_prefix.animation.animation,2,&land_category)){error=ENODATA;goto done;}
 float land_alignment=0.0f;for(unsigned i=0;i<4;i++)land_alignment+=p->board_transform[8+i]*land_contact.normal[i];
 if(land_category!=2u||!(land_alignment>0.3f)){
  fprintf(stderr,"BAM40 mode1 landing precondition found=%d category=%u alignment=%g\n",land_found,land_category,land_alignment);error=EIO;goto done;
 }
 for(unsigned i=0;i<4;i++)p->velocity[i]=-land_contact.normal[i]*5000.0f;
 /* 28FE0 uses the live velocity for tie ordering, so repeat its real
  * selection after preparing the explicit component input. */
 error=ssx3_player_nearby_select_impact(p,&land_query,&land_contact,&land_distance,&land_found);
 if(error)goto done;
 if(!land_found||!land_contact.object){error=ENODATA;goto done;}
 land_alignment=0.0f;for(unsigned i=0;i<4;i++)land_alignment+=p->board_transform[8+i]*land_contact.normal[i];
 if(!(land_alignment>0.3f)){fprintf(stderr,"BAM40 mode1 landing selected alignment=%g\n",land_alignment);error=EIO;goto done;}
 stage="mode1-landing-caller";
 error=ssx3_player_collision_frame(p,scene,services,NULL);if(error)goto done;
 if(p->physics.mode!=1||p->physics.submode!=5||p->load_prefix.animation.animation->current[2]!=0x10cu||
    !p->contact_physics||!p->contact_physics->configured){
  fprintf(stderr,"BAM40 mode1 landing mode=%d submode=%d selection=%x\n",p->physics.mode,p->physics.submode,
   p->load_prefix.animation.animation->current[2]);error=EIO;goto done;
 }
 fprintf(stderr,"PLAYER_MODE1_LANDING selection=10c trajectory=1 alignment=%g\n",land_alignment);
 /* Return through real reset before the independent static publication test. */
 for(unsigned i=0;i<4;i++)delta[i]=-applied[i];
 error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;translated=0;
 error=ssx3_player_reset(p,services);if(!error)error=ssx3_player_frame_pose(p,services);
 if(!error)error=ssx3_player_physics_change_mode(p,services,0);
 if(!error)error=ssx3_player_physics_change_submode(p,services,0);if(error)goto done;
 for(unsigned i=0;i<3;i++)applied[i]=target[i]-p->motion.rider->root.center[i];applied[3]=0.0f;
 error=ssx3_player_motion_displace(&p->motion,applied);if(error)goto done;translated=1;
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 memcpy(box.minimum,p->motion.pose_460,sizeof box.minimum);memcpy(box.maximum,p->motion.pose_470,sizeof box.maximum);
 error=ssx3_player_nearby_refresh(&p->nearby,&box);if(error)goto done;
 error=ssx3_player_nearby_begin(&p->nearby,services->module?services->module->dynamic_objects:NULL,&box,&(int){0});if(error)goto done;
 stage="static-object-response";
 float before_velocity[4];memcpy(before_velocity,p->velocity,sizeof before_velocity);
 error=ssx3_player_collision_frame(p,scene,services,NULL);if(error)goto done;
 stage="static-object-publication";
 struct ssx3_world_contact *published=&p->impact_publication.contact;
 struct ssx3_grid_object *selected=published->object;int authored_object=0;
 for(size_t i=0;i<w->categories[40]->count[3];i++)
  if(w->categories[40]->slots[3][i].object==selected)authored_object=1;
 if(!authored_object||!selected->material||!selected->material->parts||published->part<0||
    (size_t)published->part>=selected->material->part_count||
    ssx3_native_float_equal(selected->material->parts[published->part].factor,0.0f)||
    !(selected->material->parts[published->part].flags&1u)||
    !memcmp(before_velocity,p->velocity,sizeof before_velocity)){
  fprintf(stderr,"BAM40 static publication authored=%d object=%p part=%d velocity_changed=%d readers=%zu\n",
   authored_object,(void *)selected,published->part,memcmp(before_velocity,p->velocity,sizeof before_velocity)!=0,
   selected?selected->query_readers:0);error=EIO;goto done;}
 stage="static-object-rider";
 uint32_t selection=p->load_prefix.animation.animation->current[2];
 int reaction=p->physics.mode==0&&p->physics.submode==3&&selection>=0x37u&&selection<=0x3cu;
 int bailout=p->physics.mode==2&&p->physics.submode==8&&selection>=0x148u&&selection<=0x151u;
 if(!reaction&&!bailout){fprintf(stderr,"BAM40 static Rider mode=%d submode=%d selection=%x\n",p->physics.mode,p->physics.submode,selection);error=EIO;goto done;}
 /* Preserve the original busy-retirement check while the real publication
  * and ordinary query loans are live. Retirement can remove spatial nodes
  * before it reports busy, so run it after the positive path/object users. */
 stage="static-object-busy-retirement";
 if(!selected->query_readers){error=EIO;goto done;}
 if(ssx3_grid_world_retire_group(w,129)){group=0;error=EIO;goto done;}
 /* Retire ordinary nearby borrows first; the sole remaining object loan is
  * the actual 2C1C0 publication, tested through real group retirement. */
 stage="static-object-release-nearby";
 for(unsigned lane=0;lane<4;lane++)delta[lane]=-applied[lane];
 error=ssx3_player_motion_displace(&p->motion,delta);if(error)goto done;translated=0;
 error=ssx3_player_frame_pose(p,services);if(error)goto done;
 struct ssx3_scene_spatial_owner *nearby_scene=p->nearby.scene;
 ssx3_player_nearby_close(&p->nearby);
 error=ssx3_player_nearby_open(&p->nearby,nearby_scene);if(error)goto done;
 if(p->nearby.object_count!=-1||p->nearby.patch_count!=-1||p->nearby.other_count!=-1){error=EIO;goto done;}
 stage="static-object-retirement";
 if(selected->query_readers!=1){fprintf(stderr,"BAM40 static loan readers=%zu expected=1\n",selected->query_readers);error=EIO;goto done;}
 int retired=ssx3_grid_world_retire_group(w,129);
 if(retired||w->retiring_object!=selected){
  fprintf(stderr,"BAM40 static retirement returned=%d selected=%p retiring_object=%p retiring_path=%p\n",
   retired,(void *)selected,(void *)w->retiring_object,(void *)w->retiring_path);error=EIO;goto done;}
 fprintf(stderr,"PLAYER_STATIC_OBJECT_RESPONSE mode=%d submode=%d selection=%x factor=%g retained_loan=1\n",
  p->physics.mode,p->physics.submode,selection,selected->material->parts[published->part].factor);
 done:
 if(error)fprintf(stderr,"BAM40 stage=%s error=%d mode=%d submode=%d recovery=%d special=%d selection=%x\n",stage,error,p->physics.mode,p->physics.submode,p->physics.contact_recovery_phase,p->physics.special_trick.phase,p->load_prefix.animation.animation?p->load_prefix.animation.animation->current[2]:0);
 /* The next actual 24C78 Player phase retires any retained publication. */
 if(p->impact_publication.contact.object)ssx3_player_impact_clear(&p->impact_publication);
 if(translated){float undo[4];for(unsigned i=0;i<4;i++)undo[i]=-applied[i];int e=ssx3_player_motion_displace(&p->motion,undo);if(!error)error=e;}
 if(touched){int e=ssx3_player_reset(p,services);if(!error)error=e;}
 /* Reopen the same owned query after releasing its group-129 loans. */
 if(p->nearby.scene){struct ssx3_scene_spatial_owner *owner=p->nearby.scene;
  ssx3_player_nearby_close(&p->nearby);int e=ssx3_player_nearby_open(&p->nearby,owner);if(!error)error=e;
 }
 if(!ssx3_grid_world_load_close(w,&load)&&!error)error=EIO;
 if(group){if(ssx3_grid_world_retire_group(w,129))group=0;else if(!error)error=EBUSY;}
 if(opened&&!group){if(ssx3_grid_world_close_category(w,40))opened=0;else if(!error)error=EBUSY;}
 if(capacity&&!opened&&!group){int e=ssx3_grid_capacity_close_section(w->capacity,40);if(!error)error=e;}
 if(!error){if(p->impact_publication.contact.object)error=EIO;
  else error=ssx3_player_frame_pose(p,services);}
 if(p->nearby.scene){struct ssx3_scene_spatial_box old_box;
  memcpy(old_box.minimum,p->motion.pose_460,sizeof old_box.minimum);
  memcpy(old_box.maximum,p->motion.pose_470,sizeof old_box.maximum);
  int e=ssx3_player_nearby_refresh(&p->nearby,&old_box);if(!e)e=ssx3_player_nearby_complete(&p->nearby,services->module?services->module->dynamic_objects:NULL);if(!error)error=e;
 }
 if(!error){if(score_scope)puts("PLAYER_SCORE_COMPONENT_PASS actual_HUD_Player_Rider_Physics_World_scoring_and_retirement");
  else puts("PLAYER_BAM40_PROBE_PASS actual_Player_Rider_Physics_World_nearby_route_material_2B240_mode0_1_scoring_landing_mode4_submode7_exit_reuse");}
 return error;
}
