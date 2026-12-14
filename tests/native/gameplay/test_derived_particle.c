/* Continuation under the existing real character/renderer owners. The caller
 * supplies the actual scheduler interval and invokes this only after the
 * real preset and pose owners exist. Update inputs are explicit component inputs. */
#include "frontend/scenes/game_derived_particle.h"
#include "frontend/scenes/particles.h"
#include "frontend/startup/owner.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include "scene/spatial/view_matrix_stack.h"
#include "services/game/game_camera.h"
#include "rendering/commands/command_banks.h"
#include "player/presentation/animated_variant_pool.h"
#include <errno.h>
#include <string.h>

int ssx3_test_derived_particle(struct ssx3_native_first_state *s,
 struct ssx3_renderer_process *render,float elapsed)
{
 if(!s||!s->process||!render||!s->process->renderer||!s->process->renderer_owner)return EINVAL;
 struct ssx3_renderer *r=s->process->renderer;
 struct ssx3_command_banks *banks=&s->process->renderer_owner->commands;
 if(!r->owner||!r->owner->world||!r->globals||!r->effect_assets||r->globals->animated_tracks_disabled)return EINVAL;
 struct ssx3_render_world *world=r->owner->world;
 const struct ssx3_menu_particle_preset *preset=NULL;
 /* Select an actual loaded preset whose actual texture is published. */
 for(unsigned i=0;i<20;i++){
  const struct ssx3_menu_particle_preset *p=ssx3_menu_particle_manager_preset(&world->menu_particles,i);
  /* Negative duration is the authored continuous-emission sentinel; the real
   * configure operation derives its track duration from the phase interval. */
  if(!p||p->curve.texture_frame_count!=1||p->curve.samples_per_track<=0||
     p->curve.raster_mode<0||p->curve.raster_mode>=7)continue;
  int32_t t=p->curve.texture_selector_base;
  if(t>=0&&t<SSX3_EFFECT_ASSET_COUNT&&r->effect_assets->selectors[t]>=0){preset=p;break;}
 }
 if(!preset)return ENODATA;
 const float *first=s->actors[0].current_transform;
 const float *second=s->actors[0].current_transform+4;
 const float *third=world->menu_lighting_tint_argb;
 struct ssx3_game_derived_particle embedded={0},bss={0},*heap=NULL;
 struct ssx3_animated_points_variant_command *queued=NULL;
 float snapshot[3][4];
 int error=ssx3_game_derived_particle_open_static(&bss);
 if(!error&&bss.base->curve.random_cursor!=0)error=EIO;
 if(!error)error=ssx3_game_derived_particle_open(&embedded);
 if(!error)error=ssx3_game_derived_particle_create(&heap);
 if(error)goto done;
 float selector;memcpy(&selector,&embedded.base->curve.random_cursor,sizeof selector);
 if(!ssx3_menu_particle_effect_configure(embedded.base,&preset->curve,selector,
    world->identity_matrix,world->zero_vector,&r->globals->default_state,&world->random)||
    !ssx3_menu_particle_effect_reset_tracks(embedded.base,world->zero_vector)){error=EIO;goto done;}
 int32_t old=embedded.base->track_cursor;
 error=ssx3_game_derived_particle_update(&embedded,first,second,third,1,elapsed);
 if(error)goto done;
 if(memcmp(embedded.extra_track[old],third,4*sizeof(float))||!embedded.base->active_entries){error=EIO;goto done;}
 /* Use the real camera and state scope used by the frontend draw caller. */
 struct ssx3_camera_state *camera=r->camera;
 if(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3||!ssx3_renderer_state_scope_available(r)){error=EBUSY;goto done;}
 memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
 if(!ssx3_renderer_view_stack_push(r,&render->view)){ssx3_renderer_pop_camera(r);error=EBUSY;goto done;}
 if(!ssx3_native_game_camera_apply(&s->camera,r,&render->view))error=EIO;
 static const uint32_t source_modes[]={7,5,9,1,1,1,UINT32_MAX};
 const struct ssx3_menu_particle_modes modes={source_modes,sizeof source_modes/sizeof *source_modes};
 unsigned bank=(unsigned)(r->frame_number%2);size_t before=banks->bank[bank].used;
 queued=r->animated_points_variant_cursor;
 if(!error)error=ssx3_game_derived_particle_draw(&embedded,0,r,banks,&modes);
 if(!ssx3_renderer_view_stack_pop(r,&render->view)&&!error)error=EIO;
 ssx3_renderer_pop_camera(r);
 if(error)goto done;
 if(!queued||r->animated_points_variant_cursor==queued||banks->bank[bank].used<=before||queued->track_variant!=1||!queued->tracks){error=EIO;goto done;}
 for(unsigned i=0;i<3;i++)memcpy(snapshot[i],queued->tracks->three_tracks[i][0],sizeof snapshot[i]);
 /* Reconfiguration and embedded destruction occur while the real queued
  * command retains its own track snapshot. */
 if(!ssx3_menu_particle_effect_configure(embedded.base,&preset->curve,selector,
    world->identity_matrix,world->zero_vector,&r->globals->default_state,&world->random)){error=EIO;goto done;}
 error=ssx3_game_derived_particle_close(&embedded);if(error)goto done;
 for(unsigned i=0;i<3;i++)if(memcmp(snapshot[i],queued->tracks->three_tracks[i][0],sizeof snapshot[i])){error=EIO;goto done;}
 for(unsigned i=0;i<2;i++){
  ssx3_native_renderer_frame(r,banks);
  if(ssx3_renderer_has_error(r)){error=r->native_error?r->native_error:EIO;break;}
 }
done:
 {int e=ssx3_game_derived_particle_destroy(&heap);if(!error)error=e;
  e=ssx3_game_derived_particle_close(&embedded);if(!error)error=e;
  e=ssx3_game_derived_particle_close(&bss);if(!error)error=e;}
 return error;
}
