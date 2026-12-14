#include "replay/player_replay_submodes.h"
#include "player/player_owner.h"
#include "replay/replay_frames.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>

static int transfer(struct ssx3_replay_frame *f,void *b,uint32_t n,int read)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 return read?ssx3_replay_frame_read(f,b,n):ssx3_replay_frame_write(f,b,n);
}
int ssx3_player_replay_ground_lean(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 unsigned char b[0x14]={0};int e;
 if(!read){
  memcpy(b,&p->physics.ground_lean.phase,4);memcpy(b+4,&p->physics.ground_lean.first,4);
  memcpy(b+8,&p->physics.ground_lean.second,4);memcpy(b+12,&p->physics.ground_lean.third,4);
  b[16]=p->physics.ground_lean.flag;
 }
 e=transfer(f,b,sizeof b,read);if(e)return e;
 if(read){
  memcpy(&p->physics.ground_lean.phase,b,4);memcpy(&p->physics.ground_lean.first,b+4,4);
  memcpy(&p->physics.ground_lean.second,b+8,4);memcpy(&p->physics.ground_lean.third,b+12,4);
  p->physics.ground_lean.flag=b[16];
 }
 return 0;
}
int ssx3_player_replay_contact_recovery(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 return transfer(f,&p->physics.contact_recovery_phase,4,read);
}
int ssx3_player_replay_special_trick(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 unsigned char b[8];int e;
 if(!read){memcpy(b,&p->physics.special_trick.phase,4);memcpy(b+4,&p->physics.special_trick.index,4);}
 e=transfer(f,b,sizeof b,read);if(e)return e;
 if(read){memcpy(&p->physics.special_trick.phase,b,4);memcpy(&p->physics.special_trick.index,b+4,4);}
 return 0;
}
int ssx3_player_replay_mode_words(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 int e=transfer(f,&p->physics.mode,4,read);if(e)return e;
 return transfer(f,&p->physics.submode,4,read);
}
#include "rendering/renderer_internal.h"
#include "rendering/renderer_owner.h"
int ssx3_player_replay_effects_restore(struct ssx3_player *p,struct ssx3_renderer *r,
 const struct ssx3_player_effects_process *process)
{
 if(!p||!r||!r->owner||!r->owner->world||!process)return EINVAL;
 struct ssx3_player_effects *s=&p->physics.effects;
 if(s->construction_stage!=11)return ENODATA;
 struct ssx3_render_world *w=r->owner->world;int e;
 e=ssx3_player_board_wake_reset(&s->board_wake,p->local_human_index,process->wake_velocity_scale,w->zero_vector);if(e)return e;
 e=ssx3_player_spark_reset(&s->spark,r);if(e)return e;
 e=ssx3_player_board_trail_reset(&s->board_trail,&process->trail.uv,w->homogeneous_origin,w->zero_vector);if(e)return e;
 ssx3_player_speed_boost_reset(&s->boost,p);
 ssx3_player_air_planes_reset(&s->planes);
 e=ssx3_player_air_reset(&s->air,p);if(e)return e;
 e=ssx3_player_anger_reset(&s->anger);if(e)return e;
 ssx3_player_color_pulse_reset(&s->pulse);
 ssx3_player_forearm_glow_reset(&s->glow);
 return 0;
}
int ssx3_player_replay_special_mode(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 unsigned char b[4];int e;
 if(!read){b[0]=(unsigned char)p->physics.effects.special.state;b[1]=(unsigned char)p->physics.effects.special.index;b[2]=p->physics.effects.special.taps;b[3]=p->physics.effects.special.flags;}
 e=transfer(f,b,4,read);if(e)return e;
 if(read){p->physics.effects.special.state=(int8_t)b[0];p->physics.effects.special.index=(int8_t)b[1];p->physics.effects.special.taps=b[2];p->physics.effects.special.flags=b[3];}
 return 0;
}
int ssx3_player_replay_ground(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 struct ssx3_player_ground_physics *s=&p->physics.ground;
 unsigned char b[0x18]={0};int e;
 if(!read){memcpy(b,&s->value,4);memcpy(b+4,&s->material_min,4);memcpy(b+8,&s->material_max,4);b[12]=s->flag;memcpy(b+16,&s->entered_tick,4);memcpy(b+20,&s->previous_tick,4);}
 e=transfer(f,b,sizeof b,read);if(e)return e;
 if(read){memcpy(&s->value,b,4);memcpy(&s->material_min,b+4,4);memcpy(&s->material_max,b+8,4);s->flag=b[12];memcpy(&s->entered_tick,b+16,4);memcpy(&s->previous_tick,b+20,4);}
 return 0;
}
int ssx3_player_replay_air_input(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 unsigned char b[16]={0};int e;
 if(!read){memcpy(b,&p->physics.special_motion.angle,4);memcpy(b+4,&p->physics.special_motion.magnitude,4);b[8]=p->physics.special_motion.active;b[9]=p->physics.special_motion.phase;memcpy(b+12,&p->physics.special_motion.index,4);}
 e=transfer(f,b,sizeof b,read);if(e)return e;
 if(read){memcpy(&p->physics.special_motion.angle,b,4);memcpy(&p->physics.special_motion.magnitude,b+4,4);p->physics.special_motion.active=b[8];p->physics.special_motion.phase=b[9];memcpy(&p->physics.special_motion.index,b+12,4);}
 return 0;
}
int ssx3_player_replay_start_input(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 unsigned char b[20];int e;
 if(!read){memcpy(b,&p->physics.animation_state.selection_state,4);memcpy(b+4,&p->physics.animation_state.elapsed,4);memcpy(b+8,&p->physics.animation_state.low,4);memcpy(b+12,&p->physics.animation_state.high,4);memcpy(b+16,&p->physics.animation_state.current,4);}
 e=transfer(f,b,sizeof b,read);if(e)return e;
 if(read){memcpy(&p->physics.animation_state.selection_state,b,4);memcpy(&p->physics.animation_state.elapsed,b+4,4);memcpy(&p->physics.animation_state.low,b+8,4);memcpy(&p->physics.animation_state.high,b+12,4);memcpy(&p->physics.animation_state.current,b+16,4);}
 return 0;
}
int ssx3_player_replay_landing(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 unsigned char b[8];int e;
 if(!read){memcpy(b,&p->physics.landing.value,4);memcpy(b+4,&p->physics.landing.index,4);}
 e=transfer(f,b,sizeof b,read);if(e)return e;
 if(read){memcpy(&p->physics.landing.value,b,4);memcpy(&p->physics.landing.index,b+4,4);}
 return 0;
}
int ssx3_player_replay_recovery(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 unsigned char b[8]={0};int e;
 if(!read){b[0]=p->physics.recovery.triggered;memcpy(b+4,&p->physics.recovery.phase,4);}
 e=transfer(f,b,sizeof b,read);if(e)return e;
 if(read){p->physics.recovery.triggered=b[0];memcpy(&p->physics.recovery.phase,b+4,4);}
 return 0;
}
int ssx3_player_replay_wall_submode(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 struct ssx3_player_wall_submode *s=&p->physics.wall_submode;
 unsigned char b[16]={0};int e;
 if(!read){memcpy(b,&s->duration,4);memcpy(b+4,&s->elapsed,4);b[8]=s->fast;b[9]=s->object_flag;memcpy(b+12,&s->reverse,4);}
 e=transfer(f,b,sizeof b,read);if(e)return e;
 if(read){memcpy(&s->duration,b,4);memcpy(&s->elapsed,b+4,4);s->fast=b[8];s->object_flag=b[9];memcpy(&s->reverse,b+12,4);}
 return 0;
}
struct field {void *value;unsigned offset,size;};
static int fields(struct ssx3_replay_frame *f,int read,unsigned n,struct field *v,unsigned count)
{
 unsigned char b[0xa0]={0};int e;
 if(n>sizeof b)return EINVAL;
 for(unsigned i=0;i<count;i++)if(v[i].offset>n||v[i].size>n-v[i].offset)return EINVAL;
 if(!read)for(unsigned i=0;i<count;i++)memcpy(b+v[i].offset,v[i].value,v[i].size);
 e=transfer(f,b,n,read);if(e)return e;
 if(read)for(unsigned i=0;i<count;i++)memcpy(v[i].value,b+v[i].offset,v[i].size);
 return 0;
}
#define FIELD(member,offset) {&(member),(offset),sizeof(member)}
#define FIELDS(frame,read,size,array) fields((frame),(read),(size),(array),sizeof(array)/sizeof((array)[0]))
int ssx3_player_replay_board(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 struct field a[]={FIELD(p->physics.board.state,0),FIELD(p->physics.board.flag,4),FIELD(p->physics.board.impulse,0x10),FIELD(p->physics.board.angular_impulse,0x20),FIELD(p->physics.board.release_angular_velocity,0x30)};
 return FIELDS(f,read,0x40,a);
}
int ssx3_player_replay_mode4(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 struct ssx3_player_mode4_contact *s=&p->physics.mode4_contact;
 struct field a[]={FIELD(s->collision_axis_00,0),FIELD(s->angle_10,0x10),FIELD(s->value_14,0x14),FIELD(s->value_18,0x18),FIELD(s->result_1c,0x1c),FIELD(s->flag_20,0x20),FIELD(s->path_id_24,0x24),FIELD(s->position_30,0x30),FIELD(s->value_40,0x40)};
 return FIELDS(f,read,0x50,a);
}
int ssx3_player_replay_wall_contact(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 struct ssx3_player_wall_contact *s=&p->physics.wall_contact;
 struct field a[]={FIELD(s->initial_position,0),FIELD(s->exit_velocity,0x10),FIELD(s->normal,0x20),FIELD(s->contact_position,0x30),FIELD(s->bone_direction,0x40),FIELD(s->flight_position,0x50),FIELD(s->flight_direction,0x60),FIELD(s->angular_axis,0x70),FIELD(s->angular_rate,0x80),FIELD(s->duration,0x84),FIELD(s->elapsed,0x88),FIELD(s->velocity_dot,0x8c),FIELD(s->object_flag,0x90),FIELD(s->reverse,0x91)};
 return FIELDS(f,read,0xa0,a);
}
int ssx3_player_replay_bailout(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 struct field a[]={FIELD(p->physics.bailout.phase,0),FIELD(p->physics.bailout.hips,0x10),FIELD(p->physics.bailout.board,0x30),FIELD(p->physics.bailout.snapshot_progress_50,0x50),FIELD(p->physics.bailout.flag_54,0x54),FIELD(p->physics.bailout.impact_velocity_60,0x60),FIELD(p->physics.bailout.value_70,0x70)};
 return FIELDS(f,read,0x80,a);
}
int ssx3_player_replay_air_mode(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 return transfer(f,&p->physics.contact_mode_from_five,1,read);
}
int ssx3_player_replay_rotation(struct ssx3_replay_frame *f,struct ssx3_player *p,int read)
{
 if(!p)return EINVAL;
 struct ssx3_player_rotation_pose *s=&p->physics.rotation_pose;
 struct field a[]={FIELD(s->phase,0),FIELD(s->trick_phase,4),FIELD(s->selection,8),FIELD(s->state,0xc),FIELD(s->angle_goal,0x10),FIELD(s->angle_history,0x18),FIELD(s->angle_current,0x20),FIELD(s->angle_offset,0x28),FIELD(s->phase_value,0x30),FIELD(s->rate,0x38),FIELD(s->axis_blend,0x40),FIELD(s->flag,0x44),FIELD(s->hold_time,0x48),FIELD(s->next_time,0x50),FIELD(s->neutral_hold_time,0x54)};
 return FIELDS(f,read,0x58,a);
}
#include "player/player_lifecycle.h"
#include "frontend/menu_scene_lifetime.h"
#include "frontend/menu_animation_owner.h"
static int replay_submode_owner(struct ssx3_player *p)
{
 if(!p)return EINVAL;
 struct ssx3_player_script *script=NULL;int e=ssx3_player_script_owned(p,&script);if(e)return e;
 if(!p->physics.constructed||p->physics.effects.construction_stage!=11||!p->scene_lifetime||!p->load_prefix.animation.animation)return ENODATA;
 if(p->load_prefix.animation.player!=p||!p->load_prefix.animation.animation->scene||p->load_prefix.animation.animation->scene!=ssx3_menu_scene_lifetime_scene(p->scene_lifetime))return ENODATA;
 return 0;
}
static int replay_submodes(struct ssx3_replay_frame *f,struct ssx3_player *p,int read,struct ssx3_renderer *r,const struct ssx3_player_effects_process *process)
{
 if(!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 int e=replay_submode_owner(p);if(e)return e;
 if(read&&(!r||!r->owner||!r->owner->world||process!=&r->owner->world->player_effects_tuning))return EINVAL;
 e=ssx3_player_replay_mode_words(f,p,read);if(e)return e;
 e=ssx3_player_replay_ground(f,p,read);if(e)return e;
 e=ssx3_player_replay_air_mode(f,p,read);if(e)return e;
 e=ssx3_player_replay_board(f,p,read);if(e)return e;
 e=ssx3_player_replay_mode4(f,p,read);if(e)return e;
 e=ssx3_player_replay_wall_contact(f,p,read);if(e)return e;
 e=ssx3_player_replay_ground_lean(f,p,read);if(e)return e;
 e=ssx3_player_replay_air_input(f,p,read);if(e)return e;
 e=ssx3_player_replay_rotation(f,p,read);if(e)return e;
 e=ssx3_player_replay_start_input(f,p,read);if(e)return e;
 e=ssx3_player_replay_landing(f,p,read);if(e)return e;
 e=ssx3_player_replay_bailout(f,p,read);if(e)return e;
 e=ssx3_player_replay_recovery(f,p,read);if(e)return e;
 e=ssx3_player_replay_contact_recovery(f,p,read);if(e)return e;
 e=ssx3_player_replay_wall_submode(f,p,read);if(e)return e;
 e=ssx3_player_replay_special_trick(f,p,read);if(e)return e;
 if(read){e=ssx3_player_replay_effects_restore(p,r,process);if(e)return e;}
 return ssx3_player_replay_special_mode(f,p,read);
}
int ssx3_player_replay_submodes_write(struct ssx3_replay_frame *f,struct ssx3_player *p)
{return replay_submodes(f,p,0,NULL,NULL);}
int ssx3_player_replay_submodes_read(struct ssx3_replay_frame *f,struct ssx3_player *p,struct ssx3_renderer *r,const struct ssx3_player_effects_process *process)
{return replay_submodes(f,p,1,r,process);}
