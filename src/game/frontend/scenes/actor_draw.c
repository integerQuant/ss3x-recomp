#include "frontend/scenes/actor.h"
#include "frontend/scenes/lighting.h"
#include "rendering/renderer_internal.h"
#include "rendering/renderer_owner.h"
#include "scene/mesh_hierarchy_asset.h"
#include <string.h>

static const char *actor_palette_name(int32_t type,uint8_t alternate)
{
 static const char *const names[10]={"moby","kaori","allegra","mac","zoe",
                                    "griff","elise","nate","psymon","viggo"};
 if(alternate&&(type==0||(type>6&&type<=8)))type=6;
 else if(type>=7&&type<=8)type=6;
 return (uint32_t)type<10?names[type]:"fe_map";
}
/* 1B4FF0/1B4FD0: literal lookup does not mutate a setting-name object. */
static const struct ssx3_quadratic_lighting *select_palette(
 const struct ssx3_scene_light_palette *palette,const char *name)
{
 if(!palette||palette->count<=0||!palette->entries||!palette->names)return NULL;
 int32_t i=0;
 while(i<palette->count&&strcmp(name,palette->names[i]))++i;
 return &palette->entries[i<palette->count?i:0];
}
void ssx3_menu_actor_draw(struct ssx3_menu_actor *actor,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,const struct ssx3_scene_light_palette *palette,
 const struct ssx3_menu_particle_modes *modes,int sample)
{
 if(!r)return;
 if(r->native_error)return;
 if(!actor){ssx3_renderer_native_fail(r);return;}
 if(actor->draw_flags>=0||!actor->scene||!actor->draw_visible)return;
 if(actor->stop_phase){ssx3_renderer_native_fail(r);return;}
 /* 8245D–82498: the alternate byte changes selection only for group 0;
  * groups 7 and 8 select group 6 on either branch. */
 if(!actor->lifetime||!r->owner||!r->owner->world||!r->current_draw_state||!banks){ssx3_renderer_native_fail(r);return;}
 const struct ssx3_quadratic_lighting *source=select_palette(palette,
    actor_palette_name(actor->asset_group,actor->asset_group==0?actor->alternate_palette:0));
 if(!source){ssx3_renderer_native_fail(r);return;}
 struct ssx3_quadratic_lighting lighting={0};
 ssx3_menu_lighting_accumulate(&lighting,source,1.0f,r->owner->world->menu_lighting_tint_argb);
 struct ssx3_menu_scene_lifetime *loan=actor->lifetime;
 if(!ssx3_menu_scene_lifetime_retain(loan)){ssx3_renderer_native_fail(r);return;}
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);
 /* 20A200 maps each logical group key to its sorted group index. The
  * hierarchy loader admits unique nonnegative keys, so logical zero is the
  * actual owned group with key zero. */
 if(!scene||scene!=actor->scene){ssx3_renderer_native_fail(r);goto done;}
 size_t group=0;
 while(group<scene->group_count && scene->groups[group].sort_key!=0)++group;
 if(group==scene->group_count||!scene->groups[group].hierarchy){ssx3_renderer_native_fail(r);goto done;}
 int32_t bone=ssx3_mesh_hierarchy_find_name(scene->groups[group].hierarchy,"hips");
 size_t base=scene->groups[group].first_matrix;
 if(bone<0||!scene->bone_transforms||base>scene->pose_count||(size_t)bone>=scene->pose_count-base){ssx3_renderer_native_fail(r);goto done;}
 float position[4];memcpy(position,scene->bone_transforms[base+(size_t)bone],sizeof position);
 if(!ssx3_menu_lighting_add_camera_direction(r,&lighting,position,1.0f,&r->owner->world->menu_directional_intensity)){ssx3_renderer_native_fail(r);goto done;}
 ssx3_renderer_set_mesh_lighting(r,&lighting);
 uint32_t old_priority=r->current_draw_state->sort_mode>>26;
 if(actor->draw_sort_priority>=0)
  r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&0x03ffffffu)|
    ((uint32_t)actor->draw_sort_priority<<26);
 /* Original reloads the live scene owner at the producer call. */
 if(!actor->lifetime){ssx3_renderer_native_fail(r);goto done;}
 if(sample)ssx3_menu_scene_draw_pose(actor->lifetime,r,banks,0,0,0,scene->pose_snapshot);
 else ssx3_menu_scene_draw(actor->lifetime,r,banks,0,0,0);
 if(r->native_error)goto done;
 /* +C70 is the same owner destroyed by 82390. Its native base is the
  * first member of the actual particle collection, never a second alias. */
 struct ssx3_menu_particle_collection *particles=(struct ssx3_menu_particle_collection *)actor->auxiliary_c70;
 if(sample&&particles){
  struct ssx3_menu_particle_collection local=*particles;
  struct ssx3_menu_particle_effect effects[10];
  for(unsigned i=0;i<10;i++)if(local.effect[i]){
   effects[i]=*local.effect[i];local.effect[i]=&effects[i];
  }
  ssx3_menu_particles_draw(&local,r,banks,modes);
 }else ssx3_menu_particles_draw(particles,r,banks,modes);
 if(r->native_error)goto done;
 r->current_draw_state->sort_mode=(r->current_draw_state->sort_mode&0x03ffffffu)|(old_priority<<26);
done:
 ssx3_menu_scene_lifetime_release(&loan);
}
