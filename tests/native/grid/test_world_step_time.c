#include "grid/objects/class14_motion.h"
#include "physics/ground/ground_contact.h"
#include "physics/rails/owner.h"
#include "physics/rails/reaction.h"
#include "player/physics/step_time.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <float.h>
#include "grid/actors/actor_binding.h"
#include <stdint.h>
#include <string.h>

static int world_force(unsigned rate,float *velocity)
{
 struct ssx3_player_step_time time;struct ssx3_grid_class14_motion motion={0};
 if(ssx3_player_step_time_init(&time,rate))return 0;
 motion.force_scale_30=1.0f;
 for(unsigned i=0;i<rate;i++){
  motion.force_40=120.0f;
  if(ssx3_grid_class14_integrate_time(&motion,&time)||motion.force_40!=0.0f)return 0;
 }
 *velocity=motion.velocity_44;return 1;
}
static int world_impulse(unsigned rate,float *velocity)
{
 struct ssx3_player_step_time time;struct ssx3_grid_class14_motion motion={0};
 if(ssx3_player_step_time_init(&time,rate))return 0;
 motion.force_scale_30=1.0f;if(ssx3_grid_contact_retime(120.0f,60,rate,&motion.force_40))return 0;
 if(ssx3_grid_class14_integrate_time(&motion,&time)||motion.force_40!=0.0f)return 0;
 *velocity=motion.velocity_44;return 1;
}
static int spring_sample(float input,float factor,float *out)
{
 struct ssx3_player_rail_node nodes[2]={0};struct ssx3_player_rail rail={0};
 struct ssx3_player_ground_contact contact={0};float gain=1.0f;
 rail.source_class=SSX3_PLAYER_SPRING_RAIL;rail.nodes=nodes;rail.count=2;
 memcpy(&rail.control_words[2],&gain,sizeof gain);
 contact.segment=0;contact.point[0]=1.0f;
 float force[4]={0,input,0,0};
 if(ssx3_player_rail_contact_reaction_scaled(&rail,&contact,force,factor))return 0;
 *out=nodes[0].other_vectors[3][2];return 1;
}
int ssx3_test_world_step_time(void)
{
 if(!ssx3_native_numeric_thread_init())return 0;
 struct ssx3_player_step_time sixty,ninety;
 if(ssx3_player_step_time_init(&sixty,60)||ssx3_player_step_time_init(&ninety,90))return 0;
 struct ssx3_grid_class14_motion reference={.stiffness_28=4.0f,.damping_2c=0.5f,.force_scale_30=2.0f,
  .angular_stiffness_34=3.0f,.angular_damping_38=0.4f,.torque_scale_3c=1.5f,
  .force_40=8.0f,.velocity_44=3.0f,.rest_48=1.0f,.position_4c=2.0f,
  .angle_50=0.2f,.velocity_58=0.3f,.torque_5c=2.0f,.angle_60=-0.1f,.velocity_68=0.4f,.torque_6c=-3.0f};
 struct ssx3_grid_class14_motion actual=reference;
 ssx3_grid_class14_integrate(&reference,60);
 if(ssx3_grid_class14_integrate_time(&actual,&sixty)||memcmp(&actual,&reference,sizeof actual))return 0;
 struct ssx3_player_step_time invalid=ninety;invalid.seconds=sixty.seconds;
 struct ssx3_grid_class14_motion before=actual;
 if(ssx3_grid_class14_integrate_time(&actual,&invalid)!=EINVAL||memcmp(&actual,&before,sizeof actual))return 0;
 float f60,f90,i60,i90;
 if(!world_force(60,&f60)||!world_force(90,&f90)||!world_impulse(60,&i60)||!world_impulse(90,&i90))return 0;
 if(fabsf(f60-120.0f)>0.001f||fabsf(f90-120.0f)>0.001f||fabsf(i60-2.0f)>0.00001f||fabsf(i90-2.0f)>0.00001f)return 0;
 float output=0;
 if(ssx3_grid_contact_retime(-180.0f,90,60,&output)||output!=-120.0f)return 0;
 if(ssx3_grid_contact_retime(FLT_MAX,60,90,&output)!=ERANGE||output!=-120.0f)return 0;
 if(ssx3_grid_contact_retime(INFINITY,90,60,&output)!=ERANGE||output!=-120.0f)return 0;
 if(ssx3_grid_contact_retime(90.0f,90,0,&output)!=ENOTSUP||output!=-120.0f)return 0;
 float small,clamped,scaled;
 if(!spring_sample(100.0f,1.5f,&small)||!spring_sample(400.0f,1.0f,&clamped)||!spring_sample(400.0f,1.5f,&scaled))return 0;
 if(fabsf(fabsf(small)-150.0f)>0.0001f||fabsf(fabsf(clamped)-200.0f)>0.0001f||fabsf(fabsf(scaled)-300.0f)>0.0001f)return 0;
 return 1;
}
