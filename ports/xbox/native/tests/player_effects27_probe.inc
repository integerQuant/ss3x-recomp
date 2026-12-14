#include "player/player_manager_state3_physics_effects.h"
#include "player/player_effect_vectors.h"
#include "player/player_spray_internal.h"
#include "frontend/first_state_owner.h"
#include "frontend/menu_particles.h"
#include "gameplay/gameplay_course_input.h"
#include "player/player_effects.h"
#include "player/player_speed_boost.h"
#include "gameplay/gameplay_owner.h"
#include "services/game_process_context.h"
#include "rendering/renderer_owner.h"
#include <errno.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "player_trail27_probe.inc"
/* The live manager, reset borrowers, scene matrices and children come from
 * the real paired-Human fixture. Physics speed, mode and effect intensity
 * are explicit component inputs, restored before returning. */
static int player_effects27_probe(struct ssx3_player_manager *m,
 const struct ssx3_player_reset_services *s,struct ssx3_command_banks *banks)
{
 (void)banks;
 if(!m||!s||!s->module||!s->module->process||!s->renderer||!s->renderer->owner||
    !s->renderer->owner->world||!s->effects||!s->surfaces||!s->surfaces->rows||
    m->human_count!=2||!m->humans[0]||!m->humans[1])return EINVAL;
 struct ssx3_player *p=m->humans[0];struct ssx3_render_world *w=s->renderer->owner->world;
 int32_t mode=p->physics.mode,material=p->surface_material_index,anim_state=p->animation_state_398;
 float velocity[4];memcpy(velocity,p->velocity,sizeof velocity);
 float intensity=p->effect_intensity_354,air=p->air_stream_intensity;
 float lateral[4],normal[4],contact[4];memcpy(lateral,p->surface_lateral,sizeof lateral);
 memcpy(normal,p->surface_normal,sizeof normal);memcpy(contact,p->surface_contact_position,sizeof contact);
 float bend=p->channels[SSX3_PLAYER_BEND_260].current;
 float turn=p->channels[SSX3_PLAYER_BEND_284].current,wake_bend=p->channels[SSX3_PLAYER_WAKE_2E4].current;
 int e=0,done=0;const char *stage="initial block";
 uint32_t initial_tick=m->tick;
 float pulse0=m->humans[0]->physics.effects.pulse.phase,pulse1=m->humans[1]->physics.effects.pulse.phase;
 /* Real 11E90 effect block first; no Manager tick or fake continuation. */
 for(unsigned i=0;i<2;i++)ssx3_player_effect_vectors_reset(&m->humans[i]->physics.effect_vectors);
 e=ssx3_player_manager_state3_physics_effects(m,&done);
 if(e||!done){if(!e)e=EIO;goto cleanup;}
 if(m->tick!=initial_tick||m->humans[0]->physics.effects.pulse.phase==pulse0||m->humans[1]->physics.effects.pulse.phase==pulse1){e=EIO;goto cleanup;}
 stage="invalid material and owner exclusion";
 /* Surface index is a declared Physics input. This error must latch in the
  * admitted block, and explicit abort consumes the actual failed operation. */
 p->surface_material_index=SSX3_SURFACE_PROPERTY_COUNT;done=0;
 e=ssx3_player_manager_state3_physics_effects(m,&done);
 if(e!=ERANGE||done){if(!e)e=EIO;goto cleanup;}
 {int again=ssx3_player_manager_state3_physics_effects(m,&done);if(again!=ERANGE||done){e=EIO;goto cleanup;}}
 {int retire=ssx3_player_manager_retire_human(m,1);
  int reset=ssx3_player_manager_reset_for_course(m,s->module->process->frontend->services,0);
  int player_reset=ssx3_player_reset(p,s);
  int view_effects=ssx3_native_gameplay_close_view_effects(s->module);
  int views=ssx3_native_gameplay_close_views(s->module);
  int replay=ssx3_native_gameplay_close_replay(s->module);
  if(retire!=EBUSY||reset!=EBUSY||player_reset!=EBUSY||view_effects!=EBUSY||views!=EBUSY||replay!=EBUSY){
   fprintf(stderr,"effects27 ownership retire=%d reset=%d player_reset=%d effects=%d views=%d replay=%d\n",retire,reset,player_reset,view_effects,views,replay);
   e=EIO;goto cleanup;}}
 {int aborted=ssx3_player_manager_state3_physics_effects_abort(m);if(aborted!=ERANGE){e=EIO;goto cleanup;}}
 p->surface_material_index=material;stage="abort and reuse";
 for(unsigned i=0;i<2;i++)ssx3_player_effect_vectors_reset(&m->humans[i]->physics.effect_vectors);
 done=0;e=ssx3_player_manager_state3_physics_effects(m,&done);if(e||!done){if(!e)e=EIO;goto cleanup;}
 stage="trail producer";e=player_trail27_probe(p,s,banks);if(e)goto cleanup;
 /* Mode1 is a declared component input: planes publish the real Physics
  * vectors and quad, streamer writes the posed ring, boost writes edges. */
 stage="boost planes streamer";
 p->surface_normal[0]=p->surface_normal[1]=p->surface_normal[3]=0.0f;p->surface_normal[2]=1.0f;
 memcpy(p->surface_contact_position,p->motion.position,sizeof p->surface_contact_position);
 p->physics.mode=1;p->air_stream_intensity=1.0f;p->effect_intensity_354=1.0f;
 p->velocity[0]=1000.0f;p->velocity[1]=p->velocity[2]=p->velocity[3]=0.0f;
 ssx3_player_effect_vectors_reset(&p->physics.effect_vectors);
 e=ssx3_player_air_planes_update(&p->physics.effects.planes,p,&s->effects->air);
 if(e)goto cleanup;
 if(p->physics.effects.planes.count<1||!p->physics.effect_vectors.second_enabled||p->physics.effect_vectors.count!=1){e=EIO;goto cleanup;}
 int before=p->physics.effects.air.cursor;
 e=ssx3_player_air_update(&p->physics.effects.air,p,(int32_t)m->tick,&s->effects->air);if(e)goto cleanup;
 if((m->tick&1u)==0&&p->physics.effects.air.cursor==(int32_t)before){e=EIO;goto cleanup;}
 /* Fresh flags-0 ribbon: Source pose writer publishes exactly one slot on
  * first update; no initial allocation contents are treated as data. */
 struct ssx3_player_speed_boost fresh={0};
 e=ssx3_player_speed_boost_construct(&fresh,p);
 if(!e)e=ssx3_player_speed_boost_update(&fresh,p,&s->effects->boost,w,&s->module->process->player);
 if(!e){unsigned published=0;for(unsigned i=0;i<20;i++)published+=fresh.ribbon_written[i]!=0;
  if(published!=1)e=EIO;else e=ssx3_player_speed_boost_ribbon_admit(&fresh);}
 ssx3_player_speed_boost_close(&fresh);if(e)goto cleanup;
 e=ssx3_player_speed_boost_update(&p->physics.effects.boost,p,&s->effects->boost,w,&s->module->process->player);if(e)goto cleanup;
 if(p->physics.effects.boost.length<=0||p->physics.effects.boost.edge_count<1||p->physics.effects.boost.ribbon_count<1){e=EIO;goto cleanup;}
 /* The original ring reads newest to oldest; each retained entry must have
  * an actual pose writer, including after wrap and real reset/reuse. */
 e=ssx3_player_speed_boost_ribbon_admit(&p->physics.effects.boost);if(e)goto cleanup;
 for(unsigned i=0;i<20;i++){
  e=ssx3_player_speed_boost_update(&p->physics.effects.boost,p,&s->effects->boost,w,&s->module->process->player);if(e)goto cleanup;
 }
 e=ssx3_player_speed_boost_ribbon_admit(&p->physics.effects.boost);if(e)goto cleanup;
 for(unsigned i=0;i<20;i++){
  if(!p->physics.effects.boost.ribbon_written[i]){e=EIO;goto cleanup;}
  for(unsigned j=0;j<4;j++)if(!isfinite(p->physics.effects.boost.ribbon[i].first[j])||
    !isfinite(p->physics.effects.boost.ribbon[i].second[j])){e=EDOM;goto cleanup;}
 }
 for(int i=0;i<p->physics.effects.boost.edge_count;i++){
  const struct ssx3_player_speed_boost_edge *edge=&p->physics.effects.boost.edges[(p->physics.effects.boost.edge_cursor+i)%30];
  for(unsigned j=0;j<3;j++)if(!isfinite(edge->first[j])||!isfinite(edge->second[j])){e=EDOM;goto cleanup;}
 }
 ssx3_player_speed_boost_reset(&p->physics.effects.boost,p);
 e=ssx3_player_speed_boost_update(&p->physics.effects.boost,p,&s->effects->boost,w,&s->module->process->player);if(e)goto cleanup;
 e=ssx3_player_speed_boost_ribbon_admit(&p->physics.effects.boost);if(e)goto cleanup;
 /* Produce wake history using the real native advance and emit operations,
  * then exercise the real spray child with authored surface rows. */
 stage="wake history";struct ssx3_player_board_wake *wake=&p->physics.effects.board_wake;
 e=ssx3_player_board_wake_advance(wake,s->effects->wake.phase_rate_1820,s->effects->wake.scroll_e4,
  w->player_effects.records[p->selection_index].color);if(e)goto cleanup;
 e=ssx3_player_board_wake_emit(wake,&w->particle_inputs.noise,s->effects->wake.noise_scale_181c,
  w->zero_vector,w->zero_vector,p->velocity,p->surface_normal,p->motion.position,s->effects->wake.age_scale_1818);if(e)goto cleanup;
 if(wake->used<=0){e=EIO;goto cleanup;}
 for(int i=0;i<wake->tracks;i++)for(unsigned j=0;j<3;j++)
  if(!isfinite(wake->lines[wake->cursor].offsets[i][j])){e=EDOM;goto cleanup;}
 struct ssx3_player_spray *spray=&p->physics.effects.spray;
 int impact_row=-1,plume_row=-1,wake_row=-1,slip_row=-1,rise_row=-1,scatter_row=-1;
 for(int i=0;i<SSX3_SURFACE_PROPERTY_COUNT;i++){
  const struct ssx3_surface_properties *row=&s->surfaces->rows[i];
  if(row->word60&&(impact_row<0||(!s->surfaces->rows[impact_row].word64&&row->word64)))impact_row=i;
  if(plume_row<0&&row->word58)plume_row=i;
  if(wake_row<0&&row->word78&&(row->parameter70>0.01f||row->parameter74>0.01f))wake_row=i;
  if(slip_row<0&&row->word50)slip_row=i;
  if(rise_row<0&&row->parameter5c>=0.01f)rise_row=i;
  if(scatter_row<0&&row->parameter6c>0.0f)scatter_row=i;
 }
 if(impact_row<0||plume_row<0||wake_row<0||slip_row<0||rise_row<0||scatter_row<0){e=ENODATA;goto cleanup;}
 p->physics.mode=0;p->surface_material_index=impact_row;p->animation_state_398=0;
 p->velocity[0]=2500.0f;p->velocity[1]=p->velocity[2]=p->velocity[3]=0;
 p->surface_lateral[0]=1.0f;p->surface_lateral[1]=p->surface_lateral[2]=p->surface_lateral[3]=0;
 p->channels[SSX3_PLAYER_BEND_260].current=1.0f;
 p->channels[SSX3_PLAYER_BEND_284].current=0.0f;p->channels[SSX3_PLAYER_WAKE_2E4].current=0.0f;
 e=ssx3_player_spray_prepare(spray,p,s->renderer,s->surfaces);if(e)goto cleanup;
 float impact_point[4];memcpy(impact_point,p->motion.position,sizeof impact_point);impact_point[0]+=1000.0f;
 int accepted=0;e=ssx3_player_spray_impact(spray,p,impact_point,p->surface_normal,2000.0f,impact_row,0,&accepted);
 if(e||!accepted){if(!e)e=EIO;goto cleanup;}
 const struct ssx3_surface_properties *surface=&s->surfaces->rows[impact_row];
 uint32_t before_rng=w->particle_inputs.lcg_state;
 stage="spray impact writers1/2";e=ssx3_player_spray_writer12(spray,p,surface,w,&s->module->process->player);if(e)goto cleanup;
 if(!spray->emitter[1].base->active_entries||!spray->emitter[2].base->active_entries||w->particle_inputs.lcg_state==before_rng){e=EIO;goto cleanup;}
 stage="spray writer0";p->surface_material_index=plume_row;surface=&s->surfaces->rows[plume_row];
 e=ssx3_player_spray_prepare(spray,p,s->renderer,s->surfaces);if(e)goto cleanup;
 e=ssx3_player_spray_writer0(spray,p,surface,w);if(e)goto cleanup;
 if(!spray->emitter[0].base->active_entries){e=EIO;goto cleanup;}
 stage="spray writers5/6";p->surface_material_index=impact_row;surface=&s->surfaces->rows[impact_row];
 e=ssx3_player_spray_prepare(spray,p,s->renderer,s->surfaces);if(e)goto cleanup;
 e=ssx3_player_spray_writer56(spray,p,surface,w,&s->module->splash,&s->effects->splash,&s->effects->spray);if(e)goto cleanup;
 if(!spray->emitter[5].base->active_entries&&!spray->emitter[6].base->active_entries){e=EIO;goto cleanup;}
 stage="spray writer9";e=ssx3_player_spray_writer9(spray,p,&s->effects->spray);if(e)goto cleanup;
 if(!spray->emitter[9].base->active_entries){e=EIO;goto cleanup;}
 before_rng=w->particle_inputs.lcg_state;
 stage="spray writer7";p->surface_material_index=slip_row;surface=&s->surfaces->rows[slip_row];
 e=ssx3_player_spray_prepare(spray,p,s->renderer,s->surfaces);if(e)goto cleanup;
 e=ssx3_player_spray_writer7(spray,p,surface,w,&s->module->process->player,&s->effects->spray);if(e)goto cleanup;
 if(!spray->emitter[7].base->active_entries||w->particle_inputs.lcg_state==before_rng){e=EIO;goto cleanup;}
 /* Reset is the actual 143440 producer: clears the impact maximum, then
  * 141260 takes the steering path and consumes the just-written wake line. */
 stage="spray wake history writers1/2";p->surface_material_index=wake_row;surface=&s->surfaces->rows[wake_row];
 e=ssx3_player_spray_reset(spray,&s->effects->spray,s->renderer,p);if(e)goto cleanup;
 e=ssx3_player_spray_prepare(spray,p,s->renderer,s->surfaces);if(e)goto cleanup;
 before_rng=w->particle_inputs.lcg_state;
 e=ssx3_player_spray_writer12(spray,p,surface,w,&s->module->process->player);if(e)goto cleanup;
 if(w->particle_inputs.lcg_state==before_rng){e=EIO;goto cleanup;}
 /* Authored emitter-3 material has an actual probability gate: consume real
  * RNG on bounded successive updates rather than setting the stream. */
 stage="spray writer3";p->surface_material_index=scatter_row;surface=&s->surfaces->rows[scatter_row];
 e=ssx3_player_spray_prepare(spray,p,s->renderer,s->surfaces);if(e)goto cleanup;
 for(unsigned i=0;i<64&&!spray->emitter[3].base->active_entries;i++){
  e=ssx3_player_spray_writer3(spray,p,surface,w,&s->module->process->player);if(e)goto cleanup;
 }
 if(!spray->emitter[3].base->active_entries){e=EIO;goto cleanup;}
 /* Writer8 first accumulates from the authored surface, then genuinely
  * decays and emits after a mode transition. */
 stage="spray writer8";p->surface_material_index=rise_row;surface=&s->surfaces->rows[rise_row];
 e=ssx3_player_spray_prepare(spray,p,s->renderer,s->surfaces);if(e)goto cleanup;
 for(unsigned i=0;i<3;i++){e=ssx3_player_spray_writer8(spray,p,surface,w);if(e)goto cleanup;}
 p->physics.mode=1;e=ssx3_player_spray_prepare(spray,p,s->renderer,s->surfaces);if(e)goto cleanup;
 e=ssx3_player_spray_writer8(spray,p,surface,w);if(e)goto cleanup;
 if(!spray->emitter[8].base->active_entries){e=EIO;goto cleanup;}
 /* Writer4 obtains its weather and animation from the live scene. Multiple
  * source updates advance the timer and RNG without assigning their state. */
 stage="spray writer4";p->velocity[0]=500.0f;e=ssx3_player_spray_prepare(spray,p,s->renderer,s->surfaces);if(e)goto cleanup;
 for(unsigned i=0;i<120&&!spray->emitter[4].base->active_entries;i++){
  e=ssx3_player_spray_writer4(spray,p,s->animations,w,&s->effects->spray);if(e)goto cleanup;
 }
 if(!spray->emitter[4].base->active_entries){e=EIO;goto cleanup;}
cleanup:
 if(e)fprintf(stderr,"effects27 probe: %s: %d\n",stage,e);
 if(m->state3_physics_effects.active){int ignored=ssx3_player_manager_state3_physics_effects_abort(m);(void)ignored;}
 p->physics.mode=mode;p->surface_material_index=material;p->animation_state_398=anim_state;p->effect_intensity_354=intensity;p->air_stream_intensity=air;
 memcpy(p->velocity,velocity,sizeof velocity);memcpy(p->surface_lateral,lateral,sizeof lateral);
 memcpy(p->surface_normal,normal,sizeof normal);memcpy(p->surface_contact_position,contact,sizeof contact);
 p->channels[SSX3_PLAYER_BEND_260].current=bend;p->channels[SSX3_PLAYER_BEND_284].current=turn;
 p->channels[SSX3_PLAYER_WAKE_2E4].current=wake_bend;return e;
}
