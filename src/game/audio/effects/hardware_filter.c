#include "audio/effects/hardware_filter.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <stdlib.h>

/* 1972B0's signed mode-1 cutoff table. The state-variable recurrence is a
 * modern native DSP policy corresponding to the documented mode; it is not
 * a claim of bit-identical MCPX arithmetic. */
static const int16_t cutoff_table[256]={
 -32768, -32355, -28259, -25863, -24163, -22844, -21767, -20856,
 -20067, -19371, -18749, -18186, -17671, -17199, -16761, -16353,
 -15972, -15614, -15276, -14957, -14654, -14366, -14091, -13829,
 -13577, -13336, -13105, -12882, -12667, -12460, -12260, -12067,
 -11879, -11698, -11522, -11351, -11184, -11023, -10866, -10712,
 -10563, -10418, -10276, -10137, -10001, -9869, -9739, -9613,
 -9489, -9367, -9248, -9132, -9018, -8905, -8795, -8687,
 -8581, -8477, -8375, -8275, -8176, -8079, -7983, -7889,
 -7797, -7705, -7616, -7528, -7441, -7355, -7270, -7187,
 -7105, -7024, -6945, -6866, -6788, -6712, -6636, -6562,
 -6488, -6415, -6343, -6272, -6202, -6133, -6065, -5997,
 -5930, -5864, -5799, -5735, -5671, -5608, -5545, -5484,
 -5423, -5362, -5303, -5243, -5185, -5127, -5070, -5013,
 -4957, -4901, -4846, -4791, -4737, -4684, -4631, -4578,
 -4526, -4475, -4424, -4373, -4323, -4273, -4224, -4175,
 -4127, -4079, -4031, -3984, -3937, -3891, -3845, -3799,
 -3754, -3709, -3664, -3620, -3576, -3533, -3490, -3447,
 -3405, -3363, -3321, -3279, -3238, -3197, -3157, -3117,
 -3077, -3037, -2998, -2959, -2920, -2881, -2843, -2805,
 -2767, -2730, -2693, -2656, -2619, -2583, -2547, -2511,
 -2475, -2440, -2405, -2370, -2335, -2300, -2266, -2232,
 -2198, -2165, -2131, -2098, -2065, -2032, -2000, -1968,
 -1935, -1903, -1872, -1840, -1809, -1778, -1747, -1716,
 -1685, -1655, -1625, -1595, -1565, -1535, -1505, -1476,
 -1447, -1418, -1389, -1360, -1332, -1304, -1275, -1247,
 -1219, -1192, -1164, -1137, -1109, -1082, -1055, -1029,
 -1002, -975, -949, -923, -897, -871, -845, -819,
 -794, -768, -743, -718, -693, -668, -643, -619,
 -594, -570, -546, -522, -498, -474, -450, -426,
 -403, -380, -356, -333, -310, -287, -264, -242,
 -219, -197, -174, -152, -130, -108, -86, -64,
 -43, -21, 0, 0, 0, 0, 0, 0,
};
struct ssx3_audio_hardware_filter {float low,band,frequency;};
int ssx3_audio_hardware_filter_set(struct ssx3_audio_hardware_filter **slot,int32_t cutoff)
{
 if(!slot||cutoff<0)return EINVAL;
 if(cutoff>8160)cutoff=8160;
 float frequency=powf(2.0f,(float)cutoff_table[(unsigned)cutoff>>5]/4096.0f);
 if(frequency<0.003906f)frequency=0.003906f;if(frequency>1.0f)frequency=1.0f;
 if(!*slot){*slot=calloc(1,sizeof **slot);if(!*slot)return ENOMEM;}
 (*slot)->frequency=frequency;return 0;
}
int ssx3_audio_hardware_filter_process(struct ssx3_audio_hardware_filter *f,float *pcm,size_t count)
{
 if(!f||(!pcm&&count))return EINVAL;
 for(size_t i=0;i<count;i++)if(!isfinite(pcm[i]))return EDOM;
 const float input_gain=0x1.6da422p-1f; /* sqrt(0.51), rounded F32 */
 float low=f->low,band=f->band;
 for(size_t i=0;i<count;i++){
  float cubic=ssx3_native_original_mul_f32(ssx3_native_original_mul_f32(band,band),band);
  band=ssx3_native_original_sub_f32(band,ssx3_native_original_mul_f32(cubic,0.001f));
  float input=ssx3_native_original_mul_f32(pcm[i],0x1p-15f);
  float high=ssx3_native_original_sub_f32(ssx3_native_original_sub_f32(ssx3_native_original_mul_f32(input,input_gain),low),band);
  band=ssx3_native_original_add_f32(band,ssx3_native_original_mul_f32(f->frequency,high));
  low=ssx3_native_original_add_f32(low,ssx3_native_original_mul_f32(f->frequency,band));
  float output=low;if(output>1.0f)output=1.0f;else if(output< -1.0f)output= -1.0f;
  pcm[i]=ssx3_native_original_mul_f32(output,32768.0f);
 }
 f->low=low;f->band=band;return 0;
}
void ssx3_audio_hardware_filter_close(struct ssx3_audio_hardware_filter **p)
{if(p){free(*p);*p=NULL;}}
