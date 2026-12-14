#include "physics/player_board_trail_tuning.h"
void ssx3_player_board_trail_tuning_initialize(struct ssx3_player_board_trail_tuning *o)
{
 *o=(struct ssx3_player_board_trail_tuning){
  .width_ac=0x1.4p+2f,.width_b0=0x1.733334p+1f,.rate_b4=0x1.2p+3f,.rate_b8=0x1.99999ap-3f,
  .surface_default=0x1.4p+2f,.surface_1=0.0f,.surface_2=-0x1.4p+4f,.surface_3=-0x1.4p+5f,
  .draw_parameter=0x1.f4p+9f,.random_range=0x1.8p+1f,.clearance=0.0f,.join_distance=0x1.4p+2f,
  .uv={.left=0.0f,.middle=0x1.8p-2f,.right=0x1p-2f},.history_limit=6,.fade_count=16
 };
}
