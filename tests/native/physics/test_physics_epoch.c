#include "player/physics/step.h"
#include "player/manager/manager.h"
#include "player/manager/countdown.h"
#include "gameplay/session/owner.h"
#include "player/physics/physics_stamp.h"
#include <errno.h>
int ssx3_test_physics_epoch(void)
{
 struct ssx3_native_gameplay_state game={0};struct ssx3_player_manager manager={0};int ok=0;
 if(ssx3_native_gameplay_owner_construct(&game))return 0;
 if(ssx3_player_manager_construct(&manager,&game))goto done;
 ssx3_player_manager_set_state(&manager,3);
 if(ssx3_player_manager_dispatch_state(&manager)||ssx3_player_manager_timed_phase(&manager))goto done;
 ssx3_player_manager_set_state(&manager,4);
 if(ssx3_player_manager_timed_phase(&manager)!=ESTALE)goto done;
 for(int left=179;left>=0;--left){
  if(ssx3_player_manager_dispatch_state(&manager)||manager.source_1c!=left||
     ssx3_player_manager_timed_phase(&manager)||ssx3_player_manager_timed_race(&manager,3)!=(left?ENOTSUP:0)||
     manager.source_1c!=left||manager.state!=4)goto done;
 }
 if(ssx3_player_manager_dispatch_state(&manager)||manager.state!=5||manager.previous_state!=4||
    ssx3_player_manager_timed_phase(&manager)||ssx3_player_manager_timed_race(&manager,3))goto done;
 ssx3_player_manager_set_state(&manager,6);
 if(ssx3_player_manager_timed_phase(&manager)!=ENOTSUP)goto done;
 uint64_t owner=manager.physics_generation;
 if(!owner||manager.physics_epoch!=1||manager.physics_steps||ssx3_player_manager_physics_epoch(&manager)||
    manager.physics_epoch!=2||manager.physics_steps)goto done;
 struct ssx3_native_physics_stamp time={owner,manager.physics_epoch,1,60,0};
 if(ssx3_native_physics_stamp_validate(&time))goto done;
 time.rate=90;if(ssx3_native_physics_stamp_validate(&time))goto done;
 time.rate=144;if(ssx3_native_physics_stamp_validate(&time)!=ENOTSUP)goto done;
 time.rate=60;time.epoch=0;if(ssx3_native_physics_stamp_validate(&time)!=EINVAL)goto done;
 if(ssx3_player_manager_close(&manager)||ssx3_player_manager_construct(&manager,&game)||
    manager.physics_generation==owner||manager.physics_epoch!=1||manager.physics_steps)goto done;
 ok=1;
done:
 if(ssx3_player_manager_close(&manager))ok=0;
 if(ssx3_native_gameplay_owner_close(&game))ok=0;
 return ok;
}
