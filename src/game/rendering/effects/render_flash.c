#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <stdint.h>
#include <string.h>

static float f32_bits(uint32_t bits)
{float value;memcpy(&value,&bits,sizeof value);return value;}
static int32_t signed_bits(uint32_t bits)
{int32_t value;memcpy(&value,&bits,sizeof value);return value;}

/* Image data for the one process owner; the ordinary configuration
 * producers mutate these same native fields. */
void ssx3_render_flash_initialize(struct ssx3_render_flash *f)
{
 memset(f,0,sizeof *f);f->enabled=1;f->frame_override=-1;
 f->phase_length[0]=2;f->phase_length[1]=2;f->phase_length[2]=2;f->phase_length[3]=7;
 f->phase=-1;f->countdown=-1;
 f->phase_strength[0]=f32_bits(UINT32_C(0x3ecccccd));
 f->phase_strength[1]=1.0f;f->phase_strength[2]=0.5f;
 static const uint32_t colors[3][3]={
  {UINT32_C(0x3fcac083),UINT32_C(0x3ff3d70a),UINT32_C(0x3fffbe77)},
  {UINT32_C(0x3eaaa64c),UINT32_C(0x3edc28f6),UINT32_C(0x3ffeb852)},
  {UINT32_C(0x3f400000),UINT32_C(0x3f400000),UINT32_C(0x40000000)}};
 for(unsigned i=0;i<3;i++){
  f->idle_color[i]=1.0f;
  for(unsigned j=0;j<3;j++)f->phase_color[i][j]=f32_bits(colors[i][j]);
 }
}
/* 1B7060: duration is a meaningful game float; countdown is the source
 * 212958 signed low word, not a host rounding cast. */
void ssx3_render_flash_start(struct ssx3_render_world *world,float duration)
{
 struct ssx3_render_flash *f=&world->flash;if(!f->enabled)return;
 f->phase=0;f->output_strength=0.0f;f->duration=duration;
 double value=ssx3_native_pc24_mul_extended(ssx3_native_pc24_load_extended(duration),60.0f);
 value=ssx3_native_pc24_divide_memory(value,33200.0f);
 f->countdown=signed_bits(ssx3_native_pc24_integer_low_word(value));
}
int ssx3_render_flash_take_sound_trigger(struct ssx3_render_world *world)
{
 struct ssx3_render_flash *f=&world->flash;
 if(!f->enabled||f->countdown)return 0;
 f->countdown=-1;return 1;
}
static void publish_color(struct ssx3_render_flash *f,const float color[3],uint32_t mode)
{memcpy(f->output_color,color,3*sizeof(float));f->output_mode=mode;}
static double random_fraction(struct ssx3_game_random *random)
{
 uint32_t bits=(ssx3_game_random_next(random)&UINT32_C(0x007fffff))|UINT32_C(0x3f800000);
 return ssx3_native_pc24_sub_extended(f32_bits(bits),1.0f);
}
/* 1B6F90/A0/B0 return a retained product; their callers choose the store. */
double ssx3_render_flash_channel(const struct ssx3_render_world *world,unsigned channel)
{
 return ssx3_native_pc24_mul_pair_extended(world->flash.output_color[channel],world->flash.output_strength);
}
/* 1B70D0 consumes the same process RNG and publishes the color/strength
 * that the scene renderer reads; it advances only at its actual caller. */
void ssx3_render_flash_update(struct ssx3_render_world *world)
{
 struct ssx3_render_flash *f=&world->flash;if(!f->enabled)return;
 if(f->countdown>0)--f->countdown;
 if(f->phase<0){
  double sample=random_fraction(&world->random);
  sample=ssx3_native_pc24_mul_extended(sample,1.0f);
  sample=ssx3_native_pc24_add_registers(sample,ssx3_native_pc24_load_extended(0.0f));
  double strength=ssx3_native_pc24_mul_pair_extended(f->storm_intensity,f->storm_intensity);
  if(ssx3_native_pc24_compare_registers(strength,sample)!=SSX3_NUM_GREATER)return;
  double duration=random_fraction(&world->random);
  duration=ssx3_native_pc24_mul_extended(duration,198000.0f);
  duration=ssx3_native_pc24_add_registers(duration,ssx3_native_pc24_load_extended(2000.0f));
  ssx3_render_flash_start(world,ssx3_native_pc24_store_extended(duration));return;
 }
 uint32_t limit=0;for(unsigned i=0;i<4;i++)limit+=(uint32_t)f->phase_length[i];
 int32_t total=signed_bits(limit);
 if(f->frame_override>=0&&f->frame_override<=total)f->phase=f->frame_override;
 else f->phase=signed_bits((uint32_t)f->phase+1u);
 int32_t first=f->phase_length[0];
 int32_t second=signed_bits((uint32_t)first+(uint32_t)f->phase_length[1]);
 int32_t third=signed_bits((uint32_t)second+(uint32_t)f->phase_length[2]);
 if(f->phase<=first){
  float phase=ssx3_native_original_i32_f32(f->phase);
  float length=ssx3_native_original_i32_f32(first);
  double ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(phase),length);
  f->output_strength=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(ratio,f->phase_strength[0]));
  publish_color(f,f->phase_color[0],5);return;
 }
 if(f->phase<=second){f->output_strength=f->phase_strength[0];publish_color(f,f->phase_color[0],5);return;}
 if(f->phase<=third){f->output_strength=f->phase_strength[1];publish_color(f,f->phase_color[1],22);return;}
 if(f->phase<=total){
  float phase=ssx3_native_original_i32_f32(f->phase);
  double value=ssx3_native_pc24_load_extended(phase);
  for(unsigned i=0;i<3;i++)value=ssx3_native_pc24_sub_memory_extended(value,ssx3_native_original_i32_f32(f->phase_length[i]));
  value=ssx3_native_pc24_divide_memory(value,ssx3_native_original_i32_f32(f->phase_length[3]));
  value=ssx3_native_pc24_subtract_reverse_memory(value,1.0f);
  f->output_strength=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(value,f->phase_strength[2]));
  publish_color(f,f->phase_color[2],5);return;
 }
 f->phase=-1;f->output_strength=0.0f;publish_color(f,f->idle_color,5);
}
