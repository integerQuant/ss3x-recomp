#include "replay/replay_original_player_aux.h"
#include "replay/replay_frames.h"
#include "replay/player_replay_aux.h"
#include "physics/contacts/contact_physics.h"
#include "player/state/owner.h"
#include "player/state/lifecycle.h"
#include "gameplay/session/owner.h"
#include "services/startup/startup_states.h"
#include "services/process/actor.h"
#include "frontend/animation/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "gameplay/metrics/metrics.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int transfer(struct ssx3_replay_frame *from,struct ssx3_replay_frame *to,uint32_t bytes)
{unsigned char p[256];while(bytes){uint32_t n=bytes>sizeof p?sizeof p:bytes;int e=ssx3_replay_frame_read(from,p,n);if(e)return e;e=ssx3_replay_frame_write(to,p,n);if(e)return e;bytes-=n;}return 0;}
static int animation(struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 unsigned char fixed[0x50];int e=ssx3_replay_frame_read(from,fixed,sizeof fixed);if(e)return e;memset(fixed+0x19,0,3);memset(fixed+0x28,0,8);e=ssx3_replay_frame_write(to,fixed,sizeof fixed);if(e)return e;
 for(unsigned i=0;i<6;i++){unsigned char p[176];uint32_t remaining;e=ssx3_replay_frame_read(from,p,4);if(e)return e;uint32_t count=word(p);e=ssx3_replay_frame_remaining(from,&remaining);if(e)return e;if(count>remaining/180)return EILSEQ;e=ssx3_replay_frame_write(to,p,4);if(e)return e;
  for(uint32_t j=0;j<count;j++){e=ssx3_replay_frame_read(from,p,sizeof p);if(e)return e;for(unsigned k=0;k<3;k++)memset(p+4+0x1c*k+21,0,3);e=ssx3_replay_frame_write(to,p,sizeof p);if(e)return e;
   e=ssx3_replay_frame_read(from,p,4);if(e)return e;uint32_t modifiers=word(p);e=ssx3_replay_frame_remaining(from,&remaining);if(e)return e;if(modifiers>remaining/16)return EILSEQ;e=ssx3_replay_frame_write(to,p,4);if(e)return e;
   for(uint32_t k=0;k<modifiers;k++){e=ssx3_replay_frame_read(from,p,16);if(e)return e;memset(p+5,0,3);memset(p+12,0,4);e=ssx3_replay_frame_write(to,p,16);if(e)return e;}
  }
 }return 0;
}
static int contact(struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 unsigned char p[0xb0];int e=ssx3_replay_frame_read(from,p,sizeof p);if(e)return e;struct ssx3_player_contact_physics v={0};
#define GET(field,offset) memcpy(&v.field,p+offset,sizeof v.field)
 GET(contact_point,0);GET(origin,0x10);GET(axis,0x20);GET(contact_selector,0x30);GET(contact_coordinates,0x34);GET(previous_position,0x40);
 GET(sample_position,0x50);GET(sample_direction,0x60);GET(initial_position,0x70);GET(initial_direction,0x80);GET(surface_kind,0x90);GET(surface_detail,0x94);
 GET(depth,0x98);GET(scalar_9c,0x9c);GET(depth_reference,0xa0);GET(scalar_a4,0xa4);GET(extent,0xa8);GET(state,0xac);
#undef GET
 v.configured=1;v.replay_initialized=7;return ssx3_player_replay_contact_write(to,&v);
}
static int metrics(struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 unsigned char p[0x1a4];int e=ssx3_replay_frame_read(from,p,sizeof p);if(e)return e;struct ssx3_rider_metrics v={0};
#define GET(field,offset) memcpy(&v.field,p+offset,sizeof v.field)
 GET(trick.flags,0);GET(trick.previous_air,4);GET(trick.previous_ground,8);GET(trick.air_state,0x18);GET(trick.ground_state,0x20);
 GET(trick.score,0xc);GET(trick.multiplier,0x10);GET(trick.chain_score,0x14);GET(trick.air_time,0x1c);GET(trick.ground_time,0x24);GET(trick.secondary_time,0x28);
 GET(trick.rotation_primary,0x2c);GET(trick.rotation_secondary,0x30);GET(trick.value_34,0x34);GET(trick.value_38,0x38);GET(trick.value_3c,0x3c);GET(trick.value_40,0x40);
 GET(trick.value_44,0x44);GET(trick.value_48,0x48);GET(trick.value_4c,0x4c);GET(trick.value_50,0x50);GET(trick.flag_54,0x54);GET(trick.recent_tricks,0x58);
 GET(trick.value_64,0x64);GET(trick.mode_68,0x68);GET(trick.value_6c,0x6c);GET(trick.value_70,0x70);GET(trick.value_74,0x74);GET(trick.value_78,0x78);GET(trick.bonus_score,0x7c);
 GET(trick.value_80,0x80);GET(trick.value_84,0x84);GET(trick.value_88,0x88);GET(trick.value_8c,0x8c);GET(trick.value_90,0x90);
 GET(chain_count,0x94);GET(chain_bonus,0x98);GET(chain_deadline,0x9c);
 for(unsigned i=0;i<10;i++){GET(history[i].first,0xa0+8*i);GET(history[i].second,0xa4+8*i);}GET(history_cursor,0xf0);
 GET(statistics.rotation_degrees,0xf4);GET(statistics.source_fc,0xfc);GET(statistics.source_100,0x100);GET(statistics.trick_count,0x104);GET(statistics.source_108,0x108);
 GET(statistics.source_10c,0x10c);GET(statistics.source_110,0x110);GET(statistics.source_114,0x114);GET(statistics.statistic_24,0x118);
 GET(statistics.wipeouts,0x11c);GET(statistics.knockdowns,0x120);GET(statistics.wipeout_secondary,0x124);GET(statistics.statistic_34,0x128);GET(statistics.chain_trick_total,0x12c);
 GET(statistics.source_130,0x130);GET(statistics.source_134,0x134);GET(statistics.source_138,0x138);GET(statistics.grab_time,0x13c);GET(statistics.source_144,0x144);GET(statistics.source_148,0x148);GET(statistics.source_14c,0x14c);GET(statistics.source_150,0x150);
 GET(statistics.maximum_speed,0x154);GET(statistics.maximum_filtered_speed,0x158);GET(statistics.total_speed,0x15c);GET(statistics.speed_samples,0x160);GET(statistics.trick_categories,0x164);
 GET(statistics.longest_chain_count,0x17c);GET(statistics.longest_chain_score,0x180);GET(statistics.best_trick_score,0x184);GET(statistics.best_trick_first,0x188);GET(statistics.best_trick_second,0x18c);
 GET(statistics.total_score,0x190);GET(statistics.base_score,0x194);GET(statistics.wipeout_cost,0x198);GET(statistics.contact_cost,0x19c);GET(filtered_speed,0x1a0);
#undef GET
 return ssx3_player_replay_metrics_write(to,&v);
}
int ssx3_replay_original_player_aux(struct ssx3_native_gameplay_state *g,struct ssx3_player *p,struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 if(!g||!p||!from||!to||from==to||p->manager_owner!=g->players||from->encoding!=SSX3_REPLAY_FRAME_ORIGINAL||to->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(!g->module_parent||!g->module_parent->source_actor)return ENODATA;if(!ssx3_native_actor_is_current(g->module_parent->source_actor))return EPERM;
 struct ssx3_player_script *script=NULL;int e=ssx3_player_script_owned(p,&script);if(e)return e;
 struct ssx3_player_initial_animation *rider=&p->load_prefix.animation;
 if(!rider->animation||rider->player!=p||!p->scene_lifetime||!p->contact_physics||!p->metrics||p->metrics->player!=p)return ENODATA;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene||rider->animation->scene!=scene||(scene->pose_count&&!scene->bone_transforms))return ENODATA;if(scene->pose_count>UINT32_MAX/32)return EOVERFLOW;
 e=animation(from,to);if(!e)e=transfer(from,to,(uint32_t)scene->pose_count*32);if(!e)e=contact(from,to);if(!e)e=metrics(from,to);return e;
}
