#include "player/presentation/texture_sample.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/textures/texture_table.h"
#include <errno.h>
#include <string.h>
static uint16_t read16(const uint8_t *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t read32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint32_t spread(uint32_t n)
{
 n&=0xffu;n=(n|(n<<4))&0x0f0fu;
 n=(n|(n<<2))&0x33333333u;return (n|(n<<1))&0x55555555u;
}
static int within(size_t start,size_t count,size_t size){return start<=size && count<=size-start;}
static uint32_t rgb565(uint16_t c)
{return (uint32_t)(((c>>11)&31u)<<19)|(((c>>5)&63u)<<10)|((c&31u)<<3);}
static uint32_t blend565(uint16_t a,uint16_t b,unsigned aw)
{
 unsigned bw=3-aw;
 unsigned r=(((a>>11)&31u)*aw+((b>>11)&31u)*bw)/3;
 unsigned g=(((a>>5)&63u)*aw+((b>>5)&63u)*bw)/3;
 unsigned bl=((a&31u)*aw+(b&31u)*bw)/3;
 return r<<19|g<<10|bl<<3;
}
static uint32_t clamp_index(int32_t value,uint32_t limit)
{return value<0?0:(uint32_t)value>limit?limit:(uint32_t)value;}
int ssx3_player_texture_sample(const struct ssx3_player_texture_sample_data *s,float u,float v,float out[4])
{
 if(!out)return EINVAL;
 if(!s){out[0]=1;out[1]=out[2]=out[3]=0;return 0;}
 if(!s->pixels||!s->width||!s->height||s->width>INT32_MAX||s->height>INT32_MAX)return EINVAL;
 int32_t iu=ssx3_float_to_game_int(u),iv=ssx3_float_to_game_int(v);
 float fx=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32((int32_t)s->width),
  ssx3_native_original_sub_f32(u,ssx3_native_original_i32_f32(iu)));
 float fy=ssx3_native_original_mul_f32(ssx3_native_original_i32_f32((int32_t)s->height),
  ssx3_native_original_sub_f32(v,ssx3_native_original_i32_f32(iv)));
 float xm=ssx3_native_original_sub_f32(fx,0.5f),xp=ssx3_native_original_add_f32(0.5f,fx);
 float ym=ssx3_native_original_sub_f32(fy,0.5f),yp=ssx3_native_original_add_f32(0.5f,fy);
 int32_t xi=ssx3_float_to_game_int(xm),yi=ssx3_float_to_game_int(ym);
 uint32_t x[2]={clamp_index(xi,s->width),clamp_index(ssx3_float_to_game_int(xp),s->width)};
 uint32_t y[2]={clamp_index(yi,s->height),clamp_index(ssx3_float_to_game_int(yp),s->height)};
 size_t pos[4],index_pos[4];unsigned texel_bytes=0;
 if(s->kind==SSX3_GAME_TEXTURE_RGBA8)texel_bytes=4;
 else if(s->kind==SSX3_GAME_TEXTURE_RGB565 || s->kind==SSX3_GAME_TEXTURE_RGBA5551 || s->kind==SSX3_GAME_TEXTURE_RGBA4444)texel_bytes=2;
 else if(s->kind!=SSX3_GAME_TEXTURE_BC1 && s->kind!=SSX3_GAME_TEXTURE_BC2 && s->kind!=SSX3_GAME_TEXTURE_BC3)return ENOTSUP;
 /* The four original source accesses are admitted as one operation before
  * sampling. In particular the source clamps inclusively at width/height. */
 for(unsigned i=0;i<4;i++) {
  uint32_t a=x[i>>1],b=y[i&1];
  if(texel_bytes) {
   uint32_t morton=spread((uint16_t)a)|(spread((uint16_t)b)<<1);
   pos[i]=(size_t)morton*texel_bytes;
   if(!within(pos[i],texel_bytes,s->size))return ERANGE;
  } else if(s->kind!=SSX3_GAME_TEXTURE_BC3) {
   size_t block=(size_t)(s->width>>2)*(b>>2)+(a>>2);
   if(block>SIZE_MAX/16)return ERANGE;
   pos[i]=block*(s->kind==SSX3_GAME_TEXTURE_BC1?8u:16u)+(s->kind==SSX3_GAME_TEXTURE_BC1?0u:8u);
   index_pos[i]=block*8u+((b&3u)>>1)*4u;
   if(!within(pos[i],4,s->size)||!within(index_pos[i],4,s->size))return ERANGE;
  }
 }
 uint32_t packed[4];uint32_t prior=(uint32_t)yi;
 for(unsigned i=0;i<4;i++) {
  uint32_t a=x[i>>1],b=y[i&1],p=prior;
  if(texel_bytes) {
   if(texel_bytes==4)p=read32(s->pixels+pos[i]);
   else {uint16_t c=read16(s->pixels+pos[i]);
    if(s->kind==SSX3_GAME_TEXTURE_RGB565)p=rgb565(c);
    else if(s->kind==SSX3_GAME_TEXTURE_RGBA5551)p=((uint32_t)((c>>10)&31)<<19)|((uint32_t)((c>>5)&31)<<11)|((uint32_t)(c&31)<<3);
    else p=((uint32_t)((c>>8)&15)<<20)|((uint32_t)((c>>4)&15)<<12)|((uint32_t)(c&15)<<4);
   }
  } else if(s->kind!=SSX3_GAME_TEXTURE_BC3) {
   uint16_t c0=read16(s->pixels+pos[i]),c1=read16(s->pixels+pos[i]+2);
   uint32_t code=(read32(s->pixels+index_pos[i])>>(((a&3u)|((b&1u)<<2))*2))&3u;
   p=code==0?rgb565(c0):code==1?rgb565(c1):code==2?blend565(c0,c1,2):blend565(c0,c1,1);
  }
  packed[i]=p;prior=p;
 }
 float dx=ssx3_native_original_sub_f32(xm,ssx3_native_original_i32_f32(xi));
 float dy=ssx3_native_original_sub_f32(ym,ssx3_native_original_i32_f32(yi));
 float weights[4]={ssx3_native_original_mul_f32(ssx3_native_original_sub_f32(1,dy),ssx3_native_original_sub_f32(1,dx)),
  ssx3_native_original_mul_f32(dy,ssx3_native_original_sub_f32(1,dx)),
  ssx3_native_original_mul_f32(ssx3_native_original_sub_f32(1,dy),dx),ssx3_native_original_mul_f32(dy,dx)};
 float result[4]={1,0,0,0};
 for(unsigned c=0;c<3;c++) {
  unsigned shift=(2-c)*8;float sum=0;
  for(unsigned i=0;i<4;i++) {
   float product=ssx3_native_original_mul_f32((float)((packed[i]>>shift)&255u),weights[i]);
   sum=i?ssx3_native_original_add_f32(sum,product):product;
  }
  result[c+1]=ssx3_native_original_div_f32(sum,255);
 }
 memcpy(out,result,sizeof result);return 0;
}
int ssx3_player_renderer_sample_texture(struct ssx3_renderer *r,int32_t selector,float u,float v,float out[4])
{
 if(!r || selector<0 || selector>=2048)return EINVAL;
 const struct ssx3_game_texture *t=r->textures.entry[selector];
 if(!t)return ssx3_player_texture_sample(NULL,u,v,out);
 if(!t->sample.pixels)return ENOTSUP;
 return ssx3_player_texture_sample(&t->sample,u,v,out);
}
