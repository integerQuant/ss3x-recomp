#include "audio/mixer/layer.h"
#include <string.h>
static const uint8_t pitch_table[256]={
#include "audio/mixer/pitch_table.inc"
};
static int32_t signed_bits(uint32_t value)
{int32_t result;memcpy(&result,&value,sizeof result);return result;}
static uint32_t shift_signed(uint32_t value,unsigned count)
{return (value>>count)|((value&0x80000000u)?(~UINT32_C(0)<<(32-count)):0);}
uint16_t ssx3_audio_layer_pitch_multiplier(int32_t cents)
{
 uint32_t c;memcpy(&c,&cents,sizeof c);uint32_t scale=0x1000;
 if(cents>=1200){uint32_t n=(uint32_t)cents/1200u;c-=n*1200u;while(n--)scale<<=1;}
 if(signed_bits(c)<=-1200){uint32_t n=(UINT32_C(0)-1200u-c)/1200u+1u;c+=n*1200u;while(n--)scale=shift_signed(scale,1);}
 int32_t index=signed_bits(shift_signed(c*13981u,16));if(index < -255)index=-255;
 uint32_t value=index<0?shift_signed((pitch_table[256+index]+256u)*scale,9):
  shift_signed((pitch_table[index]+256u)*scale,8);
 return (uint16_t)value;
}

uint16_t ssx3_audio_layer_modulated_pitch(int16_t cents,int16_t bend_range,
 int8_t controller,const int8_t *table,uint8_t phase,int16_t depth)
{
 uint32_t value=(uint32_t)(int32_t)cents;
 if(bend_range)value+=shift_signed((uint32_t)((int32_t)controller-64)*(uint32_t)(int32_t)bend_range,6);
 if(table)value+=shift_signed((uint32_t)((int32_t)table[phase]-64)*(uint32_t)(int32_t)depth,6);
 return ssx3_audio_layer_pitch_multiplier(signed_bits(value));
}

/* The game's immutable 193550 pan curve. */
static const int16_t pan_curve[128]={
 -16384,-16377,-16362,-16337,-16302,-16258,-16203,-16139,
 -16065,-15982,-15889,-15786,-15674,-15552,-15421,-15281,
 -15132,-14973,-14806,-14629,-14444,-14250,-14047,-13836,
 -13617,-13389,-13154,-12910,-12659,-12400,-12134,-11860,
 -11579,-11292,-10997,-10696,-10388,-10074,-9755,-9429,
 -9097,-8760,-8418,-8071,-7719,-7362,-7001,-6635,
 -6266,-5893,-5516,-5136,-4753,-4367,-3978,-3587,
 -3194,-2799,-2402,-2004,-1605,-1204,-803,-401,
 0,408,816,1223,1630,2036,2440,2843,
 3244,3643,4040,4434,4826,5215,5600,5982,
 6360,6734,7104,7470,7831,8187,8538,8884,
 9224,9559,9887,10210,10526,10835,11138,11434,
 11723,12004,12279,12545,12804,13054,13297,13531,
 13757,13975,14183,14383,14574,14756,14929,15092,
 15246,15391,15526,15652,15767,15873,15969,16055,
 16132,16198,16254,16300,16336,16362,16377,16383,
};

int ssx3_audio_layer_pan_curve(unsigned value,int16_t *result)
{if(!result||value>=128)return 0;*result=pan_curve[value];return 1;}

void ssx3_audio_layer_parameters_prepare(struct ssx3_audio_layer_parameters *out,
 const struct ssx3_audio_instrument_range *layer,struct ssx3_audio_random *random,
 int16_t note,int16_t event_pan,int32_t event_volume,int32_t extra_pitch)
{
 int32_t pan=layer->pan;
 if(layer->pan_random)pan+=ssx3_audio_random_signed_range(random,layer->pan_random);
 if(pan<0)pan=0;else if(pan>127)pan=127;
 uint16_t pitch=(uint16_t)((uint32_t)(uint16_t)layer->pitch_cents+
  (uint32_t)((int32_t)note-(int32_t)layer->root_note)*100u);
 if(extra_pitch)pitch=(uint16_t)(pitch+(uint32_t)extra_pitch);
 if(layer->pitch_random)pitch=(uint16_t)(pitch+(uint32_t)
  ssx3_audio_random_signed_range(random,layer->pitch_random));
 int32_t volume=layer->volume;
 if(layer->volume_random)volume+=ssx3_audio_random_signed_range(random,layer->volume_random);
 if(volume<0)volume=0;else if(volume>127)volume=127;
 /* 19372C performs a wrapping 32-bit signed product followed by division
  * by 127. Event admission is responsible for its actual source range. */
 uint32_t bits=(uint32_t)volume*(uint32_t)event_volume;
 int32_t product;__builtin_memcpy(&product,&bits,sizeof product);
 out->pan=(int16_t)(uint16_t)((uint16_t)pan_curve[pan]+(uint16_t)event_pan);
 out->pitch_cents=(int16_t)pitch;out->volume=(int8_t)(uint8_t)(product/127);
}
