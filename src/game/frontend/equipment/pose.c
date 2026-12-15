#include "frontend/equipment/pose.h"
#include "frontend/scenes/actor.h"
#include "frontend/riders/character_select.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "services/game/game_camera.h"
#include "frontend/riders/character_camera.h"
#include "frontend/ui/input.h"
#include "scripts/actions/map.h"
#include <errno.h>
#include <string.h>
static float add(float a,float b){return ssx3_native_original_add_f32(a,b);}
static float sub(float a,float b){return ssx3_native_original_sub_f32(a,b);}
static float mul(float a,float b){return ssx3_native_original_mul_f32(a,b);}
void ssx3_equipment_pose_construct(struct ssx3_equipment_pose *p)
{
 memset(p,0,sizeof *p);p->side=-1;p->primary[0]=-105;p->primary[1]=-100;p->primary[2]=-80;p->primary[3]=1;
 p->secondary[0]=265.75f;p->secondary[1]=-1073.5f;p->secondary[2]=-232;p->secondary[3]=1;p->state=1;
}
static int update_actor(struct ssx3_menu_actor *a,struct ssx3_renderer *r,float *destination,
 const float position[4],float x,float y,float z,int reverse,int *error)
{
 static const float ax[3]={1,0,0},ay[3]={0,1,0},az[3]={0,0,1};
 float transform[8];memcpy(transform,position,4*sizeof(float));
 transform[4]=transform[5]=transform[6]=0;transform[7]=1;
 int ok;
 if(!reverse)ok=ssx3_fe_character_rotate_quaternion(transform+4,ax,mul(x,0x1.1df46ap-6f))&&
  ssx3_fe_character_rotate_quaternion(transform+4,ay,mul(y,0x1.1df46ap-6f))&&
  ssx3_fe_character_rotate_quaternion(transform+4,az,mul(z,0x1.1df46ap-6f));
 else ok=ssx3_fe_character_rotate_quaternion(transform+4,az,mul(z,0x1.1df46ap-6f))&&
  ssx3_fe_character_rotate_quaternion(transform+4,ay,mul(y,0x1.1df46ap-6f))&&
  ssx3_fe_character_rotate_quaternion(transform+4,ax,mul(x,0x1.1df46ap-6f));
 if(!ok){*error=ERANGE;return 0;}
 memcpy(destination,transform,sizeof transform);
 if(!ssx3_menu_actor_update_pose(a,r)){*error=EIO;return 0;}return 1;
}
int ssx3_equipment_pose_update(struct ssx3_equipment_pose *p,const struct ssx3_equipment_pose_inputs *in,
 struct ssx3_menu_actor *a,struct ssx3_renderer *r,struct ssx3_native_game_camera *camera,int *error)
{
 if(!error)return 0;*error=0;if(!p||!in||!a||!r||!r->owner||!r->owner->world||!camera){*error=EINVAL;return 0;}
 if(a->asset_group>=0&&a->asset_group<10&&a->state_flags[1]&&a->state_flags[0]){
  float primary[4]={-105,add(-100,mul(320,p->zoom)),add(-80,ssx3_native_original_mul3_f32(p->side,p->zoom,65)),1};
  static const float normal_secondary[4]={265.75f,-1073.5f,-232,1};
  static const float close_primary[4]={-250,-650,-215,1},close_secondary[4]={-100,45,15,1};
  if(p->state==1){memcpy(p->primary,primary,sizeof primary);memcpy(p->secondary,normal_secondary,sizeof normal_secondary);}
  else if(p->state==2){memcpy(p->primary,close_primary,sizeof close_primary);memcpy(p->secondary,close_secondary,sizeof close_secondary);}
  else if(p->state==3||p->state==4){
   const float *target1=p->state==3?close_primary:primary;
   const float *target2=p->state==3?close_secondary:normal_secondary;float d2[4];
   for(unsigned i=0;i<4;i++){float d1=sub(target1[i],p->primary[i]);d2[i]=sub(target2[i],p->secondary[i]);
    p->primary[i]=add(p->primary[i],mul(d1,0.2f));p->secondary[i]=add(p->secondary[i],mul(d2[i],0.2f));}
   float dot=add(add(mul(d2[0],d2[0]),mul(d2[1],d2[1])),add(mul(d2[2],d2[2]),mul(d2[3],d2[3])));
   if(ssx3_native_original_compare_f32(dot,0.2f)==SSX3_NUM_LESS)p->state=p->state==3?2:1;
  }
  if(!update_actor(a,r,a->current_transform,p->primary,in->x_angle,in->y_angle,add(80,p->rotation),0,error))return 0;
  p->spin=add(p->spin,1);enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->spin,360);
  if(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER)p->spin=sub(p->spin,360);
  if(!update_actor(a,r,a->target_transform,p->secondary,add(90,p->spin),320,245,1,error))return 0;
 }
 float eye[4]={-110,394,in->eye_z,1},target[4]={-35,in->target_y,in->target_z,1};
 if(!ssx3_fe_camera_look_at(camera,r->owner->world,eye,target)){*error=ERANGE;return 0;}
 camera->projection[0]=mul(25,0x1.1df46ap-6f);return 1;
}

/* 85570 uses the actual selected FE controller's 91/90/92 expressions. */
int ssx3_equipment_pose_input(struct ssx3_equipment_pose *p,struct ssx3_native_ui_input *input,
 int buy_mode,int *consumed,int *error)
{
 if(!error)return 0;*error=0;if(!p||!input||!consumed){*error=EINVAL;return 0;}*consumed=0;
 if(buy_mode||(p->state!=1&&p->state!=4))return 1;
 if(!input->selected||!input->selected->actions||!input->selected->controls){*error=ENODEV;return 0;}
 static const uint32_t action[3]={0x91,0x90,0x92};
 for(unsigned i=0;i<3;i++){
  int active=0;float value=0;
  if(!ssx3_native_action_test(input->selected->actions,input->selected->controls,action[i],&active)){*error=EIO;return 0;}
  if(!active)continue;
  if(!ssx3_native_action_value(input->selected->actions,input->selected->controls,action[i],&value)){*error=EIO;return 0;}
  *consumed=1;
  if(i==0){p->rotation=add(p->rotation,mul(value,3));
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->rotation,360);
   while(order==SSX3_NUM_EQUAL||order==SSX3_NUM_GREATER){p->rotation=sub(p->rotation,360);order=ssx3_native_original_compare_f32(p->rotation,360);}
   while(ssx3_native_original_compare_f32(p->rotation,0)==SSX3_NUM_LESS)p->rotation=add(p->rotation,360);
  } else {
   float *destination=i==1?&p->zoom:&p->side;
   float result=add(*destination,mul(value,-0.1f));float lower=i==1?0.0f:-1.0f;
   if(ssx3_native_original_compare_f32(result,lower)==SSX3_NUM_LESS)result=lower;
   if(ssx3_native_original_compare_f32(result,1)==SSX3_NUM_GREATER)result=1;
   *destination=result;
  }
 }
 return 1;
}
