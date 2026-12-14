#include "gameplay/game_view_script_shake.h"

static int camera33_numeric_probe(struct player_speech_fixture *f)
{
 struct ssx3_render_world *world=f->world.render;
 struct ssx3_game_random *random=&world->random,expected=*random;
 struct ssx3_game_view_script_shake s,a,b;
 fenv_t saved;
 if(fegetenv(&saved))return EIO;
 int error=0;
 ssx3_game_view_script_shake_construct(&s);
 (void)ssx3_game_random_next(&expected);(void)ssx3_game_random_next(&expected);
 ssx3_game_view_script_shake_position(&s,random,-1.0f);
 if(memcmp(random,&expected,sizeof expected)||s.position_strength!=-1.0f||s.position_elapsed!=0.0f){error=EIO;goto done;}
 float draw;
 do{
  uint32_t bits=(ssx3_game_random_next(&expected)&0x7fffffu)|0x3f800000u;
  memcpy(&draw,&bits,sizeof draw);draw=(draw-1.5f)*2.0f;
 }while(draw>-0.5f&&draw<0.5f);
 ssx3_game_view_script_shake_rotation(&s,random,-1.0f);
 if(memcmp(random,&expected,sizeof expected)||s.current[2]!=draw||s.rotation_elapsed!=0.0f){error=EIO;goto done;}
 a=s;b=s;
 ssx3_game_view_script_shake_position(&a,random,1.0f);
 ssx3_game_view_script_shake_position(&b,random,-1.0f);
 ssx3_game_view_script_shake_rotation(&a,random,1.0f);
 ssx3_game_view_script_shake_rotation(&b,random,-1.0f);
 if(memcmp(random,&expected,sizeof expected)){error=EIO;goto done;}
 float positive[4],negative[4];
 ssx3_game_view_script_shake_translation(&a,world,0.0f,0.0f,positive);
 ssx3_game_view_script_shake_translation(&b,world,0.0f,0.0f,negative);
 float pr=ssx3_game_view_script_shake_roll(&a),nr=ssx3_game_view_script_shake_roll(&b);
 if(!isfinite(pr)||pr==0.0f||nr!=-pr){error=EIO;goto done;}
 for(unsigned i=0;i<4;i++)if(!isfinite(positive[i])||negative[i]!=-positive[i]){error=EIO;goto done;}
 if(positive[0]==0.0f&&positive[1]==0.0f&&positive[2]==0.0f){error=EIO;goto done;}
 ssx3_game_view_script_shake_position(&s,random,0.0f);
 ssx3_game_view_script_shake_rotation(&s,random,-0.0f);
 ssx3_game_view_script_shake_translation(&s,world,0.0f,0.0f,positive);
 if(memcmp(random,&expected,sizeof expected)||memcmp(positive,world->zero_vector,sizeof positive)||
    ssx3_game_view_script_shake_roll(&s)!=0.0f||s.position_elapsed!=0.0f||s.rotation_elapsed!=0.0f){error=EIO;goto done;}
 ssx3_game_view_script_shake_position(&s,random,-0.0f);
 ssx3_game_view_script_shake_rotation(&s,random,0.0f);
 ssx3_game_view_script_shake_translation(&s,world,0.0f,0.0f,negative);
 if(memcmp(random,&expected,sizeof expected)||memcmp(negative,world->zero_vector,sizeof negative)||
    ssx3_game_view_script_shake_roll(&s)!=0.0f||s.position_elapsed!=0.0f||s.rotation_elapsed!=0.0f){error=EIO;goto done;}
 for(unsigned i=0;i<2;i++){
  uint32_t bits=i?0x7f800001u:0x7fc00001u;float value;memcpy(&value,&bits,sizeof value);
  ssx3_game_view_script_shake_construct(&s);
  feclearexcept(FE_ALL_EXCEPT);
  ssx3_game_view_script_shake_position(&s,random,value);
  if(!!fetestexcept(FE_INVALID)!=(int)i){error=EIO;goto done;}
  feclearexcept(FE_ALL_EXCEPT);
  ssx3_game_view_script_shake_rotation(&s,random,value);
  if(!!fetestexcept(FE_INVALID)!=(int)i){error=EIO;goto done;}
  feclearexcept(FE_ALL_EXCEPT);
  ssx3_game_view_script_shake_translation(&s,world,0.0f,0.0f,positive);
  pr=ssx3_game_view_script_shake_roll(&s);
  if(!isnan(positive[0])||!isnan(pr)||(i&&!fetestexcept(FE_INVALID))){error=EIO;goto done;}
 }
 fprintf(stderr,"CAMERA33_NUMERIC_PASS real_world_rng finite_negative_zero_nan_component_methods\n");
done:
 if(fesetenv(&saved)&&!error)error=EIO;
 if(error)fprintf(stderr,"CAMERA33_NUMERIC error=%d\n",error);
 return error;
}
static int camera33_numeric_pose(struct player_speech_fixture *f,struct ssx3_player_human *human,
 struct ssx3_command_banks *banks,struct ssx3_game_view *view,struct ssx3_game_view_algorithm *algorithm)
{
 struct ssx3_game_view_script_shake *s=ssx3_game_view_algorithm_script_shake(algorithm);
 struct ssx3_render_world *world=f->world.render;
 struct ssx3_renderer *renderer=world->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 if(!s)return EBUSY;
 fenv_t saved;if(fegetenv(&saved))return EIO;
 int error=0,pushed=0;
 for(unsigned n=0;n<5;n++){
  ssx3_game_view_script_shake_rotation(s,&world->random,-1.0f);
  if(s->rotation_elapsed==0.0f)break;
 }
 if(s->rotation_elapsed!=0.0f){error=EIO;goto done;}
 float prior_orientation[4];
 for(unsigned phase=0;phase<2;phase++){
  float value=phase?1.0f:-1.0f;
  ssx3_game_view_script_shake_position(s,&world->random,value);
  ssx3_game_view_script_shake_rotation(s,&world->random,value);
  float roll=ssx3_game_view_script_shake_roll(s);
  if(!isfinite(roll)||roll==0.0f){error=EIO;goto done;}
  error=ssx3_game_view_script_commit(view);if(error)goto done;
  for(unsigned i=0;i<4;i++)if(!isfinite(view->camera.position[i])||!isfinite(view->camera.orientation[i])){error=EDOM;goto done;}
  if(!phase)memcpy(prior_orientation,view->camera.orientation,sizeof prior_orientation);
  else if(!memcmp(prior_orientation,view->camera.orientation,sizeof prior_orientation)){error=EIO;goto done;}
  if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}pushed=1;
  error=ssx3_game_view_apply(view,&render->view);if(error)goto done;
  unsigned bank=(unsigned)(renderer->frame_number%2);size_t before=banks->bank[bank].used;
  ssx3_menu_scene_draw(human->player.scene_lifetime,renderer,banks,0,1,1);
  if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;goto done;}
  ssx3_native_renderer_frame(renderer,banks);
  if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
  if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}pushed=0;
 }
 for(unsigned i=0;i<2;i++){
  uint32_t bits=i?0x7f800001u:0x7fc00001u;float value;memcpy(&value,&bits,sizeof value);
  feclearexcept(FE_ALL_EXCEPT);
  ssx3_game_view_script_shake_position(s,&world->random,value);
  ssx3_game_view_script_shake_rotation(s,&world->random,value);
  if(!!fetestexcept(FE_INVALID)!=(int)i){error=EIO;goto done;}
  float movement[4];
  ssx3_game_view_script_shake_translation(s,world,0.0f,0.0f,movement);
  float roll=ssx3_game_view_script_shake_roll(s);
  if(!isnan(movement[0])||!isnan(roll)){error=EIO;goto done;}
  struct ssx3_game_view_algorithm_sample sample;
  int sample_error=ssx3_game_view_algorithm_sample(algorithm,world,&sample);
  if(sample_error&&sample_error!=EDOM){error=sample_error;goto done;}
  if(!sample_error){int finite=1;
   for(unsigned k=0;k<4;k++)if(!isfinite(sample.position[k])||!isfinite(sample.orientation[k]))finite=0;
   if(finite){error=EIO;goto done;}
  }
 }
 fprintf(stderr,"CAMERA33_OWNED_NUMERIC_POSE_PASS finite_roll_view_mesh nonfinite_before_graphics\n");
done:
 if(pushed&&!ssx3_renderer_view_stack_pop(renderer,&render->view)&&!error)error=EIO;
 if(!error)error=ssx3_game_view_update(view);
 if(fesetenv(&saved)&&!error)error=EIO;
 return error;
}
