#include "player/player_initial_animation.h"
#include "player/animation_process.h"
#include "frontend/menu_animation_evaluate.h"
#include "frontend/menu_animation_owner.h"
#include "frontend/menu_animation_select.h"
#include "services/renderer_numeric.h"
#include <errno.h>

int ssx3_player_initial_animation_duration(struct ssx3_player_initial_animation *owner,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,uint32_t mask,uint32_t selection,float *duration)
{
 if(!owner||!owner->player||!owner->animation||!process||!catalog||!random||!duration)return EINVAL;
 uint32_t resolved;enum ssx3_menu_animation_select_result selected=ssx3_menu_animation_select(catalog,selection,mask,random,&resolved);
 if(selected==SSX3_MENU_ANIMATION_DIVIDE_BY_ZERO)return EDOM;
 if(selected!=SSX3_MENU_ANIMATION_SELECTED)return EINVAL;
 if(resolved==0x207u){*duration=0.0f;return 0;}
 if(resolved>=SSX3_ANIMATION_NAME_COUNT||!process->registry)return ENODATA;
 const struct ssx3_animation_registry *registry=process->registry;
 int e=ssx3_animation_registry_enter(registry);if(e)return e;
 uint32_t selector=process->selector[resolved];unsigned bank=selector&255u;size_t clip=selector>>8;
 if(bank>=255||!registry->bank[bank]||clip>=registry->bank[bank]->clip_count)e=ENODATA;
 else{
  int32_t frames=(int32_t)registry->bank[bank]->clips[clip].frame_count-1;
  *duration=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32(frames),0x1.111112p-5f);
 }
 int leave=ssx3_animation_registry_leave(registry);return e?e:leave;
}

int ssx3_player_initial_animation_construct(struct ssx3_player_initial_animation *owner,
 struct ssx3_player *player,struct ssx3_menu_mesh_scene *scene,const float identity[8])
{
 if(!owner||!player||!scene||!identity||owner->animation)return EINVAL;
 /* 20110 -> 20DAD0, then 288D0 binds the actual Player scene. */
 if(!ssx3_menu_animation_owner_create(&owner->animation,scene,identity))return ENOMEM;
 owner->player=player;
 return 0;
}
int ssx3_player_initial_animation_select_restart(struct ssx3_player_initial_animation *owner,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,uint32_t player_selection_mask,uint32_t selection,uint8_t restart,const float identity[8])
{
 if(!owner||!owner->player||!owner->animation||!process||!catalog||!random||!identity)return EINVAL;
 enum ssx3_menu_animation_select_result selected=ssx3_menu_animation_select(
  catalog,selection,player_selection_mask,random,&owner->selected);
 if(selected==SSX3_MENU_ANIMATION_DIVIDE_BY_ZERO)return EDOM;
 if(selected!=SSX3_MENU_ANIMATION_SELECTED)return EINVAL;
 if(!ssx3_animation_process_apply(process,owner->animation,selection,owner->selected,
                                  restart,-1.0f,identity,&owner->result))return EIO;
 return 0;
}
int ssx3_player_initial_animation_select(struct ssx3_player_initial_animation *owner,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,uint32_t mask,uint32_t selection,const float identity[8])
{return ssx3_player_initial_animation_select_restart(owner,process,catalog,random,mask,selection,0,identity);}
int ssx3_player_initial_animation_apply(struct ssx3_player_initial_animation *owner,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,uint32_t player_selection_mask,const float identity[8])
{
 int error=ssx3_player_initial_animation_select(owner,process,catalog,random,player_selection_mask,5,identity);
 if(error)return error;
 enum ssx3_menu_animation_eval_result evaluated=ssx3_menu_animation_evaluate(owner->animation);
 return ssx3_menu_animation_eval_error(owner->animation,evaluated,EIO,EIO);
}
void ssx3_player_initial_animation_close(struct ssx3_player_initial_animation *owner)
{
 if(!owner)return;
 ssx3_menu_animation_owner_destroy(&owner->animation);
 owner->player=NULL;
}
