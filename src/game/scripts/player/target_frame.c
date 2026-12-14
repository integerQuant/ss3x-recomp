#include "scripts/player/target.h"
#include "player/state/owner.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "physics/routes/track_data.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

static void direction_rotation(const float *direction,float rotation[3])
{
 const float x=direction[0],y=direction[1],z=direction[2];
 rotation[2]=ssx3_action_atan2(y,x);
 double yy=ssx3_native_pc24_mul_pair_extended(y,y);
 double xx=ssx3_native_pc24_mul_pair_extended(x,x);
 float square=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(yy,xx));
 float horizontal=ssx3_action_sqrt(square);
 rotation[1]=ssx3_action_atan2(z,horizontal);
 rotation[0]=0.0f;
}
int ssx3_player_script_target_frame(const struct ssx3_player *p,float position[4],float rotation[3])
{
 if(!p||!position||!rotation)return EINVAL;
 memcpy(position,p->motion.position,4*sizeof(float));
 direction_rotation(p->transform+4,rotation);return 0;
}
int ssx3_player_script_spawn_frame(const struct ssx3_player_track_data *data,const struct ssx3_player *p,
 float position[4],float rotation[3])
{
 if(!data||!p||!position||!rotation)return EINVAL;
 const struct ssx3_player_track_spawn *spawn=ssx3_player_track_find(data,1,p->selection_index);
 if(!spawn)return ENODATA;
 memcpy(position,spawn->position,3*sizeof(float));position[3]=1.0f;
 direction_rotation(spawn->direction,rotation);return 0;
}
int ssx3_player_script_object_frame(const struct ssx3_grid_object *object,const float offset[4],
 float position[4],float rotation[3])
{
 if(!object||!position||!rotation)return EINVAL;
 const float *m=object->draw.lighting_subject.transform;
 position[0]=m[12];position[1]=m[13];position[2]=m[14];position[3]=1.0f;
 rotation[2]=ssx3_action_atan2(m[1],m[0]);
 double z=ssx3_native_pc24_load_extended(m[2]);
 double square=ssx3_native_pc24_mul_registers(z,z);
 double root=ssx3_native_pc24_sqrt_extended(ssx3_native_pc24_sub_registers(1.0,square));
 float pitch;
 __asm__ volatile("flds %1; fldl %2; fpatan; fstps %0"
  :"=m"(pitch):"m"(m[2]),"m"(root):"st","st(1)");
 rotation[1]=pitch;rotation[0]=0.0f;
 if(offset){
  float input[4]={offset[0],offset[1],offset[2],0.0f},translated[4];
  ssx3_native_project_vector(translated,input,m);
  _mm_storeu_ps(position,_mm_add_ps(_mm_loadu_ps(position),_mm_loadu_ps(translated)));
 }
 return 0;
}
int ssx3_player_script_grid_object(const struct ssx3_grid_world *world,uint32_t selector,
 struct ssx3_grid_object **out)
{
 if(!world||!out)return EINVAL;*out=NULL;
 unsigned group=(uint8_t)selector;size_t index=selector>>8;
 struct ssx3_world_resource_collection *collection;
 if(group==255)collection=world->shared;
 else {if(group>=world->category_count)return ERANGE;collection=world->categories[group];}
 if(!collection)return 0;
 if(index>=collection->count[3])return ERANGE;
 *out=collection->slots[3][index].object;return 0;
}
