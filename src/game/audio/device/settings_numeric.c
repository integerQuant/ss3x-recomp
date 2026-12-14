#include "audio/device/settings_numeric.h"
#include "services/renderer_numeric.h"
int32_t ssx3_native_audio_output_mode(uint8_t option)
{
 if(option==1)return 2;
 if(option==2)return 0;
 return 1;
}
float ssx3_native_audio_option_gain(int32_t option)
{
 float input=ssx3_native_original_i32_f32(option);
 float gain=ssx3_native_original_mul_f32(input,0x1.745d18p-4f);
 enum ssx3_numeric_order low=ssx3_native_original_compare_f32(gain,0.0f);
 if(low==SSX3_NUM_LESS)return 0.0f;
 enum ssx3_numeric_order high=ssx3_native_original_compare_f32(gain,1.0f);
 if(high==SSX3_NUM_GREATER)return 1.0f;
 return gain;
}
