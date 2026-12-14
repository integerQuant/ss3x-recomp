#include "player/effects/spark.h"
#include "player/effects/effects.h"
#include "physics/world/surface_properties.h"
#include "rendering/renderer/owner.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "frontend/scenes/particles.h"

static uint32_t spark26_next(uint32_t x,int alternate)
{
 return ((alternate?x*UINT32_C(0x1e29d5)+UINT32_C(0x43a4):
  x*UINT32_C(0x18fcd)-UINT32_C(0x16af84))&UINT32_C(0x7fffff))|UINT32_C(0x3f800000);
}

/* Physics velocity/mode/material and debug tuning below are declared component
 * inputs. Scene poses, surfaces, clocks, RNG and effect allocations are real. */
static int player_spark26_probe(struct ssx3_player *p,
 const struct ssx3_player_reset_services *s,struct ssx3_command_banks *banks)
{
 (void)banks;
 if(!p||!s||!s->module||!s->module->process||!s->module->process->frontend||
    !s->module->process->frontend->game_loop||!s->renderer||!s->renderer->owner||
    !s->renderer->owner->world||!s->effects||!s->surfaces||!s->surfaces->rows)return EINVAL;
 struct ssx3_render_world *w=s->renderer->owner->world;
 const struct ssx3_native_game_loop *loop=s->module->process->frontend->game_loop;
 struct ssx3_player_spark *spark=&p->physics.effects.spark;
 struct ssx3_player_spark_tuning tuning=s->effects->spark;
 tuning.force_color_190=tuning.force_color_194=0;
 if(!spark->board_spark||!spark->emitter||!spark->emitter->base||loop->frequency<=0)return ENODATA;
 int surface=-1,palette_surface=-1;
 for(int i=0;i<SSX3_SURFACE_PROPERTY_COUNT;i++)
  if(i!=9&&s->surfaces->rows[i].word8c&&!s->surfaces->rows[i].word88){surface=i;break;}
 for(int i=0;i<SSX3_SURFACE_PROPERTY_COUNT;i++)
  if(i!=9&&s->surfaces->rows[i].word88&&!s->surfaces->rows[i].word8c){palette_surface=i;break;}
 if(surface<0||palette_surface<0||!spark->emitter_data)return ENODATA;
 int32_t saved_material=p->surface_material_index,saved_mode=p->physics.mode;
 float saved_velocity[4];memcpy(saved_velocity,p->velocity,sizeof saved_velocity);
 float saved_intensity=p->effect_intensity_35c;
 uint8_t saved_enabled=spark->enabled;
 float saved_phase=spark->emitter_data->phase_center;
 int32_t original_tracks=spark->emitter->base->track_count;
 int e=0;
 struct ssx3_player_spark fresh={0};
 /* An independent real idle child must roll over through the real loop
  * frequency/RNG without enabling a draw. Then retire its actual owner. */
 e=ssx3_player_spark_construct(&fresh,&tuning,s->renderer);
 if(!e){
  p->surface_material_index=surface;p->physics.mode=3;
  memset(p->velocity,0,sizeof p->velocity);
  uint32_t initial_cursor=fresh.board_spark->random_cursor;
  for(unsigned i=0;i<10000&&fresh.board_spark->random_cursor==initial_cursor;i++){
   e=ssx3_player_spark_update(&fresh,p,&tuning,w,loop,s->surfaces,&w->player_effects);if(e)break;
  }
  if(!e&&(fresh.board_spark->random_cursor==initial_cursor||fresh.flags[0]||fresh.flags[1]||fresh.flags[2]))e=EIO;
 }
 {int close=ssx3_player_spark_close(&fresh);if(!e&&close)e=close;}
 if(!e)e=ssx3_player_spark_construct(&fresh,&tuning,s->renderer);
 if(!e)e=ssx3_player_spark_reset(&fresh,s->renderer);
 {int close=ssx3_player_spark_close(&fresh);if(!e&&close)e=close;}
 if(e)goto restore;
 /* A high-speed live-board update, before first rollover, is the real writer. */
 if(spark->flags[0]){e=EIO;goto restore;}
 p->surface_material_index=surface;p->physics.mode=3;p->effect_intensity_35c=0;
 p->velocity[0]=1000;p->velocity[1]=p->velocity[2]=p->velocity[3]=0;
 /* Declared mutable preset input exercises real track replacement. */
 spark->emitter_data->phase_center=saved_phase+1.0f;spark->enabled=1;
 e=ssx3_player_spark_update(spark,p,&tuning,w,loop,s->surfaces,&w->player_effects);
 if(e)goto restore;
 if(!spark->enabled||!spark->flags[0]||spark->flags[1]||spark->flags[2]||
    !spark->emitter->base->first_track||
    !spark->emitter->extra_track||spark->emitter->base->track_count==original_tracks){e=EIO;goto restore;}
 spark->emitter_data->phase_center=saved_phase;
 e=ssx3_player_spark_update(spark,p,&tuning,w,loop,s->surfaces,&w->player_effects);
 if(e)goto restore;
 if(spark->emitter->base->track_count!=original_tracks){e=EIO;goto restore;}
 spark->enabled=0;
 if(spark->board_spark->color_origin[0]!=77.0f||spark->board_spark->color_origin[1]!=77.0f||
    spark->board_spark->color_origin[2]!=255.0f||spark->board_spark->color_origin[3]!=153.0f||
    spark->board_spark->motion_variation[0][0]<399.0f||spark->board_spark->motion_variation[0][0]>401.0f){e=EIO;goto restore;}
 uint32_t cursor=spark->board_spark->random_cursor;
 for(unsigned i=0;i<10000&&cursor==spark->board_spark->random_cursor;i++){
  e=ssx3_player_spark_update(spark,p,&tuning,w,loop,s->surfaces,&w->player_effects);
  if(e)goto restore;
 }
 if(cursor==spark->board_spark->random_cursor){e=EIO;goto restore;}
 /* Reached intensity and explicit debug inputs select the other authored color. */
 p->effect_intensity_35c=1;
 e=ssx3_player_spark_update(spark,p,&tuning,w,loop,s->surfaces,&w->player_effects);
 if(e)goto restore;
 float color[4];memcpy(color,spark->board_spark->color_origin,sizeof color);
 if(color[0]!=255.0f||color[1]!=0.0f||color[2]!=255.0f||color[3]!=153.0f){e=EIO;goto restore;}
 p->effect_intensity_35c=0;tuning.force_color_190=1;
 e=ssx3_player_spark_update(spark,p,&tuning,w,loop,s->surfaces,&w->player_effects);
 if(e)goto restore;
 if(memcmp(color,spark->board_spark->color_origin,sizeof color)){e=EIO;goto restore;}
 tuning.force_color_190=0;tuning.force_color_194=1;
 e=ssx3_player_spark_update(spark,p,&tuning,w,loop,s->surfaces,&w->player_effects);
 if(e)goto restore;
 if(memcmp(color,spark->board_spark->color_origin,sizeof color)){e=EIO;goto restore;}
 tuning.force_color_194=0;
 /* Material 9 invokes the actual emitter and consumes two LCG draws per
  * update. Track activation must occur without a synthetic completion. */
 p->surface_material_index=9;p->physics.mode=3;
 for(unsigned i=0;i<10000;i++){
  uint32_t before=w->particle_inputs.lcg_state;
  int32_t old_cursor=spark->emitter->base->track_cursor;
  e=ssx3_player_spark_update(spark,p,&tuning,w,loop,s->surfaces,&w->player_effects);
  if(e)goto restore;
  const float *written=spark->emitter->extra_track[old_cursor];
  if(written[0]!=0x1.b98c7ep-3f||written[1]!=0x1.70a3d8p-3f||
     written[2]!=0x1.189374p-3f||written[3]!=1.0f){e=EIO;goto restore;}
  if(!spark->flags[2]||w->particle_inputs.lcg_state!=spark26_next(spark26_next(before,0),0)){e=EIO;goto restore;}
  if(spark->emitter->base->active_entries)break;
 }
 if(!spark->emitter->base->active_entries){e=EIO;goto restore;}
 /* A distinct real word88 material uses the selected process lighting
  * palette, rather than material9's fixed color, and consumes two draws. */
 p->surface_material_index=palette_surface;p->physics.mode=4;
 if(p->selection_index<0||p->selection_index>=8){e=EIO;goto restore;}
 {
  uint32_t before=w->particle_inputs.lcg_state;
  int32_t old_cursor=spark->emitter->base->track_cursor;
  e=ssx3_player_spark_update(spark,p,&tuning,w,loop,s->surfaces,&w->player_effects);
  if(e)goto restore;
  const float *written=spark->emitter->extra_track[old_cursor];
  const float *argb=w->player_effects.records[p->selection_index].color;
  if(!spark->flags[2]||spark->flags[0]||spark->flags[1]||
     written[0]!=ssx3_native_original_mul_f32(argb[1],2.0f)||
     written[1]!=ssx3_native_original_mul_f32(argb[2],2.0f)||
     written[2]!=ssx3_native_original_mul_f32(argb[3],2.0f)||written[3]!=1.0f||
     w->particle_inputs.lcg_state!=spark26_next(spark26_next(before,0),0)){e=EIO;goto restore;}
 }
 /* Mode4 with a genuine word8C/zero word88 row reaches the sparkle branch;
  * check the one-or-seven LCG draws and the actual published three sprites. */
 p->surface_material_index=surface;p->physics.mode=4;
 for(unsigned i=0;i<1000;i++){
  uint32_t before=w->particle_inputs.lcg_state;
  e=ssx3_player_spark_update(spark,p,&tuning,w,loop,s->surfaces,&w->player_effects);
  if(e)goto restore;
  uint32_t expected=spark26_next(before,0);
  if(spark->flags[1])for(unsigned j=0;j<3;j++)expected=spark26_next(spark26_next(expected,0),1);
  if(w->particle_inputs.lcg_state!=expected){e=EIO;goto restore;}
  if(spark->flags[1])break;
 }
 if(!spark->flags[1]){e=EIO;goto restore;}
 float retained_origin[4];memcpy(retained_origin,spark->board_spark->target_origin,sizeof retained_origin);
 uint32_t retained_cursor=spark->board_spark->random_cursor;
 e=ssx3_player_spark_reset(spark,s->renderer);
 if(!e&&(memcmp(retained_origin,spark->board_spark->target_origin,sizeof retained_origin)||retained_cursor!=spark->board_spark->random_cursor))e=EIO;
 if(!e&&ssx3_player_spark_update(NULL,p,&tuning,w,loop,s->surfaces,&w->player_effects)!=EINVAL)e=EIO;
 if(!e)fprintf(stderr,"PLAYER_SPARK26_PASS real_Human_scene idle_rollover_no_draw positive_writer rollover configuration emitter material mode4 reset independent_reuse\n");
restore:
 p->surface_material_index=saved_material;p->physics.mode=saved_mode;
 memcpy(p->velocity,saved_velocity,sizeof saved_velocity);p->effect_intensity_35c=saved_intensity;
 spark->enabled=saved_enabled;spark->emitter_data->phase_center=saved_phase;
 return e;
}
