#include "frontend/menu_animation_owner.h"
#include "player/player_animation_ops.h"
#include "player/player_transform.h"
#include <errno.h>
#include <string.h>

/* 20DB90: compose the supplied adjustment with every live animation node,
 * in the original list and insertion order. The process origin is the real
 * 37E0C0 vector, borrowed for the duration of the operation. */
int ssx3_player_script_animation_transform(struct ssx3_menu_animation_owner *owner,
 const float adjustment[8],const float origin[4])
{
 if(!owner||!owner->lists||!adjustment||!origin)return EINVAL;
 for(unsigned list=0;list<6;list++){
  for(struct ssx3_menu_animation_node *node=owner->lists[list].head;node;node=node->next){
   float result[8];
   ssx3_player_transform_multiply(result,adjustment,node->transform,origin);
   memcpy(node->transform,result,sizeof result);
  }
 }
 return 0;
}

/* 20EA60: set the live time of the specified animation node channel and
 * publish its original change byte for the animation consumer. */
int ssx3_player_script_animation_time(struct ssx3_menu_animation_node *node,
 unsigned channel,float time)
{
 if(!node||channel>=3)return EINVAL;
 node->channel[channel].time=time;
 node->changed=1;
 return 0;
}

#include "player/animation_process.h"
#include "frontend/menu_animation_install.h"
#include "services/renderer_numeric.h"

/* 20E140 with the actual F6400 packed clip selector. The authored 1B0
 * selection supplies its live process metadata; the clip itself is from the
 * script's admitted animation bank, not the global selection-name table. */
int ssx3_player_script_animation_install(struct ssx3_animation_process *process,
 struct ssx3_menu_animation_owner *owner,uint32_t selection,uint32_t selector,
 float fade,const float identity[8])
{
 if(!process||!process->registry||!owner||!identity||selection>=SSX3_ANIMATION_SELECTION_COUNT)return EINVAL;
 const struct ssx3_animation_game_metadata *m=&process->metadata[selection];
 if(m->list>=6)return ERANGE;
 if(ssx3_native_original_compare_f32(fade,0.0f)==SSX3_NUM_LESS)fade=m->default_fade;
 struct ssx3_menu_animation_catalog_entry entry={m->update_kind,m->completion_kind,m->first_transition,m->fade_out};
 static const int32_t priority[6]={3,2,1,0,0,0};
 enum ssx3_menu_animation_install_result r=ssx3_menu_animation_install(owner,m->list,selection,
  selector,1,fade,priority[m->list],&entry,process->registry,identity);
 if(r==SSX3_MENU_ANIMATION_INSTALL_NO_MEMORY)return ENOMEM;
 if(r!=SSX3_MENU_ANIMATION_INSTALL_OK)return EINVAL;
 owner->current[m->list]=selection;
 return 0;
}

/* 20E280: rotate the current animation-node transforms by the authored
 * negative angle about the actual process axis. The process origin is also
 * the translation of the constructed adjustment transform. */
int ssx3_player_script_animation_turn(struct ssx3_menu_animation_owner *owner,
 float angle,const float axis[4],const float origin[4])
{
 if(!axis||!origin)return EINVAL;
 float sine,cosine,adjustment[8];
 float half=ssx3_native_original_mul_f32(ssx3_native_original_negate_f32(angle),0.5f);
 if(!ssx3_native_original_sincos_f32(half,&cosine,&sine))return EDOM;
 memcpy(adjustment,origin,4*sizeof(float));
 for(unsigned i=0;i<3;i++)adjustment[4+i]=ssx3_native_original_mul_f32(axis[i],sine);
 adjustment[7]=cosine;
 return ssx3_player_script_animation_transform(owner,adjustment,origin);
}

int ssx3_player_animation_future_turn(struct ssx3_menu_animation_owner *owner,float angle,
 const float axis[4],const float origin[4])
{
 if(!owner||!axis||!origin)return EINVAL;
 memcpy(owner->transform,origin,4*sizeof(float));
 float cosine,sine;
 float half=ssx3_native_original_mul_f32(ssx3_native_original_negate_f32(angle),0.5f);
 if(!ssx3_native_original_sincos_f32(half,&cosine,&sine))return EDOM;
 for(unsigned i=0;i<3;i++)owner->transform[4+i]=ssx3_native_original_mul_f32(axis[i],sine);
 owner->transform[7]=cosine;return 0;
}
