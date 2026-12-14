#include "scripts/player_script_visibility.h"
#include "scripts/player_script.h"
#include "player/player_owner.h"
#include "frontend/menu_animation_owner.h"
#include "frontend/menu_scene_lifetime.h"
#include <errno.h>
/* 25565..255B9: consume the real channel-two modifier, and update the
 * actual scene group before changing its active/new event bits. */
int ssx3_player_script_consume_visibility(struct ssx3_player_script *o)
{
 if(!o||!o->player||!o->player->scene_lifetime||!o->player->load_prefix.animation.animation)return EINVAL;
 struct ssx3_menu_animation_owner *animation=o->player->load_prefix.animation.animation;
 if(!animation->lists)return ENODATA;
 struct ssx3_menu_animation_node *node=animation->lists[2].head;if(!node)return ENODATA;
 uint64_t bit=0;
 if((node->event_active&node->event_new&UINT64_C(1))!=0)bit=UINT64_C(1);
 else if((node->event_active&node->event_new&UINT64_C(2))!=0)bit=UINT64_C(2);
 if(!bit)return 0;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(o->player->scene_lifetime);
 if(!scene)return ENODATA;
 int error=ssx3_player_script_scene_group(scene,11,0,bit==1);if(error)return error;
 node->event_new|=node->event_active&bit;node->event_active&=~bit;
 return 0;
}
