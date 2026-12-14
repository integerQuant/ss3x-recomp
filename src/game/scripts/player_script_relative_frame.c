#include "scripts/player_script_target.h"
#include "player/player_script_markers.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <stdint.h>

/* 1EFE70: real 64-contact ground operation, separately implemented against
 * the actual world owner. It leaves height untouched on a genuine miss. */
extern int ssx3_player_script_ground(struct ssx3_player_world_owner *,const float position[4],float *height,int *hit);

int ssx3_player_script_relative_frame(int8_t frame,uint8_t program_mode,const int32_t *course_id,
 const struct ssx3_player_manager *manager,const int32_t roles[3],const struct ssx3_player_track_data *paths,
 const struct ssx3_player_script_markers *markers,const struct ssx3_grid_world *grid,struct ssx3_player_world_owner *world,
 float position[4],float rotation[3])
{
 if(!position||!rotation)return EINVAL;
 position[0]=position[1]=position[2]=0.0f;position[3]=1.0f;
 rotation[0]=rotation[1]=rotation[2]=0.0f;
 if(frame<=0||frame>60)return 0;
 if(frame<=18||frame>=40){
  struct ssx3_player *target=NULL;
  int error=ssx3_player_script_target(manager,roles,frame<=18?frame+2:frame-40,&target);
  if(error)return error;if(!target)return 0;
  return frame<=18?ssx3_player_script_spawn_frame(paths,target,position,rotation):
                   ssx3_player_script_target_frame(target,position,rotation);
 }
 unsigned element=0,table=50;int ground=0;const float *offset=NULL;
 static const float offset_table[3][4]={{-20.0f,0.0f,340.0f,0.0f},
  {-20.0f,-275.0f,280.0f,0.0f},{-20.0f,275.0f,280.0f,0.0f}};
 switch(frame){
 case 19:element=7;ground=1;break;
 case 20:case 21:case 22:offset=offset_table[(unsigned)frame-20];break;
 case 23:ground=1;break;
 case 24:element=8;break;
 case 25:case 26:case 27:case 28:element=(unsigned)frame-24;ground=1;break;
 case 29:case 30:element=(unsigned)frame-24;if(program_mode)table=43;break;
 case 31:element=9;ground=1;break;
 case 32:element=10;break;
 case 33:element=11;break;
 case 34:case 35:case 36:element=(unsigned)frame-22;ground=1;break;
 case 37:case 38:case 39:element=(unsigned)frame-22;break;
 default:return EINVAL;
 }
 int32_t selector;int present=0;
 int error=ssx3_player_script_markers_select(markers,table,course_id,element,&selector,&present);
 if(error)return error;
 if(present){
  struct ssx3_grid_object *object=NULL;
  error=ssx3_player_script_grid_object(grid,(uint32_t)selector,&object);if(error)return error;
  if(!object)return ENODATA;
  error=ssx3_player_script_object_frame(object,offset,position,rotation);if(error)return error;
 }
 /* FA6B2 applies this authored vertical shift even if marker 1 is absent. */
 if(frame==25)position[2]=ssx3_native_original_sub_f32(position[2],1000.0f);
 if(ground){float height;int hit=0;error=ssx3_player_script_ground(world,position,&height,&hit);
  if(error)return error;if(hit)position[2]=height;}
 return 0;
}
