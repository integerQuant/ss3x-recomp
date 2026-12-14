#include "player/effects/anger.h"
#include "player/effects/forearm_glow.h"
#include "player/animation/initial_animation.h"
#include "player/state/lifecycle.h"
#include "player/physics/computer.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "services/process/game_process_context.h"
#include "frontend/animation/owner.h"
#include "gameplay/session/owner.h"
#include "frontend/startup/owner.h"
#include "gameplay/session/ordering.h"
#include "frontend/animation/evaluate.h"
#include "frontend/scenes/scene_lifetime.h"

static uint32_t color27_next(uint32_t x,int alternate)
{return ((alternate?x*UINT32_C(0x1e29d5)+UINT32_C(0x43a4):x*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);}
static int color27_selection(struct ssx3_game_services_owner *services,unsigned slot,int character,int variant)
{
 int native=0;
 /* The Race provider keeps kind1 read-only. Use the real Library preparation
  * and commit, then restore Race before the effect consumes the profile. */
 if(!ssx3_game_services_select_provider(services,0,&native))return native?native:EIO;
 int e=ssx3_game_services_transition_selection(services,slot,character,variant);
 if(!e&&!ssx3_game_services_commit_current_selection(services,&native))e=native?native:EIO;
 if(!ssx3_game_services_select_provider(services,1,&native)&&!e)e=native?native:EIO;
 return e;
}
/* Real Computer construction and service-side selection/profile producers;
 * explicit participant/animation/intensity inputs do not claim a Manager tick. */
static int player_color_effects27_probe(struct ssx3_player_manager *m,
 const struct ssx3_player_reset_services *s,struct ssx3_command_banks *banks)
{
 (void)banks;
 if(!m||!s||!s->module||!s->module->process||!s->effects||!m->owned_humans[0]||!s->render_world)return EINVAL;
 struct ssx3_native_gameplay_state *g=s->module;
 struct ssx3_render_world *w=g->world->render;
 struct ssx3_game_services_owner *services=g->process->frontend->services;
 struct ssx3_player_lifecycle_inputs inputs={0};
 struct ssx3_player_computer *computer=NULL;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 const char *stage="profile borrow";
 int e=ssx3_game_services_player_state_borrow(services,&characters,&data),native=0;
 if(e)return e;
 unsigned slot=2,mapped=characters->active_selections[slot];if(mapped>=6)return ERANGE;
 int old_character=characters->selections[mapped].character,old_variant=characters->selections[mapped].variant;
 uint32_t tick=m->tick;
 /* The focused Human setup does not require GameModeMan. Computer's real
  * constructor does; run its actual constructor/reset before the HUD borrow. */
 if(!g->process->game_mode.manager){
  e=ssx3_native_game_process_open_game_modes(g->process);if(e)return e;
  e=ssx3_game_mode_reset_selected(&g->process->game_mode);if(e)return e;
 }
 if(!ssx3_game_services_mode_course(services,0,&native))return native?native:EIO;
 /* The real course0 rival accessor chooses3 unless the first character is3. */
 int32_t first_slot=-1;e=ssx3_gameplay_ordering_first_selected(characters,data,&first_slot);if(e)return e;
 if(first_slot<0||first_slot>=6)return ENODATA;
 unsigned first=characters->active_selections[first_slot];if(first>=6)return ERANGE;
 int rival=data->current_selections[first].character==3?5:3;
 e=color27_selection(services,slot,rival,0);if(e)return e;
 e=ssx3_player_human_lifecycle_inputs_borrow(m->owned_humans[0],&inputs);if(e)goto done;
 stage="Computer construction";e=ssx3_player_computer_create(&computer,&inputs,0,1);if(e)goto done;
 struct ssx3_player *cp=ssx3_player_computer_player(computer);
 /* This is the same explicit identity argument the Manager supplies before
  * loading; Anger reads no mesh or uninitialized loading state. */
 cp->selection_index=(int32_t)slot;
 if(cp->view_icon_class||!cp->physics.effects.anger.views){e=EIO;goto done;}
 e=ssx3_player_computer_refresh_tuning(computer);if(e)goto done;
 stage="anger update";e=ssx3_player_anger_update(&cp->physics.effects.anger,cp,&s->effects->anger,g,services);if(e)goto done;
 for(unsigned i=0;i<g->views->camera_count;i++){
  const struct ssx3_player_anger_view *v=&cp->physics.effects.anger.views[i];
  if(v->level!=3||!(v->intensity>0.0f)||v->animation[0]!=1||!isfinite(v->scale[0])||!isfinite(v->scale[1])){
   fprintf(stderr,"ANGER27 view=%u level=%d intensity=%g animation=%d scales=%g/%g actual_character=%d requested=%d\n",i,v->level,(double)v->intensity,v->animation[0],(double)v->scale[0],(double)v->scale[1],characters->selections[mapped].character,rival);
   e=EIO;goto done;}
 }
 if(!g->process->relationship_service){e=EIO;goto done;}
 /* Actual profile selection, not a written relationship result. */
 e=color27_selection(services,slot,data->current_selections[first].character,0);if(e)goto done;
 stage="anger update";e=ssx3_player_anger_update(&cp->physics.effects.anger,cp,&s->effects->anger,g,services);if(e)goto done;
 e=ssx3_player_anger_reset(&cp->physics.effects.anger);if(e)goto done;
 for(unsigned i=0;i<2;i++)if(cp->physics.effects.anger.views[i].intensity||cp->physics.effects.anger.views[i].level){e=EIO;goto done;}
 done:
 if(computer){int x=ssx3_player_computer_close(&computer);if(!e)e=x;}
 {int x=color27_selection(services,slot,old_character,old_variant);if(!e)e=x;}
 if(e){fprintf(stderr,"PLAYER_EFFECTS27_COLORS_FAIL stage=%s error=%d\n",stage,e);return e;}
 struct ssx3_player *p=m->players[0];
 float intensity=p->effect_intensity_3b0;uint8_t stance=p->current_stance;
 stage="glow selection and pose";
 for(unsigned i=0;i<2&&!e;i++){
  stage="glow clip selection";
  e=ssx3_player_initial_animation_select_restart(&p->load_prefix.animation,s->animations,s->catalog,s->random,
    p->load_prefix.character_mask,0x146u+i,1,w->identity_transform);
  if(e)break;
  stage="glow clip evaluation and pose publication";
  e=ssx3_player_update_transform(p,w->normalization_refinement,w->normalization_half);if(e)break;
  if(ssx3_menu_animation_evaluate(p->load_prefix.animation.animation)!=SSX3_MENU_ANIMATION_EVAL_OK){e=EIO;break;}
  e=ssx3_player_compose_pose(p,ssx3_menu_scene_lifetime_scene(p->scene_lifetime),w);if(e)break;
  p->effect_intensity_3b0=1.0f;p->current_stance=(uint8_t)i;
  uint32_t expected=w->particle_inputs.lcg_state;
  for(unsigned j=0;j<4;j++){expected=color27_next(expected,1);expected=color27_next(color27_next(expected,0),0);}
  stage="glow callback";
  e=ssx3_player_forearm_glow_update(&p->physics.effects.glow,p,s->animations,&s->effects->glow,w);
  if(!e&&(!p->physics.effects.glow.active||w->particle_inputs.lcg_state!=expected))e=EIO;
  for(unsigned j=0;j<4&&!e;j++)if(!isfinite(p->physics.effects.glow.position[j][0])||
    !isfinite(p->physics.effects.glow.size[j])||p->physics.effects.glow.color[j][0]!=1.0f)e=EIO;
 }
 p->effect_intensity_3b0=intensity;p->current_stance=stance;
 /* These two real clip nodes are finished component inputs. The Source
  * owner reset retires them; the enclosing fixture then retires the Human. */
 ssx3_menu_animation_owner_reset(p->load_prefix.animation.animation,w->identity_transform);
 if(!e&&m->tick!=tick)e=EIO;
 if(e)fprintf(stderr,"PLAYER_EFFECTS27_COLORS_FAIL stage=%s error=%d\n",stage,e);
 if(!e)fprintf(stderr,"PLAYER_EFFECTS27_COLORS_PASS actual_Computer_profile_service_view_targets authentic_anger_tables real_glow_animation_hand_pose_RNG no_Manager_tick\n");
 return e;
}
