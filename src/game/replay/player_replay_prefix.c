#include "replay/player_replay_prefix.h"
#include "player/state/owner.h"
#include "player/state/lifecycle.h"
#include "scripts/player/player_script.h"
#include "replay/replay_frames.h"
#include <errno.h>
#include <string.h>

static void field(unsigned char *bytes,unsigned offset,void *value,size_t size,int restore)
{
 if(restore==2)memset(bytes+offset-0x90,1,size);
 else if(restore)memcpy(value,bytes+offset-0x90,size);
 else memcpy(bytes+offset-0x90,value,size);
}
#define FIELD(offset,value) field(bytes,offset,&(value),sizeof(value),restore)
#define VECTOR(offset,value) field(bytes,offset,value,sizeof(value),restore)
static void mapped(struct ssx3_player *p,struct ssx3_player_script *s,unsigned char *bytes,int restore)
{
 for(unsigned i=0;i<6;i++){
  struct ssx3_player_proximity *r=&p->proximity[i];unsigned o=0x90+i*0x20;
  FIELD(o,r->active);FIELD(o+1,r->other_human);FIELD(o+4,r->distance);FIELD(o+8,r->heading);
  FIELD(o+12,r->value_9c);FIELD(o+16,r->collision_tick);FIELD(o+20,r->value_a4);
  FIELD(o+24,r->contact);FIELD(o+28,r->reaction_tick);
 }
 FIELD(0x150,p->reset.value_150);FIELD(0x154,p->reset.value_154);FIELD(0x158,p->reset.value_158);
 FIELD(0x15c,p->reset.value_15c);FIELD(0x160,p->course_rank_160);FIELD(0x164,p->course_rank_164);
 FIELD(0x168,p->reset.flag_168);FIELD(0x16c,p->reset.value_16c);FIELD(0x170,p->reset.value_170);
 FIELD(0x174,p->relationship_kind_174);FIELD(0x178,p->score_winner_178);
 VECTOR(0x180,p->motion.position);VECTOR(0x190,p->orientation);VECTOR(0x1a0,p->pose_override_transform);
 FIELD(0x1c0,p->pose_override);VECTOR(0x1d0,p->board_transform);VECTOR(0x210,p->transform);VECTOR(0x250,p->velocity);
 for(unsigned i=0;i<SSX3_PLAYER_CHANNEL_COUNT;i++){
  unsigned o=0x260+i*12;FIELD(o,p->channels[i].current);FIELD(o+4,p->channels[i].step);FIELD(o+8,p->channels[i].target);
 }
 FIELD(0x344,p->surface_patch_flags);FIELD(0x346,s->saved_stance);FIELD(0x348,p->rotation_348);
 FIELD(0x34c,p->rotation_34c);FIELD(0x350,p->speed_limit_350);FIELD(0x354,p->effect_intensity_354);
 FIELD(0x358,p->air_stream_intensity);FIELD(0x35c,p->effect_intensity_35c);FIELD(0x360,p->effect_mode_360);
 FIELD(0x364,p->effect_scalar_364);FIELD(0x368,p->camera_scalar_368);FIELD(0x36c,p->reset.value_36c);
 FIELD(0x370,p->effect_value_370);FIELD(0x374,p->effect_flag_374);FIELD(0x378,p->effect_scalar_378);
 FIELD(0x37c,p->effect_scalar_37c);FIELD(0x380,p->effect_scalar_380);FIELD(0x384,p->pose_feet_weight_384);
 FIELD(0x388,p->pose_twist_lift_388);FIELD(0x38c,p->current_stance);FIELD(0x38d,p->spawn_stance);
 FIELD(0x390,p->reset.value_390);FIELD(0x394,p->reset.value_394);FIELD(0x398,p->animation_state_398);
 VECTOR(0x3a0,p->reset.vector_3a0);FIELD(0x3b0,p->effect_intensity_3b0);FIELD(0x3b4,p->reset.value_3b4);
 FIELD(0x3b8,p->reset.value_3b8);FIELD(0x3bc,p->reset.physics_3bc);FIELD(0x3c0,p->reset.physics_3c0);
 FIELD(0x3c4,p->load_prefix.character_mask);VECTOR(0x3d0,p->surface_normal);VECTOR(0x3e0,p->surface_previous_normal);
 VECTOR(0x3f0,p->pose_twist_axis_3f0);VECTOR(0x400,p->surface_tangent);VECTOR(0x410,p->surface_lateral);
 VECTOR(0x420,p->camera_contact_axis_420);VECTOR(0x430,p->reset.vector_430);VECTOR(0x440,p->reset.vector_440);
 FIELD(0x450,p->reset.value_450);FIELD(0x454,p->reset.value_454);FIELD(0x458,p->ground_forward_force_458);
 FIELD(0x45c,p->surface_blend);VECTOR(0x460,p->motion.pose_460);VECTOR(0x470,p->motion.pose_470);
 VECTOR(0x480,p->bounds_center);FIELD(0x490,p->surface_patch_key);FIELD(0x494,p->surface_kind);
 FIELD(0x498,p->surface_material_index);FIELD(0x4b0,p->source_value_4b0);FIELD(0x4b4,p->surface_plane_offset_4b4);
 VECTOR(0x4c0,p->surface_contact_position);FIELD(0x4d0,p->contact_elapsed_4d0);FIELD(0x4d4,p->contact_start_tick_4d4);
 FIELD(0x4d8,p->reset.value_4d8);FIELD(0x4dc,p->reset.value_4dc);FIELD(0x4e0,p->score_disqualified_4e0);
 FIELD(0x4e4,p->computer_wait_4e4);VECTOR(0x4f0,p->track.other_nearest);VECTOR(0x500,p->track.other_ahead);
 VECTOR(0x510,p->track.other_previous_ahead);FIELD(0x520,p->track.other_distance_previous);
 FIELD(0x524,p->track.other_distance);FIELD(0x528,p->track.other_separation);FIELD(0x52c,p->track.other_heading);
 FIELD(0x530,p->track.course_remaining);FIELD(0x534,p->track.course_remaining_previous);FIELD(0x538,p->course_start_baseline_538);
 for(unsigned i=0;i<12;i++){
  unsigned o=0x53c+i*16;struct ssx3_player_track_region *r=&p->track.course_regions[i];
  FIELD(o,r->kind);FIELD(o+4,r->value);FIELD(o+8,r->begin);FIELD(o+12,r->end);
 }
 FIELD(0x5fc,p->reset.value_5fc);FIELD(0x600,p->reset.value_600);FIELD(0x604,p->camera_contact_value_604);
 FIELD(0x608,p->reset.flag_608);FIELD(0x609,p->camera_flag_609);FIELD(0x60c,p->reset.value_60c);
 FIELD(0x610,p->surface_angle_610);for(unsigned i=0;i<65;i++)FIELD(0x614+i*4,p->collision_object_keys[i]);
}
#undef FIELD
#undef VECTOR
static int prefix(struct ssx3_player *p,struct ssx3_replay_frame *f,int restore)
{
 if(!p||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 struct ssx3_player_script *s=NULL;int e=ssx3_player_script_owned(p,&s);if(e)return e;
 unsigned char bytes[0x690]={0};
 if(restore){e=ssx3_replay_frame_read(f,bytes,sizeof bytes);if(e)return e;mapped(p,s,bytes,1);return 0;}
 mapped(p,s,bytes,0);return ssx3_replay_frame_write(f,bytes,sizeof bytes);
}
int ssx3_player_replay_prefix_write(struct ssx3_player *p,struct ssx3_replay_frame *f)
{return prefix(p,f,0);}
int ssx3_player_replay_prefix_restore(struct ssx3_player *p,struct ssx3_replay_frame *f)
{return prefix(p,f,1);}

int ssx3_player_replay_prefix_original(struct ssx3_player *p,struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 if(!p||!from||!to||from==to||from->encoding!=SSX3_REPLAY_FRAME_ORIGINAL||to->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 struct ssx3_player_script *script=NULL;int e=ssx3_player_script_owned(p,&script);if(e)return e;
 unsigned char bytes[0x690],mask[0x690]={0};e=ssx3_replay_frame_read(from,bytes,sizeof bytes);if(e)return e;
 mapped(p,script,mask,2);for(size_t i=0;i<sizeof bytes;i++)if(!mask[i])bytes[i]=0;
 return ssx3_replay_frame_write(to,bytes,sizeof bytes);
}
