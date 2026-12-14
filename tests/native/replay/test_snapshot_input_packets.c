#include "input/control_snapshot.h"
#include "scripts/actions/map.h"
#include "physics/control/input.h"
#include "frontend/ui/input.h"
#include <string.h>
int ssx3_test_snapshot_input_packets(void)
{
 struct ssx3_native_control_snapshot_owner *owner=NULL;
 struct ssx3_native_control_snapshot *a=NULL,*b=NULL;
 struct ssx3_native_action_map map={0};int ok=0;
 struct ssx3_native_game_controls channels[4]={0};
 const struct ssx3_native_game_controls *inputs[4]={&channels[0],&channels[1],&channels[2],&channels[3]};
 uint32_t offsets[SSX3_GAME_ACTION_COUNT];for(unsigned i=0;i<SSX3_GAME_ACTION_COUNT;i++)offsets[i]=UINT32_MAX;
 uint32_t words[]={5u|(97u<<12)|(104u<<22),32u};offsets[0]=0;
 if(!ssx3_native_action_decode(&map,words,2,offsets)||ssx3_native_control_snapshot_owner_open(&owner))goto done;
 channels[0].count=2;channels[0].controls[0].active=1;
 if(ssx3_native_control_snapshot_owner_publish(owner,inputs)||ssx3_native_control_snapshot_owner_borrow(owner,&a))goto done;
 channels[0].controls[0].active=0;channels[0].controls[1].pressed=1;
 if(ssx3_native_control_snapshot_owner_publish(owner,inputs)||ssx3_native_control_snapshot_owner_borrow(owner,&b))goto done;
 channels[0].controls[0].active=1;
 struct ssx3_native_ui_controller live={.actions=&map,.controls=&channels[0]};struct ssx3_replay_input_record packet;
 if(ssx3_player_input_encode(&live,10,&packet)||packet.first!=(31u<<12)||packet.second)goto done;
 for(unsigned i=0;i<2;i++){
  struct ssx3_native_ui_controller frozen={.actions=&map,.controls=ssx3_native_control_snapshot_channel(i?b:a,0)};
  if(!frozen.controls||ssx3_player_input_encode(&frozen,10,&packet)||packet.first||packet.second)goto done;
 }
 if(ssx3_native_control_snapshot_owner_close(&owner))goto done;
 struct ssx3_native_ui_controller frozen={.actions=&map,.controls=ssx3_native_control_snapshot_channel(a,0)};
 if(ssx3_player_input_encode(&frozen,10,&packet)||packet.first||packet.second)goto done;
 ok=1;
done:
 ssx3_native_control_snapshot_release(&a);ssx3_native_control_snapshot_release(&b);
 if(owner&&ssx3_native_control_snapshot_owner_close(&owner))ok=0;
 ssx3_native_action_close(&map);return ok;
}
