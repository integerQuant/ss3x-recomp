#include "audio/codecs/microtalk.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

/* Original19CC60/19CF00/19D0F0/19D870/19D9F0/19E550. Tables below are
 * the exact USA data, not rounded coefficients from another MT revision.
 * vgmstream's utkdec description was a useful cross-reference; arithmetic,
 * streaming reset rules and the unrolled synthesis sum order are from SSX3. */
static const float reflection[64]={
 0,-0x1.fe596cp-1f,-0x1.fb0c24p-1f,-0x1.f7befep-1f,
 -0x1.f471d6p-1f,-0x1.f1248ep-1f,-0x1.edd766p-1f,-0x1.ea8a1ep-1f,
 -0x1.e73cf8p-1f,-0x1.dc8bcap-1f,-0x1.cf56eap-1f,-0x1.c2222ep-1f,
 -0x1.b4ed4ep-1f,-0x1.a7b870p-1f,-0x1.9a83b2p-1f,-0x1.8d4ed2p-1f,
 -0x1.8019f4p-1f,-0x1.72e536p-1f,-0x1.65b058p-1f,-0x1.575d78p-1f,
 -0x1.3cf3dcp-1f,-0x1.228a1ep-1f,-0x1.082082p-1f,-0x1.db6dcap-2f,
 -0x1.a69a4ep-2f,-0x1.71c714p-2f,-0x1.3cf3dcp-2f,-0x1.0820a4p-2f,
 -0x1.a69a4ep-3f,-0x1.3cf3dcp-3f,-0x1.a69ad4p-4f,-0x1.a699c8p-5f,
 0,0x1.a699c8p-5f,0x1.a69ad4p-4f,0x1.3cf3dcp-3f,
 0x1.a69a4ep-3f,0x1.0820a4p-2f,0x1.3cf3dcp-2f,0x1.71c714p-2f,
 0x1.a69a4ep-2f,0x1.db6dcap-2f,0x1.082082p-1f,0x1.228a1ep-1f,
 0x1.3cf3dcp-1f,0x1.575d78p-1f,0x1.65b058p-1f,0x1.72e536p-1f,
 0x1.8019f4p-1f,0x1.8d4ed2p-1f,0x1.9a83b2p-1f,0x1.a7b870p-1f,
 0x1.b4ed4ep-1f,0x1.c2222ep-1f,0x1.cf56eap-1f,0x1.dc8bcap-1f,
 0x1.e73cf8p-1f,0x1.ea8a1ep-1f,0x1.edd766p-1f,0x1.f1248ep-1f,
 0x1.f471d6p-1f,0x1.f7befep-1f,0x1.fb0c24p-1f,0x1.fe596cp-1f
};
static const uint8_t codebook[2][256]={
 {
 4,6,5,9,4,6,5,13,4,6,5,10,4,6,5,17,4,6,5,9,4,6,5,14,4,6,5,10,4,6,5,21,
 4,6,5,9,4,6,5,13,4,6,5,10,4,6,5,18,4,6,5,9,4,6,5,14,4,6,5,10,4,6,5,25,
 4,6,5,9,4,6,5,13,4,6,5,10,4,6,5,17,4,6,5,9,4,6,5,14,4,6,5,10,4,6,5,22,
 4,6,5,9,4,6,5,13,4,6,5,10,4,6,5,18,4,6,5,9,4,6,5,14,4,6,5,10,4,6,5,0,
 4,6,5,9,4,6,5,13,4,6,5,10,4,6,5,17,4,6,5,9,4,6,5,14,4,6,5,10,4,6,5,21,
 4,6,5,9,4,6,5,13,4,6,5,10,4,6,5,18,4,6,5,9,4,6,5,14,4,6,5,10,4,6,5,26,
 4,6,5,9,4,6,5,13,4,6,5,10,4,6,5,17,4,6,5,9,4,6,5,14,4,6,5,10,4,6,5,22,
 4,6,5,9,4,6,5,13,4,6,5,10,4,6,5,18,4,6,5,9,4,6,5,14,4,6,5,10,4,6,5,2
 },{
 4,11,7,15,4,12,8,19,4,11,7,16,4,12,8,23,4,11,7,15,4,12,8,20,4,11,7,16,4,12,8,27,
 4,11,7,15,4,12,8,19,4,11,7,16,4,12,8,24,4,11,7,15,4,12,8,20,4,11,7,16,4,12,8,1,
 4,11,7,15,4,12,8,19,4,11,7,16,4,12,8,23,4,11,7,15,4,12,8,20,4,11,7,16,4,12,8,28,
 4,11,7,15,4,12,8,19,4,11,7,16,4,12,8,24,4,11,7,15,4,12,8,20,4,11,7,16,4,12,8,3,
 4,11,7,15,4,12,8,19,4,11,7,16,4,12,8,23,4,11,7,15,4,12,8,20,4,11,7,16,4,12,8,27,
 4,11,7,15,4,12,8,19,4,11,7,16,4,12,8,24,4,11,7,15,4,12,8,20,4,11,7,16,4,12,8,1,
 4,11,7,15,4,12,8,19,4,11,7,16,4,12,8,23,4,11,7,15,4,12,8,20,4,11,7,16,4,12,8,28,
 4,11,7,15,4,12,8,19,4,11,7,16,4,12,8,24,4,11,7,15,4,12,8,20,4,11,7,16,4,12,8,3
 }
};
static const struct {uint8_t model,bits;int8_t pulse;} commands[29]={
 {1,8,0},{1,7,0},{0,8,0},{0,7,0},{0,2,0},{0,2,-1},{0,2,1},
 {0,3,-1},{0,3,1},{1,4,-2},{1,4,2},{1,3,-2},{1,3,2},
 {1,5,-3},{1,5,3},{1,4,-3},{1,4,3},{1,6,-4},{1,6,4},
 {1,5,-4},{1,5,4},{1,7,-5},{1,7,5},{1,6,-5},{1,6,5},
 {1,8,-6},{1,8,6},{1,7,-6},{1,7,6}
};
static unsigned read_bits(struct ssx3_native_microtalk_channel *c,unsigned count)
{
 if(c->failure)return 0;
 unsigned value=c->bits&((1u<<count)-1u);
 c->bits>>=count;c->bit_count-=count;
 if(c->bit_count<8){
  if(c->next==c->end){c->failure=ENODATA;return 0;}
  c->bits|=(uint32_t)*c->next++<<c->bit_count;c->bit_count+=8;
 }
 return value;
}
static int begin_bits(struct ssx3_native_microtalk_channel *c)
{
 if(c->next==c->end)return ENODATA;
 c->bits=*c->next++;c->bit_count=8;return 0;
}
static int settings(struct ssx3_native_microtalk_channel *c)
{
 c->reduced=read_bits(c,1);c->threshold=32-read_bits(c,4);
 unsigned gain=read_bits(c,4),mult=read_bits(c,6);if(c->failure)return c->failure;
 c->cells[0]=(float)(8u*(gain+1u));
 double multiplier=ssx3_native_pc24_add_memory_extended(
  ssx3_native_pc24_mul_pair_extended((float)mult,0x1.0624dep-10f),0x1.0a3d70p+0f);
 /*19D973 stores each gain but keeps the product live for nine multiplies.
  * The next group reloads the last stored gain. Do not narrow multiplier. */
 for(unsigned base=0;base<63;base+=9){
  double value=ssx3_native_pc24_mul_extended(multiplier,c->cells[base]);
  for(unsigned j=1;j<=9;j++){
   c->cells[base+j]=ssx3_native_pc24_store_extended(value);
   if(j<9)value=ssx3_native_pc24_mul_registers(value,multiplier);
  }
 }
 memset(c->cells+64,0,(12+12+324)*sizeof(float));return 0;
}
static int open_channel(struct ssx3_native_microtalk_channel *c,
 const uint8_t *bytes,size_t size,size_t samples,bool continuation,uint8_t mode,size_t prefix)
{
 if(!c||!bytes||size<=prefix||samples>INT32_MAX)return EINVAL;
 if(c->failure)return c->failure;if(c->remaining)return EBUSY;
 c->next=bytes+prefix;c->end=bytes+size;c->pcm=mode>2;c->static_sample=prefix==0;
 /*19E333 clears the cached-frame count on every new SCDl span, after
  *19B468 has selected which settings/histories the packet retains. */
 c->frame_at=c->frame_count=0;
 c->pcm_next=c->pcm&&*c->next==0xee;
 if(c->pcm)++c->next;
 int error=begin_bits(c);if(error)return c->failure=error;
 if(!continuation){error=settings(c);if(error)return error;}
 c->remaining=samples;return 0;
}
int ssx3_native_microtalk_channel_open(struct ssx3_native_microtalk_channel *c,
 const uint8_t *bytes,size_t size,size_t samples,bool continuation,uint8_t mode)
{return open_channel(c,bytes,size,samples,continuation,mode,1);}
/*19B720's static bank sample goes directly to19E300, whereas19B55D
 *skips the outer SCDl channel byte first. Keep those real boundaries distinct. */
int ssx3_native_microtalk_sample_open(struct ssx3_native_microtalk_channel *c,
 const uint8_t *bytes,size_t size,size_t samples,uint8_t version)
{return open_channel(c,bytes,size,samples,false,version,0);}

static int excitation(struct ssx3_native_microtalk_channel *c,bool multi,float *out,unsigned stride)
{
 unsigned i=0,model=0;
 while(i<108&&!c->failure){
  if(!multi){unsigned code=c->bits&3u;out[i]=code==1?-2.0f:code==3?2.0f:0.0f;
   read_bits(c,code&1u?2:1);i+=stride;continue;}
  unsigned code=codebook[model][c->bits&255u];model=commands[code].model;
  read_bits(c,commands[code].bits);
  if(code>3){out[i]=(float)commands[code].pulse;i+=stride;}
  else if(code>1){unsigned n=7+read_bits(c,6);if(n*stride>108-i)n=(108-i)/stride;
   while(n--){out[i]=0;i+=stride;}}
  else {uint32_t magnitude=7;
   while(read_bits(c,1)&&!c->failure){if(magnitude==INT32_MAX)return ERANGE;++magnitude;}
   int32_t value=read_bits(c,1)?(int32_t)magnitude:-(int32_t)magnitude;
   out[i]=ssx3_native_original_i32_f32(value);i+=stride;}
 }
 return c->failure;
}
static void coefficients(const float rc[12],float lpc[12])
{
 float previous[12],work[12];work[0]=1;
 for(unsigned i=1;i<12;i++)work[i]=rc[i-1];
 for(unsigned i=0;i<12;i++){
  double x=-ssx3_native_pc24_mul_pair_extended(work[11],rc[11]);
  for(int j=10;j>=0;j--){
   x=ssx3_native_pc24_sub_registers(x,ssx3_native_pc24_mul_pair_extended(work[j],rc[j]));
   work[j+1]=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(x,rc[j]),work[j]);
  }
  work[0]=previous[i]=ssx3_native_pc24_store_extended(x);
  for(unsigned j=0;j<i;j++)x=ssx3_native_pc24_sub_registers(x,
   ssx3_native_pc24_mul_pair_extended(previous[i-1-j],lpc[j]));
  lpc[i]=ssx3_native_pc24_store_extended(x);
 }
}
static void synthesize(struct ssx3_native_microtalk_channel *c,unsigned offset,unsigned blocks)
{
 /*19D120's compiler-unrolled product/sum order, not a reassociated dot. */
 static const uint8_t order[12][12]={
  {8,4,0,9,5,1,11,10,6,2,7,3},{9,5,1,10,6,2,11,7,3,0,8,4},
  {10,6,2,11,7,3,8,4,1,0,9,5},{11,7,3,8,4,0,9,5,2,1,10,6},
  {8,4,0,9,5,1,10,6,3,2,11,7},{9,5,1,10,6,2,11,7,4,3,8,0},
  {10,6,2,11,7,3,8,5,4,0,9,1},{11,7,3,8,4,0,9,6,5,1,10,2},
  {8,4,0,9,5,1,10,7,6,2,11,3},{9,5,1,10,6,2,11,8,7,3,4,0},
  {10,6,2,11,7,3,9,8,4,0,5,1},{11,7,3,8,4,0,10,9,5,1,6,2}
 };
 float lpc[12],*history=c->cells+76,*samples=c->cells+88+324+offset;
 coefficients(c->cells+64,lpc);
 for(unsigned b=0;b<blocks;b++)for(unsigned j=0;j<12;j++){
  unsigned k=order[j][0];double sum=ssx3_native_pc24_mul_pair_extended(lpc[k],history[(k+12-j)%12]);
  for(unsigned n=1;n<12;n++){k=order[j][n];sum=ssx3_native_pc24_add_registers(sum,
   ssx3_native_pc24_mul_pair_extended(lpc[k],history[(k+12-j)%12]));}
  float value=ssx3_native_pc24_add_store(sum,*samples);
  history[11-j]=value;*samples++=value;
 }
}
static int frame(struct ssx3_native_microtalk_channel *c,size_t remaining)
{
 float delta[12],*rc=c->cells+64,*adaptive=c->cells+88,*samples=adaptive+324;
 unsigned first=read_bits(c,6);bool multi=first<c->threshold;
 for(unsigned i=0;i<12;i++){
  unsigned index=i==0?first:i<4?read_bits(c,6):16+read_bits(c,5);
  delta[i]=ssx3_native_original_sub_mul_f32(reflection[index],rc[i],0.25f);
 }
 for(int sub=0;sub<4;sub++){
  int lag=(int)read_bits(c,8);
  float pitch=ssx3_native_original_mul_f32((float)read_bits(c,4),0x1.111112p-4f);
  float gain=c->cells[read_bits(c,6)],buffer[5+108+5],*out=buffer+5;
  if(c->failure)return c->failure;
  if(!c->reduced){int error=excitation(c,multi,out,1);if(error)return error;}
  else {
   unsigned align=read_bits(c,1),zero=read_bits(c,1);
   int error=excitation(c,multi,out+align,2);if(error)return error;
   if(zero){for(unsigned j=0;j<54;j++)out[1-align+2*j]=0;}
   else {
    memset(buffer,0,5*sizeof(float));memset(out+108,0,5*sizeof(float));
    for(unsigned j=0;j<54;j++){
     float *p=out+1-align+2*j;
     double a=ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_memory_extended(
      ssx3_native_pc24_load_extended(p[-5]),p[5]),0x1.27728ap-6f);
     double b=ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_memory_extended(
      ssx3_native_pc24_load_extended(p[-3]),p[3]),0x1.d55df6p-4f);
     double d=ssx3_native_pc24_mul_extended(ssx3_native_pc24_add_memory_extended(
      ssx3_native_pc24_load_extended(p[-1]),p[1]),0x1.31dc92p-1f);
     *p=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(ssx3_native_pc24_sub_registers(a,b),d));
    }
    gain=ssx3_native_original_mul_f32(gain,0.5f);
   }
  }
  for(int j=0;j<108;j++){
   /* The eight-bit lag admits the full original -39..647 source range
    * inside cells, including preceding gain/RC/history and new samples. */
   int index=88+216+sub*108-lag+j;
   samples[sub*108+j]=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(
    ssx3_native_pc24_mul_pair_extended(gain,out[j]),
    ssx3_native_pc24_mul_pair_extended(pitch,c->cells[index])));
  }
 }
 memcpy(adaptive,samples+108,324*sizeof(float));
 for(unsigned part=0;part<4;part++){
  for(unsigned i=0;i<12;i++)rc[i]=ssx3_native_original_add_f32(delta[i],rc[i]);
  synthesize(c,12*part,part==3?33:1);
 }
 if(c->pcm){
  /*19E618 unreads the bitreader's lookahead, applies the real BE16
   * patch, then starts the next independently byte-aligned MT frame. */
  --c->next;
  if(c->pcm_next){
   if((size_t)(c->end-c->next)<4)return ENODATA;
   int offset=(int16_t)((unsigned)c->next[0]<<8|c->next[1]);
   int count=(int16_t)((unsigned)c->next[2]<<8|c->next[3]);c->next+=4;
   if(offset<0||count<0||offset>432||count>432-offset)return ERANGE;
   if((size_t)(c->end-c->next)<(size_t)count*2)return ENODATA;
   for(int i=0;i<count;i++){samples[offset+i]=(float)(int16_t)((unsigned)c->next[0]<<8|c->next[1]);c->next+=2;}
  }
  if(c->next==c->end)return ENODATA;
  c->pcm_next=*c->next++==0xee;
  /* 19E6DA speculatively primes the next frame. A static sample can
   * end exactly after the marker. All requested samples are then in
   * this frame, and a loop restart reopens its own reader. Never read
   * into an adjacent member or relax the payload and patch checks. */
  if(c->static_sample&&remaining<=432&&c->next==c->end){
   c->bits=0;c->bit_count=0;
  }else {int error=begin_bits(c);if(error)return error;}
 }
 c->frame_at=0;c->frame_count=432;return 0;
}
int ssx3_native_microtalk_channel_pull(struct ssx3_native_microtalk_channel *c,
 float *out,size_t requested,size_t *actual)
{
 if(!c||!actual||(requested&&!out))return EINVAL;*actual=0;
 if(c->failure)return c->failure;
 size_t count=requested<c->remaining?requested:c->remaining,done=0;
 while(done<count){
  if(c->frame_at==c->frame_count){int error=frame(c,c->remaining-done);if(error){c->failure=error;*actual=done;c->remaining-=done;return error;}}
  size_t n=c->frame_count-c->frame_at;if(n>count-done)n=count-done;
  memcpy(out+done,c->cells+88+324+c->frame_at,n*sizeof(float));c->frame_at+=(unsigned)n;done+=n;
 }
 c->remaining-=done;*actual=done;return 0;
}
