#include "player/animation_assets.h"
#include "player/animation_process.h"
#include "frontend/menu_animation_owner.h"
#include "frontend/menu_animation_select.h"
#include "frontend/menu_animation_update.h"
#include "player/player_owner.h"
#include "services/renderer_numeric.h"
#include <stdint.h>
#include <string.h>

struct animation_case {
 struct ssx3_menu_mesh_scene scene;
 struct ssx3_menu_animation_list lists[6];
 struct ssx3_menu_animation_owner owner;
 struct ssx3_menu_animation_node node;
 struct ssx3_menu_animation_modifier event;
};
static void animation_case_init(struct animation_case *c,struct ssx3_animation_registry *registry,unsigned id)
{
 memset(c,0,sizeof *c);c->owner.scene=&c->scene;c->owner.registry=registry;c->owner.lists=c->lists;
 c->lists[0].head=&c->node;c->lists[0].count=1;c->node.identifier=id;
 c->node.channel[0].enabled=1;c->node.channel[0].mode=1;c->node.channel[0].speed=1.0f;
 c->node.channel[0].end_time=2.0f;c->node.channel[0].weight=1.0f;c->node.transform_parameter=UINT32_C(0x3f800000);
 c->node.modifiers=&c->event;c->event.key=3;c->event.value=0.02f;
}
int ssx3_test_player_animation_timing(void)
{
 struct ssx3_animation_registry registry={0};
 struct ssx3_animation_clip clip={.name_id=1,.segments_per_group=1,.frame_count=31,.frames_per_segment=2};
 struct ssx3_animation_bank bank={.clips=&clip,.clip_count=1};
 struct ssx3_animation_process process={0};struct ssx3_menu_animation_catalog catalog={0};
 struct ssx3_game_random random={0};struct ssx3_player player={0};
 struct animation_case legacy,timed,high,absolute;
 const float identity[8]={0,0,0,1,0,0,0,1};int ok=0;
 if(!ssx3_native_numeric_thread_init()||ssx3_animation_registry_open(&registry))return 0;
 registry.bank[0]=&bank;process.registry=&registry;process.metadata[2].update_kind=11;
 animation_case_init(&legacy,&registry,1);animation_case_init(&timed,&registry,1);
 animation_case_init(&high,&registry,1);animation_case_init(&absolute,&registry,2);
 if(ssx3_player_animation_update(&legacy.owner,&process,&catalog,&random,0,0,1.0f,identity,&player))goto done;
 if(ssx3_player_animation_update_timed(&timed.owner,&process,&catalog,&random,0,0,1.0f,0x1.111112p-6f,identity,&player))goto done;
 if(memcmp(&legacy.node.channel,&timed.node.channel,sizeof legacy.node.channel)||legacy.node.event_active!=timed.node.event_active)goto done;
 if(ssx3_player_animation_update_timed(&high.owner,&process,&catalog,&random,0,0,1.0f,0x1.6c16c2p-7f,identity,&player))goto done;
 if(high.node.event_active||high.node.channel[0].time>=0.02f)goto done;
 if(ssx3_player_animation_update_timed(&high.owner,&process,&catalog,&random,0,0,1.0f,0x1.6c16c2p-7f,identity,&player))goto done;
 if(!(high.node.event_new&(UINT64_C(1)<<3))||high.node.channel[0].time<=0.02f)goto done;
 if(ssx3_player_animation_update_timed(&high.owner,&process,&catalog,&random,0,0,1.0f,0x1.6c16c2p-7f,identity,&player))goto done;
 if(high.node.event_new&(UINT64_C(1)<<3))goto done;
 if(ssx3_player_animation_update_timed(&absolute.owner,&process,&catalog,&random,0,0,0.5f,0x1.6c16c2p-7f,identity,&player))goto done;
 if(absolute.node.channel[0].time!=1.0f||absolute.node.channel[1].time!=0x1.6c16c2p-7f)goto done;
 ok=1;
done:
 ssx3_menu_mesh_scene_close(&legacy.scene);ssx3_menu_mesh_scene_close(&timed.scene);
 ssx3_menu_mesh_scene_close(&high.scene);ssx3_menu_mesh_scene_close(&absolute.scene);
 registry.bank[0]=NULL;if(ssx3_animation_registry_close(&registry))ok=0;
 return ok;
}
