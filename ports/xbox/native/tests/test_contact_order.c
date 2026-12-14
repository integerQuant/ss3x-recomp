#include "player/player_manager_contacts.h"
#include "player/player_manager.h"
#include "gameplay/gameplay_owner.h"
#include "physics/player_nearby_query.h"
#include "scene/scene_light_region.h"
#include <errno.h>
int ssx3_test_contact_order(void)
{
 struct ssx3_native_gameplay_state game={0};struct ssx3_player_manager manager={0};
 if(ssx3_native_gameplay_owner_construct(&game))return 0;
 if(ssx3_player_manager_construct(&manager,&game)){ssx3_player_manager_close(&manager);ssx3_native_gameplay_owner_close(&game);return 0;}
 struct ssx3_player_contact_order keys[6]={{&manager,2,0},{&manager,1,1}};
 unsigned present[6]={1,1};int selected=-1,ok=0;
 if(ssx3_player_manager_contact_handoff(&manager))goto done;
 if(ssx3_player_contact_order_select(&manager,2,0,keys,present,2,&selected)||selected!=1)goto done;
 present[0]=0;
 if(ssx3_player_contact_order_select(&manager,2,0,keys,present,2,&selected)||selected!=1)goto done;
 keys[1].step=2;
 if(ssx3_player_contact_order_select(&manager,2,0,keys,present,2,&selected)||selected!=-1)goto done;
 present[0]=1;
 if(ssx3_player_contact_order_select(&manager,2,0,keys,present,2,&selected)||selected!=0)goto done;
 present[0]=0;
 if(ssx3_player_contact_order_select(&manager,2,1,keys,present,2,&selected)||selected!=1)goto done;
 present[0]=1;keys[1].step=3;
 if(ssx3_player_contact_order_select(&manager,2,1,keys,present,2,&selected)!=EBUSY||selected!=-1)goto done;
 keys[1].step=2;keys[1].player=0;
 if(ssx3_player_contact_order_select(&manager,2,1,keys,present,2,&selected)!=EEXIST||selected!=-1)goto done;
 keys[1].player=1;keys[1].manager=NULL;
 if(ssx3_player_contact_order_select(&manager,2,1,keys,present,2,&selected)!=EINVAL||selected!=-1)goto done;
 present[0]=present[1]=0;
 if(ssx3_player_contact_order_select(&manager,2,1,keys,present,2,&selected)||selected!=-1)goto done;
 ok=1;
done:
 if(ssx3_player_manager_close(&manager))ok=0;
 if(ssx3_native_gameplay_owner_close(&game))ok=0;
 return ok;
}
int ssx3_test_fresh_query(void)
{
 struct ssx3_scene_spatial_owner scene={0};struct ssx3_player_nearby_query query={0};
 struct ssx3_scene_spatial_box bounds={{-1,-1,-1,1},{1,1,1,1}};
 int ok=0;
 if(ssx3_player_nearby_open(&query,&scene))return 0;
 if(scene.query_owners!=1||ssx3_player_nearby_begin_fresh(&query,NULL,&bounds)||
    !query.fresh_active||ssx3_player_nearby_functional(&query))goto done;
 if(ssx3_player_nearby_begin_fresh(&query,NULL,&bounds)!=EBUSY)goto done;
 if(ssx3_player_nearby_refresh(&query,&bounds)||!query.fresh_active||ssx3_player_nearby_functional(&query))goto done;
 if(ssx3_player_nearby_complete(&query,NULL)||query.fresh_active||query.functional_active)goto done;
 if(ssx3_player_nearby_begin_fresh(&query,NULL,&bounds)||ssx3_player_nearby_complete(&query,NULL))goto done;
 ok=1;
done:
 ssx3_player_nearby_close(&query);if(scene.query_owners||query.scene||query.fresh_active)ok=0;
 return ok;
}
