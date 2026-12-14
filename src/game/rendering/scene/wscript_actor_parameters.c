#include "rendering/scene/wscript_actor_parameters.h"
#include "scripts/world/vm.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
int ssx3_wscript_actor_parameters(unsigned index,const struct ssx3_wscript_vm_argument *args,size_t count,uint32_t words[13],size_t *word_count)
{
 static const uint32_t defaults[][13]={
  {0xffffffff,0,0,0},
  {0xffffffff,1,0,0xbf800000,0xbf800000,0x41f00000,0,0xbf800000,0,0,0},
  {0xffffffff,0xffffffff,3,0x41a00000,0,0,0x3f800000,0,0,0,1,2,0},
  {0xffffffff,5,0,0,0x3c88889a,0x3c88889a,0x3f800000,0,0,0,0,0x3f800000,0},
  {0xffffffff,0x43c80000,0x41f00000,0},
  {0xffffffff,0,0xffffffff,0x3f800000,0x3f800000,0x3f800000,0x3f800000,0x42c80000,0,0},
  {0,0xffffffff,0,0}
 };
 static const uint8_t types[][13]={
  {1,1,1,1}, {1,1,1,2,2,2,2,2,1,1,1}, {1,1,1,2,2,2,2,2,2,2,1,1,1},
  {1,1,2,2,2,2,2,2,2,2,2,2,1}, {1,2,2,1},
  {1,1,1,2,2,2,2,2,1,1}, {1,1,1,1}
 };
 static const uint8_t lengths[]={4,11,13,13,4,10,4};
 unsigned row;switch(index){case 0:row=0;break;case 3:row=1;break;case 20:row=2;break;case 21:row=3;break;case 90:row=4;break;case 97:row=5;break;case 106:row=6;break;default:return EINVAL;}
 if(!words||!word_count||(!args&&count))return EINVAL;memcpy(words,defaults[row],13*sizeof *words);*word_count=lengths[row];
 for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=lengths[row])return ERANGE;uint32_t bits=args[i].value.value.bits;
  if(types[row][slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
 return 0;
}

const uint8_t ssx3_wscript_105_types[57]={1,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1,1,2,1,2,1,1,1};
_Static_assert(sizeof(struct ssx3_wscript_105_parameters)==57*sizeof(uint32_t),"Source index 105 parameter words");
int ssx3_wscript_105_parameters(const struct ssx3_wscript_vm_argument *args,size_t count,struct ssx3_wscript_105_parameters *out)
{
 static const uint32_t defaults[57]={0x00000001u,0x00000000u,0xbf800000u,0x3f800000u,0x40800000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x00000000u,0x3f800000u,0x00000000u,0x00000000u,0x00000000u,0x3f800000u,0x3f800000u,0x3f800000u,0x3f800000u,0x3f800000u,0x00000000u,0x00000000u,0x00000000u,0x3f800000u,0x00000000u,0x00000000u,0x00000000u,0x00000010u,0x00000000u,0x00000000u,0x00000001u,0x41a00000u,0x00000000u,0x00000080u,0x00000000u};
 if(!out||(!args&&count))return EINVAL;uint32_t words[57];memcpy(words,defaults,sizeof words);
 for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=57)return ERANGE;uint32_t bits=args[i].value.value.bits;
  if(ssx3_wscript_105_types[slot]==2&&args[i].value.type!=2){float v=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&v,4);}words[slot]=bits;}
 memcpy(out,words,sizeof words);return 0;
}
