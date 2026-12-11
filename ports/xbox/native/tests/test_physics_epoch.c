#include "native_player_step.h"
#include "native_player_manager.h"
#include "native_gameplay_owner.h"
#include "native_physics_stamp.h"
#include <errno.h>
int ssx3_test_physics_epoch(void)
{
 struct ssx3_native_gameplay_state game={0};struct ssx3_player_manager manager={0};int ok=0;
 if(ssx3_native_gameplay_owner_construct(&game))return 0;
 if(ssx3_player_manager_construct(&manager,&game))goto done;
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
