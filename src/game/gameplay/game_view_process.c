#include "gameplay/game_view_process.h"
#include <string.h>
void ssx3_game_view_process_construct(struct ssx3_game_view_process *p)
{
 memset(p,0,sizeof *p);
 p->frame_flag_table[1]=UINT32_C(0xffffffdb);
 p->frame_flag_table[2]=p->frame_flag_table[3]=UINT32_C(0xffffffdf);
 p->frame_flag_table[4]=9;p->frame_flag_table[5]=UINT32_C(0xffffffdf);p->frame_flag_table[7]=9;
 p->frame_flag_table[9]=1;p->frame_flag_table[10]=UINT32_C(0xffffffd7);p->frame_flag_table[12]=UINT32_C(0xffffffdf);
 /*5B2D0 initializes the mutable five-row table and its separate byte flags. */
 static const uint32_t shake[5][4]={
  {0x3d4ccccd,0x3c23d70a,0x3ecccccd,0x469c4000},
  {0x3ca3d70a,0x3c5fce31,0x3d8f5c29,0xbf800000},
  {0x3ca3d70a,0x3c5fce31,0x3da3d70a,0xbf800000},
  {0x3ca3d70a,0x3c5fce31,0x3db851ec,0xbf800000},
  {0x3dcccccd,0x3cf5c28f,0x3fb33333,0xbf800000}};
 for(unsigned i=0;i<5;i++){memcpy(&p->shake[i].period,shake[i],sizeof shake[i]);p->shake[i].scale_distance=i!=0;}
 /* Original distinct 42-class cells, even where equal to Chase values. */
 static const uint32_t mode42_velocity[8]={0x3e8aefe0,0x3f666666,0x3e96a254,0x3f59f4e4,0x3f59999a,0x3f7851ec,0x3dcccccd,0x3f19999a};
 static const uint32_t mode42_extra[15]={0x41812045,0x40d4f4d7,0x3f6d2a46,0x3f57b296,0x440bef9e,0x43960000,0x4276c079,0x3f7ced91,0x437a0000,0x3f75c28f,0x42140000,0x43160000,0x44bb8000,0x3f4ccccd,0x3f800000};
 memcpy(&p->mode42.velocity,mode42_velocity,sizeof mode42_velocity);
 memcpy(&p->replay_camera.velocity,mode42_velocity,sizeof mode42_velocity);
 memcpy(&p->authored_line.velocity,mode42_velocity,sizeof mode42_velocity);
 {static const uint32_t line_bits[11]={0x41812045,0x40d4f4d7,0x440bef9e,0x43960000,0x4276c079,0x3f6d2a46,0x3f57b296,0x44bb8000,0xc2c80000,0x44160000,0x3f800000};
  memcpy(&p->authored_line.pose_first,line_bits,sizeof line_bits);}

 {static const uint32_t replay_bits[7]={0x42c80000,0x442f0000,0x435c0000,0x3d4ccccd,0x3d4ccccd,0x4254f75f,0x4356662c};
  memcpy(&p->replay_camera.minimum_distance,replay_bits,sizeof replay_bits);}

 memcpy(&p->mode42.pose_first,mode42_extra,sizeof mode42_extra);
 memcpy(&p->finish44.velocity,mode42_velocity,sizeof mode42_velocity);
 {static const uint32_t finish44_bits[5]={0xc0400000,0xc1d80000,0x42fc0000,0xbf7f699a,0x3f7e1142};
  memcpy(&p->finish44.target_height,finish44_bits,sizeof finish44_bits);}
 p->preferred_camera[0]=p->preferred_camera[1]=61;
 p->initial_field_of_view=0x1.921fb6p-1f;
 p->velocity=(struct ssx3_game_view_velocity_tuning){0x1.15dfc00000000p-2f,0x1.cccccc0000000p-1f,0x1.2d44a80000000p-2f,0x1.b3e9c80000000p-1f,0x1.b333340000000p-1f,0x1.f0a3d80000000p-1f,0x1.99999a0000000p-4f,0x1.3333340000000p-1f};
 p->heading=(struct ssx3_game_view_heading_tuning){0x1.86cf240000000p-3f,0x1.961f1a0000000p-2f,0x1.e93ac80000000p-1f,0x1.fd6f6a0000000p-1f};
 struct ssx3_game_view_chase_tuning *d=&p->default_chase;
 d->distance=(struct ssx3_game_view_distance_tuning){0x1.2cecc80000000p+8f,0x1.7198440000000p+3f,0x1.32bf1c0000000p+6f,0x1.582aaa0000000p+3f,0x1.c44f9c0000000p+0f,0x1.d913a60000000p-1f,0x1.d098b20000000p-1f};
 d->height=(struct ssx3_game_view_height_tuning){0x1.75b89a0000000p+3f,0x1.f39c120000000p+4f,0x1.6c8e700000000p+3f,0x1.2ab5c80000000p+3f,0x1.f4efc40000000p-1f};
 d->fov=(struct ssx3_game_view_fov_tuning){0.0f,0x1.eb790a0000000p-1f,0x1.0000000000000p+0f,0x1.e666660000000p-1f};
 p->mode5=(struct ssx3_game_view_mode5_tuning){0x1.00789c0000000p+1f,0.0f,0x1.f5c2900000000p-1f,0x1.eb851e0000000p-1f};
 d->target_height=(struct ssx3_game_view_target_height_tuning){0x1.f1a4240000000p+4f,0x1.7faf120000000p-2f,0x1.8aa5200000000p+3f,0x1.52d9900000000p+3f,0x1.d92f8a0000000p-1f};
 p->motion.first[0]=(struct ssx3_game_view_motion_keys){0x1.51eb860000000p-2f,-0x1.e489e60000000p+6f};
 p->motion.first[1]=(struct ssx3_game_view_motion_keys){0x1.51eb860000000p-1f,-0x1.b37af00000000p+7f};
 p->motion.first[2]=(struct ssx3_game_view_motion_keys){0x1.ff6dea0000000p-1f,-0x1.fdf3080000000p+7f};
 p->motion.first[3]=(struct ssx3_game_view_motion_keys){0x1.547ae20000000p+0f,-0x1.f52f360000000p+7f};
 p->motion.first[4]=(struct ssx3_game_view_motion_keys){0x1.a8f5c20000000p+0f,-0x1.82c35c0000000p+7f};
 p->motion.first[5]=(struct ssx3_game_view_motion_keys){0x1.0000000000000p+1f,-0x1.f83c720000000p+5f};
 p->motion.first[6]=(struct ssx3_game_view_motion_keys){0x1.2a3d700000000p+1f,0x1.bb377e0000000p+6f};
 p->motion.first[7]=(struct ssx3_game_view_motion_keys){0x1.547ae20000000p+1f,0x1.3377bc0000000p+8f};
 p->motion.first[8]=(struct ssx3_game_view_motion_keys){0x1.8000000000000p+1f,0x1.f073140000000p+8f};
 p->motion.first[9]=(struct ssx3_game_view_motion_keys){0x1.aa3d700000000p+1f,0x1.58d3360000000p+9f};
 p->motion.first[10]=(struct ssx3_game_view_motion_keys){0x1.d47ae20000000p+1f,0x1.9a44460000000p+9f};
 p->motion.first[11]=(struct ssx3_game_view_motion_keys){0x1.0000000000000p+2f,0x1.a8b2340000000p+9f};
 p->motion.second[0]=(struct ssx3_game_view_motion_keys){0x1.51eb860000000p-2f,-0x1.6104c00000000p+4f};
 p->motion.second[1]=(struct ssx3_game_view_motion_keys){0x1.51eb860000000p-1f,-0x1.150b020000000p+5f};
 p->motion.second[2]=(struct ssx3_game_view_motion_keys){0x1.0000000000000p+0f,0x1.ba58ba0000000p+3f};
 p->motion.second[3]=(struct ssx3_game_view_motion_keys){0x1.54395a0000000p+0f,0x1.7083980000000p+6f};
 p->motion.second[4]=(struct ssx3_game_view_motion_keys){0x1.a8d4fe0000000p+0f,0x1.aa61ea0000000p+7f};
 p->motion.second[5]=(struct ssx3_game_view_motion_keys){0x1.0002340000000p+1f,0x1.7f76440000000p+8f};
 p->motion.second[6]=(struct ssx3_game_view_motion_keys){0x1.2ab7100000000p+1f,0x1.38243a0000000p+9f};
 p->motion.second[7]=(struct ssx3_game_view_motion_keys){0x1.5487840000000p+1f,0x1.968a820000000p+9f};
 p->motion.second[8]=(struct ssx3_game_view_motion_keys){0x1.8000000000000p+1f,0x1.e8d4500000000p+9f};
 p->motion.second[9]=(struct ssx3_game_view_motion_keys){0x1.aa3d700000000p+1f,0x1.0bbc960000000p+10f};
 p->motion.second[10]=(struct ssx3_game_view_motion_keys){0x1.d4703e0000000p+1f,0x1.1431460000000p+10f};
 p->motion.second[11]=(struct ssx3_game_view_motion_keys){0x1.0000000000000p+2f,0x1.1adb920000000p+10f};
 p->motion.blend_duration=0x1.3f53040000000p+1f;
 p->recovery_keys[0]=0x1.0608200000000p-4f;
 p->recovery_keys[1]=0x1.3b3db00000000p-2f;
 p->recovery_keys[2]=0x1.1b0da60000000p-1f;
 p->recovery_keys[3]=0x1.50c3a00000000p-1f;
 p->recovery_keys[4]=0x1.752eec0000000p-1f;
 p->recovery_keys[5]=0x1.a777ee0000000p-1f;
 p->recovery_keys[6]=0x1.e204380000000p-1f;
 d->initial_height=0x1.ed80f2p+5f;
 p->filter_p=0x1.7560320000000p-7f;
 p->filter_d=0x1.4f27400000000p-10f;
 d->reset_direction_scale=0x1.17df3c0000000p+9f;
 d->reset_up_scale=0x1.2c00000000000p+8f;
 d->recovery_return=0x1.86e3ae0000000p+0f;
 d->motion_distance=0x1.24c72c0000000p+7f;
 p->motion_retention=0x1.f0ff5a0000000p-1f;
 d->flag_lateral=0x1.2c00000000000p+9f;
 d->flag_axial=0x1.2c00000000000p+8f;
 d->flag_vertical=0x1.9000000000000p+6f;
 p->flag_retention=0x1.f5c2900000000p-1f;
 p->transition_threshold=0x1.e000000000000p+3f;
 p->transition_enter=0x1.8000000000000p+0f;
 p->transition_exit=0x1.8000000000000p+0f;
 p->pitch_first=0x1.02408a0000000p+4f;
 p->pitch_second=0x1.a9e9ae0000000p+2f;
 d->pitch_rising=0x1.da548c0000000p-1f;
 d->pitch_falling=0x1.af652c0000000p-1f;
 d->motion=(struct ssx3_game_view_motion_parameters){0x1.cf9ed4p+0f,0x1.17607cp-3f,0x1.b51402p-1f};
 p->height_smoothing=d->height.smoothing;
 /*61050/60DD0's actual argument cells; common cells remain shared rather
  * than cloning the default camera's complete process object. */
 struct ssx3_game_view_chase_tuning *c=&p->close_chase,*f=&p->far_chase;
 *c=*d;*f=*d;
 c->distance.base=0x1.bdb10ap+7f;c->distance.speed_scale=0x1.7aa638p+2f;c->distance.scalar_scale=0x1.5p+2f;
 c->height=(struct ssx3_game_view_height_tuning){0x1.6feb64p+2f,0x1.b08f4p+4f,0x1.1a404ep+3f,0x1.ffe71p+2f,0x1.f4efc4p-1f};
 c->fov.scale=0x1.ee2bfep-1f;
 c->target_height=(struct ssx3_game_view_target_height_tuning){0x1.c853fap+5f,0x1.8d5878p+0f,0x1.4c19b4p+3f,0x1.4220ap+3f,0x1.d92f8ap-1f};
 c->motion_distance=0x1.e37068p+6f;c->motion=(struct ssx3_game_view_motion_parameters){0x1.d7499ep+0f,0x1.84db6cp-4f,0x1.b595dep-1f};
 f->distance.base=0x1.f9cc54p+8f;f->distance.scalar_scale=0x1.6c38e4p+3f;
 f->height=(struct ssx3_game_view_height_tuning){0x1.a0ada6p+3f,0x1.8b641cp+6f,0x1.896554p+3f,0x1.a1dd9ap+3f,0x1.f4efc4p-1f};
 f->fov.scale=0x1.ee4218p-1f;
 f->target_height=(struct ssx3_game_view_target_height_tuning){0x1.90375cp+5f,0x1.49ff5ap+1f,0x1.bf4738p+3f,0x1.57f5e8p+3f,0x1.d92f8ap-1f};
 f->motion_distance=0x1.4fe4a6p+7f;f->motion=(struct ssx3_game_view_motion_parameters){0x1.e0edb4p+0f,0x1.a25726p-4f,0x1.b850c2p-1f};
 struct ssx3_game_view_chase_tuning *mid=&p->mid_chase;*mid=*d;
 mid->distance=(struct ssx3_game_view_distance_tuning){0x1.158acep+9f,0x1.719844p+3f,0x1.32bf1cp+6f,0x1.330e12p+8f,0x1.c44f9cp+0f,0x1.d913a6p-1f,0x1.d098b2p-1f};
 mid->height=(struct ssx3_game_view_height_tuning){0x1.8a9b6cp+3f,0x1.505d26p+6f,0x1.352552p+5f,0x1.768474p+6f,p->height_smoothing};
 mid->fov.scale=0x1.b6a1c2p-1f;
 mid->target_height=(struct ssx3_game_view_target_height_tuning){-0x1.176058p+3f,0x1.009ba2p+6f,0x1.d0eb54p+5f,0x1.7b9c76p+2f,0x1.d92f8ap-1f};
 mid->motion_distance=0x1.90a98cp+7f;mid->motion=(struct ssx3_game_view_motion_parameters){0x1.e0edb4p+0f,0x1.5d891ep-2f,0x1.bc0dap-1f};
 mid->side_offset=0x1.2d82e8p-2f;mid->target_shift=0x1.4debb2p-1f;
 struct ssx3_game_view_chase_tuning *compass=&p->compass_chase;*compass=*d;
 compass->distance=(struct ssx3_game_view_distance_tuning){0x1.646cd8p+8f,0.0f,0x1.32bf1cp+6f,0.0f,0x1.aef9a4p+0f,0x1.d913a6p-1f,0x1.d098b2p-1f};
 compass->height=(struct ssx3_game_view_height_tuning){0.0f,-0x1.513548p+7f,0.0f,0.0f,p->height_smoothing};
 compass->fov.scale=0x1.f123a2p-1f;
 compass->target_height=(struct ssx3_game_view_target_height_tuning){-0x1.faed9cp-3f,0x1.19ebcep-7f,0x1.0881f4p-3f,0x1.cc504cp-3f,0x1.d92f8ap-1f};
 compass->motion_distance=0.0f;compass->motion=(struct ssx3_game_view_motion_parameters){0x1.e0edb4p+0f,0x1.97595cp-3f,0x1.bc0dap-1f};
 compass->initial_height=0.0f;compass->path=SSX3_CHASE_COMPASS;
 struct ssx3_game_view_chase_tuning *back=&p->look_back_chase;*back=*d;
 back->distance=(struct ssx3_game_view_distance_tuning){0x1.82665p+7f,0.0f,0x1.32bf1cp+6f,0.0f,0x1.c44f9cp+0f,0x1.d913a6p-1f,0x1.d098b2p-1f};
 back->height=(struct ssx3_game_view_height_tuning){0.0f,0x1.3e42a6p+0f,0.0f,0.0f,p->height_smoothing};
 back->fov.scale=0x1.fc4d1cp-1f;
 back->target_height=(struct ssx3_game_view_target_height_tuning){0x1.71448ep-1f,0x1.62a28cp-7f,0x1.c65facp-3f,0x1.15cb48p-1f,0x1.d92f8ap-1f};
 back->initial_height=0.0f;back->path=SSX3_CHASE_LOOK_BACK;
 back->side_offset=0x1.13a15p-3f;back->target_shift=0x1.c432bap+0f;
 p->idle.target_height=0x1.afdbccp+3f;
 p->idle.eye_height=0x1.903334p+6f;
 p->idle.zoom=0x1.54434p+3f;
 p->idle.span=0x1.9p+5f;
 p->lazy.target_height=0x1.2e1d38p+1f;
 p->lazy.range=0x1.686238p+7f;
 p->lazy.near_limit=0x1.782564p+7f;
 p->lazy.far_limit=0x1.83baap+9f;
 p->lazy.far_retention=0x1.b863f2p-1f;
 p->lazy.near_retention=0x1.fbbed8p-1f;
 p->matrix_orbit.height=-0x1.1e9a44p-1f;
 p->matrix_orbit.distance=0x1.b076b2p+7f;
 p->matrix_orbit.rate=0x1.88a7cap+2f;
 p->look_back_extension=0x1.26ef96p+8f;
}
