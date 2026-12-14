#include "media/title_data.h"
#include "player/state/process.h"
#include "player/physics/computer_input.h"
#include <string.h>
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <fenv.h>
#include <math.h>
#include <xmmintrin.h>
static const uint32_t computer_defaults[96]={
 0x42480000u,0x3dcccccdu,0x3ca3d70au,0x3f7ae148u,0x42c80000u,0x3f800000u,
 0x41a00000u,0x42c80000u,0x42c80000u,0x41f00000u,0x42c80000u,0x42700000u,
 0x42c80000u,0x40000000u,0x3dcccccdu,0x3e800000u,0x42c80000u,0x42add4afu,
 0x42a0c73eu,0x429f331eu,0x424c07c2u,0x4289cd6fu,0x423a6858u,0x42635f4fu,
 0x416002dfu,0x4229c3a1u,0x42c80000u,0x42a7c942u,0x425f384bu,0x42814990u,
 0x42210031u,0x4270049bu,0x4178ad45u,0x42500513u,0x40fe8dfcu,0x420c14c0u,
 0x43e10000u,0x43d48000u,0x43bb8000u,0x43a28000u,0x43960000u,0x42c80000u,
 0x42c80000u,0x42a9ff07u,0x42a55d6fu,0x4295ff59u,0x428da50fu,0x425bfbbcu,
 0x426fc6b9u,0x41efd9fau,0x423bfebeu,0x43fa0000u,0x43ed8000u,0x43c80000u,
 0x43bb8000u,0x43a28000u,0x43ed8000u,0xc3f859c8u,0x43e10000u,0xc42f0000u,
 0x43c80000u,0xc44bed8eu,0x43bb8000u,0xc448cd8eu,0x43a28000u,0xc4674000u,
 0x41c80000u,0x42480000u,0x3f8ccccdu,0x3f8ccccdu,0x3e4ccccdu,0x40000000u,
 0x43340000u,0x3f99999au,0x3f0ccccdu,0x42480000u,0x42480000u,0x43480000u,
 0x406ccccdu,0x3e800000u,0x40000000u,0x41eff9cbu,0x41401245u,0x3f801b5cu,
 0x41c80000u,0x42f00000u,0x3cc47e85u,0x3ba3d70au,0x3f800000u,0x4020057eu,
 0x3fa66293u,0x3e19999au,0x4254035eu,0x453b7f15u,0x3f7aaaabu,0x3d4ccccdu,
};
int ssx3_player_computer_tuning_initialize(struct ssx3_player_process *p)
{
 if(!p)return EINVAL;
 if(p->computer_tuning_prepared)return EBUSY;
 memcpy(&p->computer_brake_threshold_2ef768,computer_defaults,4);
 memcpy(p->computer_steering_tuning,computer_defaults+1,sizeof p->computer_steering_tuning);
 memcpy(p->computer_tuning,computer_defaults+14,sizeof p->computer_tuning);
 p->computer_tuning_prepared=1;return 0;
}
int ssx3_player_computer_tuning_decode(struct ssx3_player_process *p,const void *image,size_t bytes)
{
 struct ssx3_title_data t;
 if(ssx3_title_data_open(&t,image,bytes))return EINVAL;
 const unsigned char *values=ssx3_title_data_field(&t,0x2ef768,sizeof computer_defaults,NULL);
 if(!values||memcmp(values,computer_defaults,sizeof computer_defaults))return EINVAL;
 return ssx3_player_computer_tuning_initialize(p);
}
/* 21D280 binds the typed Source 15C50 entry. */
void ssx3_player_process_construct(struct ssx3_player_process *p)
{
 p->trail_disabled_378c28=0;
 p->wake_disabled_378c38=0;p->draw_parameter_315ca0=0;p->shadow_padding_30a458=70.0f;
 p->computer_action_probability_315c40=p->computer_special_probability_315c44=0.0f; /* Source BSS */
 /* 21D280 installs 15C50 in the real process callback cell. */
 ssx3_player_computer_stages_init(p);
 p->computer_initial_input_stage=p->computer_stages[1];
 p->danger_surface_blend=0x1.333334p-3f;p->danger_surface_degrees=0x1.a806bcp+5f;
 p->focus_reach[0]=p->focus_reach[1]=p->focus_reach[2]=15000.0f;p->focus_reach[3]=0.0f;
 p->effect_decay_one=0x1.47ae14p-8f;p->effect_decay_two=0x1.88fd0ap-6f;
 static const uint32_t surface_sound_data[14]={0x3c978d50u,0x3dc1bfecu,0x3eafb56fu,0x3f3334efu,0x3f800000u,0x3d4ccccdu,0x3f800000u,0x3f000000u,0x3f000000u,0x3f000000u,0x3f4e3187u,0x3f000000u,0x3f733333u,0x3f000000u};
 memcpy(p->surface_sound_tuning_2ffe7c,surface_sound_data,sizeof surface_sound_data);
 p->surface_sound_pitch_343338=0.0f; /* process BSS */
 p->rider_nonhuman_sound_range=100.0f; /* 2FFDA0; distinct from 2FFD9C. */
 static const uint32_t ground_sound_data[15]={0x3980b51cu,0x3b275a77u,0x3cdcd0c1u,0x3e199c2bu,0x3e4cc18bu,0x3d4ccccdu,0x3f80027fu,0x3dcccccdu,0x3f99999au,0x3e19999au,0x3fc00000u,0x3e4ccccdu,0x40000000u,0x3e800000u,0x40000000u};
 memcpy(p->ground_sound_tuning_2ffda8,ground_sound_data,sizeof ground_sound_data);
 static const uint32_t surface_alternate[30]={0x3c978d50u,0x3dcccccdu,0x3f000000u,0x3f3334dcu,0x3f73753eu,0x3e1f4c3cu,0x3f7ffdedu,0x3f800000u,0x3f6f95aeu,0x3f000000u,0x3f400000u,0x3f4ccccdu,0x3f264ec9u,0x3f733333u,0x3f000000u,0x3c978d50u,0x3dcccccdu,0x3f000000u,0x3f19999au,0x3f733333u,0x3d4ccccdu,0x3f800000u,0x3e4ccccdu,0x3f666666u,0x3f000000u,0x3f400000u,0x3f4ccccdu,0x3f266666u,0x3f733333u,0x3f000000u};
 static const uint32_t edge_alternate[25]={0x3c23d70au,0x3e800114u,0x3f000062u,0x3f666666u,0x3f800000u,0x3d4ccccdu,0x3f19e547u,0x3e4ccccdu,0x3f000000u,0x3f000000u,0x3f1139c5u,0x3f4ccccdu,0x3f000000u,0x3f733333u,0x3f000000u,0x3d4ccccdu,0x3f800000u,0x3e1e2663u,0x3f000000u,0x3f000000u,0x3f000000u,0x3f4ccccdu,0x3f800b9du,0x3f733333u,0x3f000000u};
 memcpy(p->surface_sound_alternate_2ffeb4,surface_alternate,sizeof surface_alternate);
 memcpy(p->edge_sound_alternate_2ffe18,edge_alternate,sizeof edge_alternate);
 static const uint32_t edge_sound_data[13]={0x3c2488abu,0x3e800017u,0x3efff397u,0x3f423f1bu,0x3f800000u,0x3f800000u,0x3f000000u,0x3efff98eu,0x3f000000u,0x3f4ccccdu,0x3f000000u,0x3f800000u,0x3f000000u};
 memcpy(p->edge_sound_tuning_2ffde4,edge_sound_data,sizeof edge_sound_data);
 p->edge_sound_pitch_343330[0]=p->edge_sound_pitch_343330[1]=0.0f;
 /* 224F50 writes all four lanes of this process-lifetime vector. */
 p->impact_zero_direction[0]=p->impact_zero_direction[1]=
  p->impact_zero_direction[2]=p->impact_zero_direction[3]=0.0f;
 p->external_impulse_extent=120.0f;
 /* Original initialized data: each pointer cell retains its own mutable
  * target; an indirect tuning writer may later retarget a cell. */
 static const uint32_t ground_curves[13][8]={
  {0x00000000u,0x3e4ccccdu,0x42221206u,0x3f4e38b9u,0x424bc7c8u,0x3eb64fdbu,0x42f00000u,0x3e80155du}, /* 2F0480 -> 310310 */
  {0x00000000u,0x41f3fbe7u,0x41a00000u,0x41f3fbe7u,0x42480000u,0x41f3fbe7u,0x42f00000u,0x41f3fbe7u}, /* 2F0484 -> 2F04F8 */
  {0x00000000u,0x4223d6a1u,0x41a69f56u,0x41200000u,0x424855b5u,0x41200000u,0x42f00000u,0x41200000u}, /* 2F0488 -> 310350 */
  {0x00000000u,0x3f800000u,0x41a00000u,0x3f800000u,0x42480000u,0x3f800000u,0x42f00000u,0x3f800000u}, /* 2F048C -> 2F0518 */
  {0x00000000u,0x3f87dc48u,0x41a53d08u,0x3f8d21ffu,0x42880000u,0x3f82edbbu,0x42f00000u,0x3f800000u}, /* 2F0490 -> 310370 */
  {0x00000000u,0x3e4ccccdu,0x41a00000u,0x3f333333u,0x42480000u,0x3f4ccccdu,0x42f00000u,0x3f800000u}, /* 2F0494 -> 2F053C */
  {0x00000000u,0x3fe019e3u,0x42458069u,0x3fde0fe4u,0x429ff141u,0x3fe022bcu,0x42f00000u,0x3f6298bbu}, /* 2F0498 -> 310330 */
  {0x00000000u,0x3f2e7ea6u,0x41a00000u,0x3f2e7ea6u,0x42480000u,0x3f2e7ea6u,0x42f00000u,0x3f2e7ea6u}, /* 2F049C -> 2F055C */
  {0x00000000u,0x3f4dd0fau,0x422063d7u,0x3f439d1bu,0x42b5cfabu,0x3f43fe8fu,0x42f00000u,0x3f3334e7u}, /* 2F04A0 -> 3103D0 */
  {0x00000000u,0x3f501798u,0x41a00000u,0x3f501798u,0x42480000u,0x3f501798u,0x42f00000u,0x3f501798u}, /* 2F04A4 -> 2F057C */
  {0x00000000u,0x3f737c03u,0x423671f9u,0x3f73f195u,0x42c87439u,0x3f735771u,0x42f00000u,0x3f6741c0u}, /* 2F04A8 -> 3103B0 */
  {0x00000000u,0x3f800000u,0x41a00000u,0x3f800000u,0x42480000u,0x3f800000u,0x42f00000u,0x3f800000u}, /* 2F04AC -> 2F059C */
  {0x00000000u,0x00000000u,0x41b4ecc0u,0x00000000u,0x4226daa0u,0x00000000u,0x42f00000u,0x00000000u}, /* 2F04B0 -> 310390 */
 };
 memcpy(p->ground_curve_storage,ground_curves,sizeof ground_curves);
 for(unsigned i=0;i<13;i++)p->ground_curve_cells[i]=&p->ground_curve_storage[i];
 p->ground_steer_denominator=0x1.fdbb1ap-1f;
 static const uint32_t ground_tuning_04bc[15]={0x404006e5u,0x3f1996deu,0x3f8eaf70u,0x4479fd71u,0x43fa0369u,0x420b5da4u,0x3f800000u,0x00000000u,0x3e4ccccdu,0x41800000u,0x3e4ccccdu,0x42a00000u,0x3f800000u,0x42f00000u,0x3f800000u};
 memcpy(p->ground_tuning_04bc,ground_tuning_04bc,sizeof ground_tuning_04bc);
 static const uint32_t ground_tuning_05b8[17]={0x3f800000u,0x4512e000u,0x448398cbu,0x408046c2u,0x3f6b851fu,0x3f4cce12u,0x4261a6e4u,0x3effff5cu,0x3e2e0cf5u,0x3f800e96u,0x3f800000u,0x3f800000u,0x3fa8e28fu,0x3f800000u,0x3fbb28f1u,0x3f800000u,0x40000000u};
 memcpy(p->ground_tuning_05b8,ground_tuning_05b8,sizeof ground_tuning_05b8);
 p->air_collision_selector=3u;
 p->ground_collision_selector=3u;
 p->air_landing_thresholds[0]=80.0f;p->air_landing_thresholds[1]=45.0f;
 p->air_landing_alignment=0x1.666176p-1f;p->air_landing_stat_scale=0x1.4ccc36p+0f;
 p->impact_mode1_side_limit=0x1.dfd84ap+3f;p->impact_mode1_forward_limit=0x1.e000a2p+4f;
 p->impact_side_limit=0x1.8fff68p+5f;p->impact_forward_limit=0x1.2bfc16p+6f;
 p->impact_speed_limit=0x1.15c71cp+11f;
 p->bailout_rate_decay=0x1.003244p-2f;
 p->bailout_rate_boost[0]=0x1.000c4p+3f;p->bailout_rate_boost[1]=0x1.100ab8p+4f;p->bailout_rate_boost[2]=0x1.1005aap+5f;
 /* Authenticated initialized data2EF8E0,2EF8DC,2F0468,2F04B8,2FFF2C.
  * Hex floats retain the actual source words, not rounded prose values. */
 p->placement_radius=0x1.f55556p-1f;
 p->special_lift=0x1.76fe2ap+11f;
 p->contact_extent=0x1.ep+6f;
 p->ground_min_factor=0x1.666666p-1f;
 p->script_listener_range=0x1.ep+4f;
 static const float wipeout_curve[10]={500,1000,1500,2000,2500,60,75,90,100,127};
 memcpy(p->wipeout_sound_curve,wipeout_curve,sizeof wipeout_curve);
 p->wipeout_sound_range[0]=0x1.dff6a2p+4f;p->wipeout_sound_range[1]=100.0f;
 static const float peer_curve[10]={100.0f,1000.0f,2000.0f,4000.0f,4000.0f,20.0f,70.0f,100.0f,127.0f,127.0f};
 memcpy(p->peer_sound_curve,peer_curve,sizeof peer_curve);p->peer_sound_listener_range=100.0f;
 p->crash_sound_listener_range=100.0f;
 p->contact_speech_minimum_depth=0x1.000432p+2f;
 /*2F0230..240 and2EF92C/930, read afresh by39650/39860/2C950. */
 p->start_input_level=0x1.3d70a4p-1f;p->start_response=4.5f;
 p->start_minimum_step=0x1.99999ap-3f;p->start_pump_gain=73.0f;p->start_speed=20.0f;
 p->control_camera_rate=0x1.8001cap+2f;p->control_bend_rate=0x1.3ff7a2p+1f;
 /*2EF918..928/950..954, read afresh by2CBC0/2C7C0/2C8D0. */
 p->control_boost_drain=0x1.724f9ep-4f;
 p->control_steer_rate=0x1.8013bp+3f;p->control_steer_limit=0x1.c009e8p+3f;
 p->control_steer_speed=0x1.900deap+4f;p->control_steer_surface=0x1.8323fep-1f;
 p->control_29c_rate=7.0f;p->control_29c_limit=8.0f;
 p->lean_exit_rate=1.0f;
 /*2F01C0/C8 ->3102D0/F0, plus2F01D0/D4/D8. */
 p->lean_balance_curve[0]=(struct ssx3_player_balance_curve){.point={{0.0f,0.2f},{0.4f,0.4f},{0.6f,0.4f},{1.0f,0.2f}}};
 p->lean_balance_curve[1]=(struct ssx3_player_balance_curve){.point={{0.0f,0.3f},{0.4f,0.6f},{0.6f,0.6f},{1.0f,0.3f}}};
 p->lean_balance_ramp_seconds=1.0f;p->lean_balance_curve_seconds=0x1.3ffc54p+2f;
 p->lean_balance_bailout_seconds=1.0f;
 p->nearby_reaction_distance=p->nearby_look_distance=1000.0f;
 p->score_gain_multiplier=1.0f;
 /*2F0414/424/420;2F0400 uses the existing shared render-world cell. */
 p->trick_score_base=1.0f;p->trick_score_stat_multiplier=0x1.4cc526p+0f;
 p->air_tuning_3f8=0x1.999346p-1f;p->air_tuning_3fc=0x1.ffefa2p+0f;
 p->air_tuning_404=0x1.7ff19p+1f;p->air_tuning_408=0x1.000452p+1f;
 p->air_tuning_40c=0x1.3fffep+2f;p->air_tuning_410=0x1.e00468p+2f;
 p->air_tuning_418=0x1.7ffa54p+1f;p->air_tuning_41c=0x1.800bfap+1f;
 p->air_tuning_428=0x1.59788ap+0f;p->air_tuning_42c=0x1.921fb6p-1f;
 p->air_tuning_430=0x1.657184p-4f;p->air_tuning_434=0x1.becde6p+0f;
 p->air_tuning_438=0x1.becde6p+0f;p->air_tuning_43c=0x1.657184p-2f;
 p->air_tuning_440=0x1.921fb6p+2f;p->air_tuning_444=0x1.921fb6p+2f;p->air_tuning_448=0x1.921fb6p-1f;
 p->air_rotation_minimum=0x1.1ffa74p+2f;
 p->air_rotation_animation_multiplier=0x1.8010fcp+0f;
 p->air_rotation_exit_multiplier=0x1.8004fcp-1f;
 p->bailout_selector=0xffu;p->bailout_recovery_selector=0xffu;
 p->mode4_tuning[0]=0x1.324p+11f;p->mode4_tuning[1]=0x1.ccccccp+0f;
 p->mode4_tuning[2]=0x1.333334p-2f;p->mode4_tuning[3]=0x1.4p+1f;
 p->mode4_tuning[4]=0x1p+1f;p->mode4_tuning[5]=0x1.5335b2p+1f;
 p->board_contact_extent=120.0f;
 static const uint32_t jump_animation[9][5]={
  {0xf5u,0xf5u,0xf5u,0x107u,0x102u},
  {0xf7u,0xffu,0xffu,0x109u,0x104u},
  {0xfdu,0xfdu,0xfdu,0x109u,0x104u},
  {0xf8u,0x100u,0x100u,0x10au,0x106u},
  {0xfcu,0xfcu,0xfcu,0x108u,0x103u},
  {0xfbu,0xfbu,0xfbu,0x109u,0x104u},
  {0xf9u,0x101u,0x101u,0x10bu,0x105u},
  {0xfau,0xfau,0xfau,0x108u,0x103u},
  {0xf6u,0xfeu,0xfeu,0x108u,0x103u},
 };
 memcpy(p->jump_animation,jump_animation,sizeof jump_animation);
 static const uint32_t release[9][5]={
  {0x10cu,0x10cu,0x10cu,0x11au,0x115u},
  {0x10eu,0x10eu,0x10eu,0x11cu,0x117u},
  {0x114u,0x114u,0x114u,0x11cu,0x117u},
  {0x10fu,0x10fu,0x10fu,0x11du,0x119u},
  {0x113u,0x113u,0x113u,0x11bu,0x116u},
  {0x112u,0x112u,0x112u,0x11cu,0x117u},
  {0x110u,0x110u,0x110u,0x11eu,0x118u},
  {0x111u,0x111u,0x111u,0x11bu,0x116u},
  {0x10du,0x10du,0x10du,0x11bu,0x116u},
 };
 memcpy(p->jump_release_animation,release,sizeof release);
 p->jump_orientation_rate[0]=0x1.400072p+2f;p->jump_orientation_rate[1]=0x1.40017ap+2f;
 p->submode11_exit_step=0x1.99999cp-5f; /*bits3D4CCCCE. */
 p->player_impact_weight_scale=0x1.400afcp+1f;p->player_impact_special_scale=0x1.0001ep+2f;
 p->player_impact_minimum=0x1.3ff66ep+5f;p->player_impact_bailout=0x1.2bfcacp+9f;
 p->proximity_reset_limits[0]=-0x1.f400000000000p+8f;
 p->proximity_reset_limits[1]=0x1.f400000000000p+8f;
 p->special_trick_return_rate=0x1.dddde0p-5f;
 p->landing_transition_step=0x1.111112p-4f;
 p->contact_recovery_return_rate=0x1.111112p-5f;
 p->contact_recovery_speed=0x1.15c71cp+8f;
 p->recovery_track_ahead=796.0f;p->recovery_lift[0]=200.0f;p->recovery_lift[1]=1000.0f;
 p->ground_animation_rate=0x1.111112p-5f;
 p->air_input_rate[0]=p->air_input_rate[1]=p->air_input_rate[2]=0x1.99999cp-5f;
 p->trick_animation_return_rate=0x1.111112p-5f;
 static const float wall_exit[10]={2.0f,0.7f,5.0f,15.0f,30.0f,10.0f,15.0f,0.7f,15.0f,5.0f};
 memcpy(p->wall_exit_tuning,wall_exit,sizeof wall_exit);
 /*315E50/54 are actual BSS cells, outside36420's48-float table. */
 p->wall_exit_vertical[0]=p->wall_exit_vertical[1]=0.0f;p->wall_flight_speed=120.0f;
 p->wall_high_speed=80.0f;
 static const float wall_balance[7]={0x1.00af6ep-1f,0x1.40038ep+2f,1.0f,1.5f,4.0f,5.5f,3.0f};
 memcpy(p->wall_balance,wall_balance,sizeof wall_balance);
 p->wall_probe_distance=300.0f;
 p->jump_charge=1.0f;
 p->jump_minimum=0x1.a01b22p+3f;p->jump_maximum=0x1.980beep+4f;
 p->jump_speed=0x1.17fcf2p+5f;p->jump_fixed=0x1.81814ap-8f;
 p->jump_wall_retention=0x1.999666p-1f;
 p->jump_ground_full_seconds=0x1.59a24cp+0f;p->jump_ground_low_seconds=0x1.13e908p-1f;
 p->jump_ground_minimum=0x1.63526ep-1f;
 ssx3_player_speed_table_initialize(p);
}
void ssx3_player_speed_table_initialize(struct ssx3_player_process *p)
{
 static const int surface[3]={20,11,0},boost[4]={20,15,10,0};
 for(unsigned stat=0;stat<2;stat++)for(unsigned material=0;material<3;material++)
  for(unsigned level=0;level<4;level++)for(unsigned lean=0;lean<2;lean++)
   p->speed_table[stat][material][level][lean]=(float)(120-(stat?0:5)-surface[material]-boost[level]-(lean?0:5));
}

/* 224830 -> 1B1FE0: the one shared 640-entry sine table. Each index is
 * first stored to F32, then the PC24 product/division is stored before FSIN.
 * 378E80 addresses lane128 of this same backing. */
int ssx3_player_process_initialize_sine(struct ssx3_player_process *p)
{
 if(!p)return EINVAL;
 if(fegetround()!=FE_TONEAREST||(_mm_getcsr()&~0x3fu)!=0x9f80u)return EDOM;
 for(int32_t i=0;i<640;i++){
  float index=ssx3_native_original_i32_f32(i);
  double angle=ssx3_native_pc24_mul_pair_extended(index,0x1.921fb4p+2f);
  angle=ssx3_native_pc24_divide_memory(angle,512.0f);
  float stored=ssx3_native_pc24_store_extended(angle);
  float value=ssx3_native_original_sin_f32(stored);
  if(!isfinite(value))return EDOM;
  p->sine_table[i]=value;
 }
 return 0;
}
