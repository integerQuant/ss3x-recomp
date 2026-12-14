#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Original 21BA23 consumes at most 24 already-decoded significant digits.
 * Keep its 80-bit normalized integer as native integer data for the following
 * decimal scaling operation; this is not the host x87 control environment. */
struct ssx3_action_decimal_extended {
 uint64_t significand;
 uint16_t low;
 uint16_t exponent;
};
int ssx3_action_decimal_normalize(const uint8_t *digits,size_t count,
                                  struct ssx3_action_decimal_extended *out)
{
 if(!digits||!out||!count||count>24)return 0;
 __uint128_t value=0;
 for(size_t i=0;i<count;i++)value=value*10u+digits[i];
 if(!value)return 0;
 uint16_t exponent=0x404e;
 while(!(value&((__uint128_t)1<<79))){value<<=1;--exponent;}
 out->low=(uint16_t)value;
 out->significand=(uint64_t)(value>>16);
 out->exponent=exponent;
 return 1;
}

/* 21C2C1 multiplies the five source 16-bit limbs along diagonals 4..8;
 * lower diagonals never feed its 96-bit accumulator. It rounds that guarded
 * accumulator to 80 bits after normalization. Native integer intermediates
 * preserve the source's finite-width arithmetic and do not touch FP state. */
void ssx3_action_decimal_multiply(struct ssx3_action_decimal_extended *left,
                                  const struct ssx3_action_decimal_extended *right)
{
 const __uint128_t mask80=(((__uint128_t)1)<<80)-1;
 const __uint128_t mask96=(((__uint128_t)1)<<96)-1;
 __uint128_t a=((__uint128_t)left->significand<<16)|left->low;
 __uint128_t b=((__uint128_t)right->significand<<16)|right->low;
 unsigned ea=left->exponent&0x7fffu,eb=right->exponent&0x7fffu;
 unsigned sign=(left->exponent^right->exponent)&0x8000u;
 unsigned sum=ea+eb;
 if(ea>=0x7fff||eb>=0x7fff||sum>0xbffdu){
  left->low=0;left->significand=UINT64_C(0x8000000000000000);
  left->exponent=(uint16_t)(sign|0x7fff);return;
 }
 if(sum<=0x3fbfu||(!ea&&!(a&(((__uint128_t)1<<79)-1)))||
    (!eb&&!(b&(((__uint128_t)1<<79)-1)))){
  left->low=0;left->significand=0;left->exponent=0;return;
 }
 if(!ea)++sum;
 if(!eb)++sum;
 __uint128_t product=0;
 for(unsigned i=0;i<5;i++)for(unsigned j=0;j<5;j++)if(i+j>=4){
  uint32_t x=(uint16_t)(a>>(16*i)),y=(uint16_t)(b>>(16*j));
  product=(product+((__uint128_t)(x*y)<<(16*(i+j-4))))&mask96;
 }
 int exponent=(int)sum-0x3ffe;
 while(exponent>0&&!(product&((__uint128_t)1<<95))){
  product=(product<<1)&mask96;--exponent;
 }
 if(exponent<=0){
  unsigned shift=(unsigned)(1-exponent);int sticky=0;
  while(shift--){sticky|=(int)(product&1);product>>=1;}
  if(sticky)product|=1;
  exponent=0;
 }
 unsigned guard=(unsigned)(product&0xffffu);
 __uint128_t result=product>>16;
 if(guard>0x8000u||(guard==0x8000u&&(result&1))){
  ++result;
  if(result>>80){result=(__uint128_t)1<<79;++exponent;}
 }
 if(exponent>=0x7fff){
  left->low=0;left->significand=UINT64_C(0x8000000000000000);
  left->exponent=(uint16_t)(sign|0x7fff);return;
 }
 result&=mask80;
 left->low=(uint16_t)result;
 left->significand=(uint64_t)(result>>16);
 left->exponent=(uint16_t)(sign|(unsigned)exponent);
}

/* Source CRT powers of ten as native extended constants. Each row
 * is one octal exponent digit, ordered from least significant to most. */
static const struct ssx3_action_decimal_extended powers[2][5][7]={
 {
  {{UINT64_C(0xa000000000000000),0x0000,0x4002},{UINT64_C(0xc800000000000000),0x0000,0x4005},{UINT64_C(0xfa00000000000000),0x0000,0x4008},{UINT64_C(0x9c40000000000000),0x0000,0x400c},{UINT64_C(0xc350000000000000),0x0000,0x400f},{UINT64_C(0xf424000000000000),0x0000,0x4012},{UINT64_C(0x9896800000000000),0x0000,0x4016},},
  {{UINT64_C(0xbebc200000000000),0x0000,0x4019},{UINT64_C(0x8e1bc9bf04000000),0x0000,0x4034},{UINT64_C(0xd3c21bcecceda100),0x0000,0x404e},{UINT64_C(0x9dc5ada82b70b59e),0xf020,0x4069},{UINT64_C(0xeb194f8e1ae525fd),0x5dd0,0x4083},{UINT64_C(0xaf298d050e4395d7),0x9671,0x409e},{UINT64_C(0x82818f1281ed44a0),0xbff9,0x40b9},},
  {{UINT64_C(0xc2781f49ffcfa6d5),0x3cbf,0x40d3},{UINT64_C(0x93ba47c980e98ce0),0xc66f,0x41a8},{UINT64_C(0xe070f78d3927556b),0x85bc,0x427c},{UINT64_C(0xaa7eebfb9df9de8e),0xddbc,0x4351},{UINT64_C(0x81842f29f2cce376),0xe6a1,0x4426},{UINT64_C(0xc4c5e310aef8aa17),0x1028,0x44fa},{UINT64_C(0x957a4ae1ebf7f3d4),0xa7eb,0x45cf},},
  {{UINT64_C(0xe319a0aea60e91c7),0xcc65,0x46a3},{UINT64_C(0xc976758681750c17),0x650d,0x4d48},{UINT64_C(0xb2b8353b3993a7e4),0x4258,0x53ed},{UINT64_C(0x9e8b3b5dc53d5de5),0xa74d,0x5a92},{UINT64_C(0x8ca554c020a1f0a6),0x5dff,0x6137},{UINT64_C(0xf9895d25d88b5a8b),0xfdd1,0x67db},{UINT64_C(0xdd5dc8a2bf27f3f8),0x95aa,0x6e80},},
  {{UINT64_C(0xc46052028a20979b),0xc94c,0x7525},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},},
 },
 {
  {{UINT64_C(0xcccccccccccccccd),0xcccd,0x3ffb},{UINT64_C(0xa3d70a3d70a3d70a),0x3d71,0x3ff8},{UINT64_C(0x83126e978d4fdf3b),0x645a,0x3ff5},{UINT64_C(0xd1b71758e219652c),0xd3c3,0x3ff1},{UINT64_C(0xa7c5ac471b478423),0x0fd0,0x3fee},{UINT64_C(0x8637bd05af6c69b6),0xa640,0x3feb},{UINT64_C(0xd6bf94d5e57a42bc),0x3d33,0x3fe7},},
  {{UINT64_C(0xabcc77118461cefd),0xfdc2,0x3fe4},{UINT64_C(0xe69594bec44de15b),0x4c2f,0x3fc9},{UINT64_C(0x9abe14cd44753b53),0xc492,0x3faf},{UINT64_C(0xcfb11ead453994ba),0x67de,0x3f94},{UINT64_C(0x8b61313bbabce2c6),0x2324,0x3f7a},{UINT64_C(0xbb127c53b17ec159),0x5561,0x3f5f},{UINT64_C(0xfb158592be068d2f),0xeed7,0x3f44},},
  {{UINT64_C(0xa87fea27a539e9a5),0x3f24,0x3f2a},{UINT64_C(0xddd0467c64bce4a1),0xac7d,0x3e55},{UINT64_C(0x91ff83775423cc06),0x7b63,0x3d81},{UINT64_C(0xc0314325637a193a),0xfa91,0x3cac},{UINT64_C(0xfd00b897478238d1),0x8921,0x3bd7},{UINT64_C(0xa686e3e8b11b0858),0x88dc,0x3b03},{UINT64_C(0xdb377599b6074245),0x84c6,0x3a2e},},
  {{UINT64_C(0x9049ee32db23d21c),0x7133,0x395a},{UINT64_C(0xa2a682a5da57c0be),0x87a6,0x32b5},{UINT64_C(0xb759449f52a711b2),0x68e2,0x2c10},{UINT64_C(0xceae534f34362de4),0x4925,0x256b},{UINT64_C(0xe8fb7dc2dec0a404),0x598f,0x1ec6},{UINT64_C(0x8350bf3c91575a88),0xe79e,0x1822},{UINT64_C(0x9406af8f83fd6265),0x4b4e,0x117d},},
  {{UINT64_C(0xa6dd04c8d2ce9fde),0x2de4,0x0ad8},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},},
 },
};

/* 21C4E3 indexes powers by octal exponent digit. The optional low-word
 * adjustment is a source table-constant rounding rule, not an address. */
int ssx3_action_decimal_scale(struct ssx3_action_decimal_extended *value,
                              int exponent,int retain_low)
{
 if(exponent < -0x1450 || exponent > 0x1450)return 0;
 if(!exponent)return 1;
 unsigned negative=exponent<0;
 unsigned magnitude=(unsigned)(negative?-exponent:exponent);
 if(!retain_low)value->low=0;
 for(unsigned group=0;magnitude;group++,magnitude>>=3){
  unsigned digit=magnitude&7u;
  if(!digit)continue;
  if(group>=5||(group==4&&digit>1))return 0;
  struct ssx3_action_decimal_extended factor=powers[negative][group][digit-1];
  if(factor.low>=0x8000u){
   uint32_t bottom=(uint32_t)factor.significand;
   --bottom;
   factor.significand=(factor.significand&UINT64_C(0xffffffff00000000))|bottom;
  }
  ssx3_action_decimal_multiply(value,&factor);
 }
 return 1;
}

/* 21A44B with the source F32 descriptor (precision 24, exponent -126..127).
 * The integer conversion reports overflow/underflow through its return value;
 * the sscanf float caller stores the bits and does not use that status. */
static uint32_t narrow_f32(const struct ssx3_action_decimal_extended *value)
{
 __uint128_t bits=((__uint128_t)value->significand<<16)|value->low;
 uint32_t sign=(uint32_t)(value->exponent&0x8000u)<<16;
 unsigned exponent=value->exponent&0x7fffu;
 if(!bits)return sign;
 if(exponent==0x7fff)return sign|0x7f800000u;
 int e=(int)exponent-0x3fff;
 /* 21A44B first rounds a working copy to 24 bits and updates its exponent
  * on carry. Its subnormal branch restores the original unrounded copy. */
 __uint128_t whole=bits>>56;
 __uint128_t remainder=bits&((((__uint128_t)1)<<56)-1);
 __uint128_t halfway=((__uint128_t)1)<<55;
 if(remainder>halfway||(remainder==halfway&&(whole&1)))++whole;
 if(whole>=((__uint128_t)1<<24)){whole>>=1;++e;}
 if(e < -151)return sign;
 if(e > 127)return sign|0x7f800000u;
 if(e < -126){
  /* The source first shifts the full 96-bit copy, rounds that copy to 24
   * bits, then shifts it one more bit when packing. Preserve this order. */
  unsigned denormal_shift=(unsigned)(-127-e);
  __uint128_t working=(bits<<16)>>denormal_shift;
  whole=working>>72;
  remainder=working&((((__uint128_t)1)<<72)-1);
  halfway=((__uint128_t)1)<<71;
  if(remainder>halfway||(remainder==halfway&&(whole&1)))++whole;
  whole&=0xffffffu;
  return sign|(uint32_t)(whole>>1);
 }

 return sign|((uint32_t)(e+127)<<23)|((uint32_t)whole&0x7fffffu);
}

/* The lexer has already admitted its numeric grammar. This is 21B130's
 * decimal accumulation, 21BA23 normalization, 21C4E3 scaling, then 21A5B9
 * F32 packing; the float scanner copies the resulting bits. */
int ssx3_native_action_decimal_float(const char *text,float *out)
{
 if(!text||!out)return 0;
 const unsigned char *p=(const unsigned char *)text;
 unsigned sign=0,seen_nonzero=0,seen_decimal=0;
 if(*p=='+'||*p=='-'){sign=*p=='-';++p;}
 uint8_t digits[25];unsigned count=0,dropped=0,after_decimal=0;
 while((*p>='0'&&*p<='9')||(!seen_decimal&&*p=='.')){
  if(*p=='.'){seen_decimal=1;++p;continue;}
  unsigned digit=*p++-'0';
  if(seen_decimal)++after_decimal;
  if(!seen_nonzero&&!digit)continue;
  seen_nonzero=1;
  if(count<25)digits[count++]=(uint8_t)digit;
  else ++dropped;
 }
 int explicit_exp=0,negative_exp=0;
 if(*p=='e'||*p=='E'){
  ++p;if(*p=='+'||*p=='-'){negative_exp=*p=='-';++p;}
  if(*p<'0'||*p>'9')return 0;
  do{
   if(explicit_exp<=0x1450){
    explicit_exp=explicit_exp*10+(*p-'0');
    if(explicit_exp>0x1450)explicit_exp=0x1451;
   }
   ++p;
  }while(*p>='0'&&*p<='9');
 }
 if(*p)return 0;
 if(!seen_nonzero){uint32_t bits=sign<<31;memcpy(out,&bits,4);return 1;}
 if(count>24){
  /* This is the original B49F byte position, including its source-defined
   * increment of the final retained digit rather than a host conversion. */
  if(digits[23]>=5)++digits[23];
  count=24;++dropped;
 }
 int exponent=(negative_exp?-explicit_exp:explicit_exp)-(int)after_decimal+(int)dropped;
 while(count&&digits[count-1]==0){--count;++exponent;}
 if(!count){uint32_t bits=sign<<31;memcpy(out,&bits,4);return 1;}
 struct ssx3_action_decimal_extended value;
 if(!ssx3_action_decimal_normalize(digits,count,&value))return 0;
 uint32_t bits;
 if(exponent>0x1450)bits=0x7f800000u;
 else if(exponent < -0x1450)bits=0;
 else{
  if(!ssx3_action_decimal_scale(&value,exponent,0))return 0;
  bits=narrow_f32(&value);
 }
 bits|=sign<<31;memcpy(out,&bits,4);return 1;
}
