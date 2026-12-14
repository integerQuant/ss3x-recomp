#include "rendering/scene/grid_effect_groups.h"
#include "grid/objects/dynamic_object_pool.h"
#include "scripts/world/vm.h"
#include "rendering/renderer/internal.h"
/* The selected handle is read from the actual streamed category-8 object.
 * Native 105's defaults are Source data; overrides select the real ices
 * texture and give the effect a visible radius and particle count. */
static int player_effect_groups_probe(struct player_speech_fixture *f,struct ssx3_grid_object *object,
 struct ssx3_renderer *r,struct ssx3_command_banks *banks,
 const struct ssx3_game_effect_draw_context *draw,int32_t owned[2])
{
 int e=0;const char *stage="effect texture";unsigned cycle=0;struct ssx3_world_map_value out={0};
 if(!f->game.effect_groups||!object||!r->effect_assets)return ENODATA;
 if(r->effect_assets->selectors[66]<0)e=active_draw_splash_images(f,r,owned);
 if(!e&&r->effect_assets->selectors[66]<0)e=ENODATA;
 /* The Source defaults have duration -1, phase center/width 0 and lifetime
  * 0. Their zero tail makes 1C7FD0's step zero: 1C89D0 cannot progress.
  * Supply explicit finite phase and lifetime inputs to this component probe. */
 struct ssx3_wscript_vm_argument init[7]={0};
 const unsigned slots[7]={0,5,6,7,8,49,51};
 const uint32_t values[7]={8,0x3f800000u,0x3f800000u,0x3f800000u,0x3f800000u,66,0x3f800000u};
 for(unsigned i=0;i<7;i++){init[i].slot=slots[i];init[i].value.type=(i==0||i==5)?1:2;init[i].value.value.bits=values[i];}
 if(!e){stage="native105 configure";e=ssx3_wscript_invoke_native(&f->world_scripts,105,init,7,&out);}
 ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
 struct ssx3_wscript_vm_argument change[3]={0};
 for(unsigned i=0;i<3;i++){change[i].slot=i;change[i].value.type=1;}
 change[1].value.value.bits=object->draw.lighting_subject.handle;
 unsigned bank=(unsigned)r->frame_number%2;
 for(cycle=0;cycle<2&&!e;cycle++){
  stage="native106 add streamed object";change[2].value.value.bits=0;e=ssx3_wscript_invoke_native(&f->world_scripts,106,change,3,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});
  if(!e){stage="effect frame streamed object";e=ssx3_native_gameplay_frame_effect_groups(&f->game);}
  size_t before=banks->bank[bank].used;
  if(!e){stage="six buckets and streamed effect draw";e=ssx3_native_gameplay_draw_effect_components(&f->game,draw);}
  if(!e&&banks->bank[bank].used!=before+1)e=EIO;
  if(banks->bank[bank].used>before){ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
   int submitted=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
   if(!e&&(!submitted||banks->cursor||!r->graphics->packet_count))e=EIO;
   if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank))e=EIO;}
  if(!e&&cycle==0){stage="native106 remove streamed object";change[2].value.value.bits=1;e=ssx3_wscript_invoke_native(&f->world_scripts,106,change,3,&out);
   ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
  else if(!e){stage="effect category removal";e=ssx3_grid_effect_groups_remove_category(f->game.effect_groups,(uint8_t)object->draw.lighting_subject.handle);}
  before=banks->bank[bank].used;if(!e){stage="draw after streamed removal";e=ssx3_native_gameplay_draw_effect_components(&f->game,draw);}
  if(!e&&banks->bank[bank].used!=before)e=EIO;
  if(e)break;
 }
 /* The 0x80 selector comes from the real dynamic-pool clone, not the
  * streamed resource's separate category. Its loan blocks slot reuse until
  * native106 removes the actual effect entry. */
 struct ssx3_grid_object *clone=NULL;uint32_t clone_handle=0;
 if(!e){stage="dynamic clone";e=ssx3_grid_dynamic_object_clone(f->game.dynamic_objects,object,&clone);}
 if(!e){stage="native106 add dynamic object";clone_handle=clone->draw.lighting_subject.handle;change[1].value.value.bits=clone_handle;
  change[2].value.value.bits=0;e=ssx3_wscript_invoke_native(&f->world_scripts,106,change,3,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(!e){stage="dynamic loan prevents slot release";if(ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,&f->world.spatial)!=EBUSY)e=EIO;}
 if(!e){stage="effect frame dynamic object";e=ssx3_native_gameplay_frame_effect_groups(&f->game);}
 if(!e){stage="six buckets and dynamic effect draw";size_t before=banks->bank[bank].used;e=ssx3_native_gameplay_draw_effect_components(&f->game,draw);
  if(!e&&banks->bank[bank].used!=before+1)e=EIO;
  ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
  int submitted=banks->cursor!=NULL;ssx3_command_bank_execute_before(banks,r,64);
  if(!e&&(!submitted||banks->cursor||!r->graphics->packet_count))e=EIO;
  if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank))e=EIO;
 }
 if(clone){if(!e)stage="native106 remove dynamic object";change[2].value.value.bits=1;int x=ssx3_wscript_invoke_native(&f->world_scripts,106,change,3,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});if(!e)e=x;
  x=ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,&f->world.spatial);if(x){fprintf(stderr,"EFFECT_GROUPS retained dynamic clone=%d\n",x);_Exit(1);}}
 if(!e){stage="dynamic slot reuse";e=ssx3_grid_dynamic_object_clone(f->game.dynamic_objects,object,&clone);
  if(!e&&clone->draw.lighting_subject.handle!=clone_handle)e=EIO;
  if(clone){int x=ssx3_grid_dynamic_object_release(f->game.dynamic_objects,&clone,&f->world.spatial);if(!e)e=x;}}
 /* Keep one real category entry until CAA30's component retirement at the
  * enclosing World teardown; keep its texture backing alive through that draw. */
 if(!e){stage="native106 retain streamed object";change[1].value.value.bits=object->draw.lighting_subject.handle;change[2].value.value.bits=0;
  e=ssx3_wscript_invoke_native(&f->world_scripts,106,change,3,&out);
  ssx3_world_map_value_assign(&out,&(struct ssx3_world_map_value){0});}
 if(e)fprintf(stderr,"PLAYER_EFFECT_GROUPS stage=%s cycle=%u error=%d\n",stage,cycle,e);
 if(!e)fprintf(stderr,"PLAYER_EFFECT_GROUPS native105_106_frame_draw_remove_category_reuse=1\n");
 return e;
}
