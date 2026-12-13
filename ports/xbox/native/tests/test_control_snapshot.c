#include "native_control_snapshot.h"
#include "native_input_consumer.h"
#include <errno.h>
#include <stdatomic.h>
#include <string.h>
int ssx3_test_control_snapshot(void)
{
 int passed=0;
 struct ssx3_native_control_snapshot_owner *owner=NULL,*other=NULL;
 struct ssx3_native_control_snapshot *first=NULL,*second=NULL,*none=NULL;
 struct ssx3_native_game_controls controls[4]={0};
 const struct ssx3_native_game_controls *channels[4]={&controls[0],&controls[1],&controls[2],&controls[3]};
 const struct ssx3_native_game_controls *view=NULL;
 if(ssx3_native_control_snapshot_owner_open(&owner))goto done;
 if(ssx3_native_control_snapshot_owner_borrow(owner,&none)!=EAGAIN||none)goto done;
 controls[0].count=1;controls[0].controls[0].value=0.75f;controls[0].controls[0].pressed=1;
 controls[1].controls[0].released=1;
 if(ssx3_native_control_snapshot_owner_publish(owner,channels)||ssx3_native_control_snapshot_owner_borrow(owner,&first))goto done;
 controls[0].controls[0].value=0.25f;controls[0].controls[0].pressed=0;
 if(ssx3_native_control_snapshot_owner_publish(owner,channels)||ssx3_native_control_snapshot_owner_borrow(owner,&second))goto done;
 if(ssx3_native_control_snapshot_sequence(first)!=1||ssx3_native_control_snapshot_sequence(second)!=2)goto done;
 if(ssx3_native_control_snapshot_owner_view(owner,first,0,&view)||view->count!=1||view->controls[0].value!=0.75f||!view->controls[0].pressed)goto done;
 view=NULL;if(ssx3_native_control_snapshot_owner_view(owner,first,1,&view)||view->count!=0||view->controls[0].released)goto done;
 view=NULL;if(ssx3_native_control_snapshot_owner_view(owner,second,0,&view)||view->controls[0].value!=0.25f||view->controls[0].pressed)goto done;
 controls[2].count=25;if(ssx3_native_control_snapshot_owner_publish(owner,channels)!=EINVAL)goto done;
 if(ssx3_native_control_snapshot_owner_borrow(owner,&none)||ssx3_native_control_snapshot_sequence(none)!=2)goto done;
 ssx3_native_control_snapshot_release(&none);if(ssx3_native_control_snapshot_owner_close(&owner)||owner)goto done;
 if(ssx3_native_control_snapshot_channel(first,0)->controls[0].value!=0.75f)goto done;
 if(ssx3_native_control_snapshot_owner_open(&other))goto done;view=NULL;
 if(ssx3_native_control_snapshot_owner_view(other,first,0,&view)!=EXDEV||view)goto done;
 ssx3_native_control_snapshot_release(&first);ssx3_native_control_snapshot_release(&second);
 if(ssx3_native_control_snapshot_owner_close(&other)||other)goto done;
 struct ssx3_native_replay_cell rows[30][4];memset(rows,0,sizeof rows);
 for(unsigned i=0;i<30;i++)for(unsigned j=0;j<4;j++){
  atomic_init(&rows[i][j].count,0);for(unsigned k=0;k<24;k++)atomic_init(&rows[i][j].controls.bits[k],0);
 }
 struct ssx3_native_replay_input replay={.rows=rows};atomic_init(&replay.read_row,29);atomic_init(&replay.write_row,1);
 struct ssx3_native_replay_input *current=&replay;struct ssx3_native_game_controls decoded[4]={0};
 struct ssx3_native_input_consumer consumer={.current_replay=&current,.channels={&decoded[0],&decoded[1],&decoded[2],&decoded[3]}};
 current=NULL;int consumed=1;if(ssx3_native_input_consume_checked(&consumer,&consumed)||consumed)goto done;
 current=&replay;
 atomic_store(&rows[0][0].count,1);atomic_store(&rows[0][2].count,25);
 consumed=0;if(ssx3_native_input_consume_checked(&consumer,&consumed)!=EINVAL||!consumed||decoded[0].count!=1||atomic_load(&replay.read_row)!=0)goto done;
 consumed=1;if(ssx3_native_input_consume_checked(&consumer,&consumed)||consumed)goto done;
 atomic_store(&rows[1][0].count,1);atomic_store(&rows[1][0].controls.bits[0],UINT32_C(0x3f800000));atomic_store(&replay.write_row,2);
 if(ssx3_native_input_consume_checked(&consumer,&consumed)||!consumed)goto done;
 if(ssx3_native_control_snapshot_owner_open(&owner))goto done;
 const struct ssx3_native_game_controls *decoded_channels[4]={&decoded[0],&decoded[1],&decoded[2],&decoded[3]};
 if(ssx3_native_control_snapshot_owner_publish(owner,decoded_channels)||ssx3_native_control_snapshot_owner_borrow(owner,&first))goto done;
 if(ssx3_native_control_snapshot_sequence(first)!=1||ssx3_native_control_snapshot_channel(first,0)->controls[0].value!=1.0f)goto done;
 passed=1;
done:
 ssx3_native_control_snapshot_release(&none);ssx3_native_control_snapshot_release(&first);ssx3_native_control_snapshot_release(&second);
 if(owner&&ssx3_native_control_snapshot_owner_close(&owner))passed=0;
 if(other&&ssx3_native_control_snapshot_owner_close(&other))passed=0;
 return passed;
}
