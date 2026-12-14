#include "player/presentation/board_trail_frame.h"
#include "player/state/owner.h"
#include "player/effects/effects.h"
#include <errno.h>
#include <string.h>
#include <math.h>
#include <xmmintrin.h>
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include "player/effects/effect_process.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/animation/owner.h"
#include "scripts/actions/math.h"
#include "player/state/process.h"
#include "player/presentation/board_trail_history.inc"
#include "player/presentation/board_trail_columns.inc"
#include "player/presentation/board_trail_positive.inc"
/* 13B970's no-emission mode3 branch. Source 13B820 reads these live bytes
 * before the reset-mode ring copies and alpha stores below. */
static int trail_frame(struct ssx3_player *p, const struct ssx3_player_board_trail_tuning *t, struct ssx3_render_world *world,const struct ssx3_player_process *process)
{
 if(!p)return EINVAL;
 struct ssx3_player_board_trail *o=&p->physics.effects.board_trail;
 struct ssx3_player_board_trail_gate gate={.physics_state_e60=&p->physics.mode,.physics_flag_40=&p->physics.board.state,
  .state_a84=&p->effect_owner_active,.state_a87=&p->effect_flag_a87,
  .state_aac=&p->effect_flag_aac,.state_aad=&p->effect_flag_aad,
  .animation=p->load_prefix.animation.animation,.surface_index=&p->surface_material_index,
  .surface_factor_default=t?&t->surface_default:NULL,.surface_factor_1=t?&t->surface_1:NULL,
  .surface_factor_2=t?&t->surface_2:NULL,.surface_factor_3=t?&t->surface_3:NULL};
 int emit=0,e=ssx3_player_board_trail_should_emit(o,&gate,&emit);if(e)return e;
 if(emit){if(!world||!process)return ENOTSUP;return trail_positive(p,t,world,process);}
 if(o->mode==0)return 0;
 if(o->cursor<0||o->cursor>=64||o->used<0||o->used>64)return ERANGE;
 if(o->mode==1){o->cursor=(o->cursor+61)&63;o->used=o->used>=3?o->used-3:0;o->mode=0;return 0;}
 if(!o->positions||!o->colors)return ENODATA;
 unsigned cur=(unsigned)o->cursor,previous=(cur+63u)&63u;
 memcpy(o->positions[3][previous],o->positions[0][previous],sizeof o->positions[0][0]);
 o->position_written[3][previous]=o->position_written[0][previous];
 memcpy(o->positions[2][previous],o->positions[3][previous],sizeof o->positions[0][0]);
 o->position_written[2][previous]=o->position_written[3][previous];
 memcpy(o->positions[4][previous],o->positions[1][previous],sizeof o->positions[0][0]);
 o->position_written[4][previous]=o->position_written[1][previous];
 memcpy(o->positions[5][previous],o->positions[4][previous],sizeof o->positions[0][0]);
 o->position_written[5][previous]=o->position_written[4][previous];
 for(unsigned i=0;i<6;i++){
  memcpy(o->positions[i][cur],o->positions[1][previous],sizeof o->positions[0][0]);
  o->position_written[i][cur]=o->position_written[1][previous];
  memcpy(&o->colors[i][cur],&o->colors[1][previous],sizeof o->colors[0][0]);
  o->color_bytes_written[i][cur]=o->color_bytes_written[1][previous];
  ((uint8_t *)&o->colors[i][cur])[3]=0;
  o->color_bytes_written[i][cur]|=8u;
  ((uint8_t *)&o->colors[i][previous])[3]=0;
  o->color_bytes_written[i][previous]|=8u;
 }
 o->mode=0;return 0;
}

int ssx3_player_board_trail_frame_mode3(struct ssx3_player *p)
{ if(!p||p->physics.mode!=3)return p?ENOTSUP:EINVAL;return trail_frame(p,NULL,NULL,NULL); }
int ssx3_player_board_trail_frame_mode3_with_tuning(struct ssx3_player *p,
 const struct ssx3_player_board_trail_tuning *t)
{ if(!t)return EINVAL;if(!p||p->physics.mode!=3)return p?ENOTSUP:EINVAL;return trail_frame(p,t,NULL,NULL); }

int ssx3_player_board_trail_update_mode3(struct ssx3_player *p,
 const struct ssx3_player_board_trail_tuning *t,struct ssx3_render_world *world,const struct ssx3_player_process *process)
{ if(!t||!world||!process)return EINVAL;if(!p||p->physics.mode!=3)return p?ENOTSUP:EINVAL;return trail_frame(p,t,world,process); }

int ssx3_player_board_trail_update(struct ssx3_player *p,
 const struct ssx3_player_board_trail_tuning *t,struct ssx3_render_world *world,const struct ssx3_player_process *process)
{ if(!p||!t||!world||!process)return EINVAL;return trail_frame(p,t,world,process); }
