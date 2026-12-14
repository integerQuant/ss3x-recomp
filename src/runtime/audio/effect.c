#include "runtime/audio/effect.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
enum { LINES=14,TAPS=31,S=16,FRAMES=32 };
#define M24 0xffffffu
#define M56 0x00ffffffffffffffULL
typedef struct {uint32_t state,decay,input;} onepole;
typedef struct {uint32_t *samples;uint32_t length,write;} delay_line;
typedef struct {uint8_t line;uint32_t position;} delay_tap;
struct native_audio_effect {
 native_audio_effect_config config;
 delay_line line[LINES];delay_tap tap[TAPS];
 onepole input_filter,stage_filter[3],feedback_filter[4],output_filter[2];
 int32_t mix_coeff[7],cross_gain[8],cross_mix[4],wet[2],output_mix[6];
 int32_t output_target[6],transition_frame;
 uint32_t update_delays[19],update_stage,update_step;
 uint32_t stereo;
};
static const uint32_t lengths[LINES]={6000,6000,6000,6000,680,612,640,720,1392,1684,2044,2476,24000,24000};
static const uint32_t delays[TAPS]={
 0x2a0,0x310,0x2e0,0x350,0x390,
 0x6b0,0x798,0x8c8,0xa50,0x6b0,0x798,0x8c8,0xa50,
 0xe90,0x7b0,0x46a0,0x5dc0,0x5320,0x5a50,0x5320,0x3160,
 0x260,0x230,0x250,0x290,0x15c0,0x1a50,0x1ff0,0x26b0,0x16bf0,0x16bf0
};
static const uint8_t tap_line[TAPS]={
 0,0,0,0,0,0,0,0,0,0,0,0,0,
 0,0,1,1,2,2,3,3,4,5,6,7,8,9,10,11,12,13
};
static int64_t sx(uint32_t x){return (int32_t)(x<<8)>>8;}
static uint32_t clamp24(int64_t x){if(x>0x7fffff)x=0x7fffff;if(x< -0x800000)x= -0x800000;return (uint32_t)x&M24;}
static int64_t sx56(uint64_t x){x&=M56;return x&(1ULL<<55)?(int64_t)(x|~M56):(int64_t)x;}
static int64_t round56(int64_t x){
 uint64_t v=((uint64_t)x+0x800000u)&M56;
 if(!(v&M24))v&=~(1ULL<<24);
 return sx56(v&~(uint64_t)M24);
}
static uint32_t accum_out(int64_t x){return clamp24(sx56((uint64_t)x)>>24);}
static uint32_t add(uint32_t a,uint32_t b){return clamp24(sx(a)+sx(b));}
static uint32_t scale(uint32_t a,int32_t g){return accum_out(2*sx(a)*g);}
static uint32_t mac(uint32_t dst,uint32_t a,int32_t g){return accum_out(round56(sx(dst)*16777216LL+2*sx(a)*g));}
static void add16(uint32_t*dst,const uint32_t*src){for(unsigned i=0;i<S;i++)dst[i]=add(dst[i],src[i]);}
static void mac16(uint32_t*dst,const uint32_t*src,int32_t g){for(unsigned i=0;i<S;i++)dst[i]=mac(dst[i],src[i],g);}
static void scale16(uint32_t*dst,int32_t g){for(unsigned i=0;i<S;i++)dst[i]=scale(dst[i],g);}
static void filter16(uint32_t*data,onepole*f){
 for(unsigned i=0;i<S;i++){
  uint32_t v=accum_out(2*sx(f->decay)*sx(f->state)+2*sx(f->input)*sx(data[i]));
  f->state=v;data[i]=v;
 }
}
static void output16(uint32_t*out,const uint32_t*in,const uint32_t*feedback,const uint32_t*history,
 int32_t a,int32_t b,int32_t g0,int32_t g1,int stereo){
 if(stereo)g1>>=1;
 for(unsigned i=0;i<S;i++){
  int64_t aa=2*sx(in[i]) *a,bb=2*sx(in[i+S])*b;
  if(stereo){
   bb=round56(bb+2*sx(feedback[i+S])*g0);
   aa=round56(aa+2*sx(feedback[i])*g0);
   bb=round56(bb+2*sx(history[i])*g1);aa=round56(aa+2*sx(history[i])*g1);
   out[i+S]=accum_out(sx56((uint64_t)bb<<7));out[i]=accum_out(sx56((uint64_t)aa<<7));
  }else{
   aa=2*sx(in[i+S])*b;aa=round56(aa+2*sx(in[i])*a);
   aa=round56(aa+2*sx(feedback[i+S])*g0);aa=round56(aa+2*sx(feedback[i])*g0);
   aa=round56(aa+2*sx(history[i])*g1);out[i]=accum_out(sx56((uint64_t)aa<<7));
  }
 }
}
static void duplicate32(uint32_t*out,const uint32_t*in){for(unsigned i=0;i<S;i++)out[2*i]=out[2*i+1]=in[i];}
static int valid32(const int32_t*p){if(!p)return 0;for(unsigned i=0;i<FRAMES;i++)if(p[i]< -0x800000||p[i]>0x7fffff)return 0;return 1;}
static int disjoint32(const int32_t*a,const int32_t*b){
 uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;size_t n=FRAMES*sizeof *a;
 return n<=UINTPTR_MAX-x&&n<=UINTPTR_MAX-y&&(x+n<=y||y+n<=x);
}
void native_audio_effect_default_config(native_audio_effect_config*c){
 if(!c)return;
 memset(c,0,sizeof *c);
 static const uint32_t cross[8]={0x7fffff,0x800001,0x800001,0x7fffff,0x7fffff,0x7fffff,0x800001,0x800001};
 static const uint32_t m[7]={0xc00000,0xc00000,0xc00000,0x400000,0xc00000,0xc00000,0xc00000};
 static const uint32_t cm[4]={0xcccccd,0x333333,0xcccccd,0xcccccd};
 static const uint32_t ca[3][2]={{0x1dc0fc,0x1fe6de},{0x1dc0fc,0x1fe6de},{0x1dc0fc,0x1fe6de}};
 static const uint32_t cb[4][2]={{0x08c1e6,0x5b2fc9},{0x0a6970,0x54fd38},{0x0c7d42,0x4dea4b},{0x0ea420,0x464ccf}};
 static const uint32_t out[6]={0x24e,0x21a,0x22f,0x26d,0x65ea,0x65ea};
 c->input_filter[0]=0x10db59;c->input_filter[1]=0x6f24a6;
 for(unsigned i=0;i<3;i++)for(unsigned j=0;j<2;j++)c->stage_filter[i][j]=(int32_t)sx(ca[i][j]);
 for(unsigned i=0;i<4;i++)for(unsigned j=0;j<2;j++)c->feedback_filter[i][j]=(int32_t)sx(cb[i][j]);
 for(unsigned i=0;i<2;i++){c->output_filter[i][0]=0x4bea29;c->output_filter[i][1]=0x943c;}
 for(unsigned i=0;i<8;i++)c->cross_gain[i]=(int32_t)sx(cross[i]);
 for(unsigned i=0;i<7;i++)c->mix_coeff[i]=(int32_t)sx(m[i]);
 for(unsigned i=0;i<4;i++)c->cross_mix[i]=(int32_t)sx(cm[i]);
 for(unsigned i=0;i<6;i++)c->output_mix[i]=(int32_t)sx(out[i]);
 c->wet[0]=0;c->wet[1]=0x199999;c->four_returns=1;
 for(unsigned i=0;i<LINES;i++)c->delay_frames[i]=lengths[i];
 for(unsigned i=0;i<TAPS;i++)c->tap_delay_frames[i]=((delays[i]+15u)&~15u)/4;
}
static void setup(native_audio_effect*s){
 const native_audio_effect_config*c=&s->config;
 s->input_filter=(onepole){0,(uint32_t)c->input_filter[0]&M24,(uint32_t)c->input_filter[1]&M24};
 for(unsigned i=0;i<3;i++)s->stage_filter[i]=(onepole){0,(uint32_t)c->stage_filter[i][0]&M24,(uint32_t)c->stage_filter[i][1]&M24};
 for(unsigned i=0;i<4;i++)s->feedback_filter[i]=(onepole){0,(uint32_t)c->feedback_filter[i][0]&M24,(uint32_t)c->feedback_filter[i][1]&M24};
 for(unsigned i=0;i<2;i++)s->output_filter[i]=(onepole){0,(uint32_t)c->output_filter[i][0]&M24,(uint32_t)c->output_filter[i][1]&M24};
 memcpy(s->cross_gain,c->cross_gain,sizeof s->cross_gain);memcpy(s->mix_coeff,c->mix_coeff,sizeof s->mix_coeff);
 memcpy(s->cross_mix,c->cross_mix,sizeof s->cross_mix);memcpy(s->output_mix,c->output_mix,sizeof s->output_mix);memcpy(s->wet,c->wet,sizeof s->wet);
 s->stereo=(uint32_t)c->four_returns;s->transition_frame=-1;s->update_stage=20;s->update_step=0;
 memcpy(s->output_target,s->output_mix,sizeof s->output_target);
 for(unsigned i=0;i<TAPS;i++){
  unsigned line=tap_line[i];uint32_t size=s->line[line].length,mod=c->tap_delay_frames[i]%size;
  s->tap[i]=(delay_tap){(uint8_t)line,mod?size-mod:0};
 }
}
static int config_valid(const native_audio_effect_config*c){
 if(!c||(c->four_returns!=0&&c->four_returns!=1))return 0;
 for(unsigned i=0;i<LINES;i++)if(!c->delay_frames[i]||c->delay_frames[i]>0x400000u||(c->delay_frames[i]&3))return 0;
 for(unsigned i=0;i<TAPS;i++)if(c->tap_delay_frames[i]&3)return 0;
 const int32_t *groups[]={c->input_filter,c->mix_coeff,c->cross_gain,c->cross_mix,c->wet,c->output_mix};
 const unsigned counts[]={2,7,8,4,2,6};
 for(unsigned k=0;k<sizeof counts/sizeof counts[0];k++)for(unsigned i=0;i<counts[k];i++)if(groups[k][i]< -0x800000||groups[k][i]>0x7fffff)return 0;
 for(unsigned i=0;i<3;i++)for(unsigned j=0;j<2;j++)if(c->stage_filter[i][j]< -0x800000||c->stage_filter[i][j]>0x7fffff)return 0;
 for(unsigned i=0;i<4;i++)for(unsigned j=0;j<2;j++)if(c->feedback_filter[i][j]< -0x800000||c->feedback_filter[i][j]>0x7fffff)return 0;
 for(unsigned i=0;i<2;i++)for(unsigned j=0;j<2;j++)if(c->output_filter[i][j]< -0x800000||c->output_filter[i][j]>0x7fffff)return 0;
 return 1;
}
native_audio_effect *native_audio_effect_create(const native_audio_effect_config*c){
 if(!config_valid(c))return NULL;
 native_audio_effect*s=calloc(1,sizeof *s);if(!s)return NULL;
 s->config=*c;
 for(unsigned i=0;i<LINES;i++){s->line[i].length=c->delay_frames[i];s->line[i].samples=calloc(c->delay_frames[i],sizeof(uint32_t));if(!s->line[i].samples){native_audio_effect_destroy(s);return NULL;}}
 setup(s);return s;
}
int native_audio_effect_transition_output(native_audio_effect*s,const int32_t target[6]){
 if(!s||!target)return -1;
 for(unsigned i=0;i<6;i++)if(target[i]< -0x800000||target[i]>0x7fffff)return -1;
 memcpy(s->output_target,target,sizeof s->output_target);s->transition_frame=0;return 0;
}
static void transition_output(native_audio_effect*s){
 if(s->transition_frame<0)return;
 if(s->transition_frame==0x150){memcpy(s->output_mix,s->output_target,sizeof s->output_mix);s->transition_frame=-1;return;}
 s->transition_frame++;
 for(unsigned i=0;i<6;i++){
  int64_t delta=sx(clamp24((int64_t)s->output_mix[i]-s->output_target[i]));
  s->output_mix[i]=(int32_t)sx(clamp24(((int64_t)s->output_target[i]*16777216LL+delta*0x7c49baLL*2)>>24));
 }
}
/* A delay target is expressed in bytes; the original aligns its resulting
 * cursor downward to 16 bytes, then wraps negative offsets by ring length. */
static int tap_target(const native_audio_effect*s,unsigned tap,int64_t bytes,uint32_t*out){
 const delay_line*l=&s->line[s->tap[tap].line];
 int64_t q=((int64_t)l->write*4-bytes)&~15LL, length=(int64_t)l->length*4;
 if(q<0)q+=((-q+length-1)/length)*length;
 if(q<0||q>=length)return 0;
 *out=(uint32_t)(q/4);return 1;
}
int native_audio_effect_update(native_audio_effect*s,const uint32_t words[66]){
 if(!s||!words)return -1;
 uint32_t normalized[66];
 for(unsigned i=0;i<66;i++){
  uint32_t hi=words[i]>>24;
  if(hi!=0 && !(hi==0xff && (words[i]&0x800000)))return -1;
  normalized[i]=words[i]&M24;
 }
 const uint32_t*w=normalized;
 /* First calculate all offsets that the immediate refresh will publish. */
 uint32_t pos[12], next[19];
 for(unsigned i=0;i<8;i++)if(!tap_target(s,13+i,sx(w[6+i]),&pos[i]))return -1;
 for(unsigned i=0;i<4;i++)if(!tap_target(s,25+i,(int64_t)s->config.tap_delay_frames[25+i]*4,&pos[8+i]))return -1;
 for(unsigned i=0;i<5;i++)next[i]=w[i];
 static const int32_t space[8]={0,0xe8,0x218,0x3a0,0,0xe8,0x218,0x3a0};
 for(unsigned i=0;i<8;i++)next[5+i]=clamp24(sx(w[5])+space[i]);
 for(unsigned i=0;i<4;i++)next[13+i]=w[14+i];
 next[17]=next[18]=w[18];
 /* Later cursor targets must be representable even after a line wraps. */
 for(unsigned i=0;i<19;i++)if(sx(next[i])<0)return -1;
 for(unsigned i=0;i<8;i++)s->tap[13+i].position=pos[i];
 for(unsigned i=0;i<4;i++)s->tap[25+i].position=pos[8+i];
 memcpy(s->update_delays,next,sizeof next);s->update_stage=0;s->update_step=0;
 for(unsigned i=0;i<8;i++)s->cross_gain[i]=(int32_t)sx(w[19+i]);
 for(unsigned i=0;i<2;i++)s->wet[i]=(int32_t)sx(w[27+i]);
 for(unsigned i=0;i<6;i++)s->output_target[i]=(int32_t)sx(w[29+i]);
 s->transition_frame=0;s->stereo=w[35]==4;
 onepole *filters[10]={&s->input_filter,&s->stage_filter[0],&s->stage_filter[1],&s->stage_filter[2],&s->feedback_filter[0],&s->feedback_filter[1],&s->feedback_filter[2],&s->feedback_filter[3],&s->output_filter[0],&s->output_filter[1]};
 for(unsigned i=0;i<10;i++)*filters[i]=(onepole){w[36+3*i],w[37+3*i],w[38+3*i]};
 return 0;
}
static int update_tap(native_audio_effect*s,uint32_t*work){
 if(s->update_stage==19){s->transition_frame=-1;s->update_stage=20;return 0;}
 if(s->update_stage>19)return 0;
 unsigned t=s->update_stage<13?s->update_stage:s->update_stage<17?21+s->update_stage-13:29+s->update_stage-17;
 if(s->update_step==0x100){s->update_stage++;s->update_step=0;return 0;}
 if(s->update_step==0x80){
  int64_t d=sx(s->update_delays[s->update_stage])-0x40;if(d<0)d=0;
  uint32_t pos;if(!tap_target(s,t,d,&pos))return -1;s->tap[t].position=pos;
 }
 int64_t gain=s->update_step<=0x80?0x7f0000-(int64_t)s->update_step*0x10000:-0x10000+(int64_t)(s->update_step-0x80)*0x10000;
 for(unsigned i=0;i<S;i++){work[t*S+i]=scale(work[t*S+i],(int32_t)gain);gain+=s->update_step<0x80?-0x10000:0x10000;}
 s->update_step+=0x10;return 0;
}
void native_audio_effect_destroy(native_audio_effect*s){if(s){for(unsigned i=0;i<LINES;i++)free(s->line[i].samples);free(s);}}
int native_audio_effect_reset(native_audio_effect*s){
 if(!s)return -1;
 for(unsigned i=0;i<LINES;i++){memset(s->line[i].samples,0,s->line[i].length*sizeof(uint32_t));s->line[i].write=0;}
 setup(s);return 0;
}
int native_audio_effect_process(native_audio_effect*s,int32_t*input,int32_t*r0,int32_t*r1,int32_t*r2,int32_t*r3){
 if(!s||!valid32(input)||!valid32(r0)||!valid32(r1)||!valid32(r2)||!valid32(r3))return -1;
 const int32_t*p[5]={input,r0,r1,r2,r3};
 for(unsigned i=0;i<5;i++)for(unsigned j=i+1;j<5;j++)if(!disjoint32(p[i],p[j]))return -1;
 transition_output(s);
 uint32_t wetin[FRAMES],work[TAPS*S],temp[FRAMES],*ret[4];int32_t*out[4]={r0,r1,r2,r3};
 uint32_t result[4][FRAMES];for(unsigned k=0;k<4;k++){ret[k]=result[k];for(unsigned i=0;i<FRAMES;i++)result[k][i]=(uint32_t)out[k][i]&M24;}
 for(unsigned i=0;i<FRAMES;i++)wetin[i]=(uint32_t)input[i]&M24;
 scale16(wetin,0x400000);scale16(wetin+S,0x400000);filter16(wetin,&s->input_filter);filter16(wetin+S,&s->input_filter);
 for(unsigned i=0;i<S;i++)wetin[i]=wetin[i*2];
 for(unsigned k=0;k<TAPS;k++){
  delay_tap*t=&s->tap[k];delay_line*l=&s->line[t->line];
  for(unsigned i=0;i<S;i++){work[k*S+i]=l->samples[t->position];if(++t->position==l->length)t->position=0;}
 }
#define W(k) (work+(k)*S)
 if(update_tap(s,work))return -1;
 for(unsigned i=0;i<4;i++)add16(W(1+i),W(0));
 for(unsigned i=0;i<4;i++)mac16(W(1+i),W(21+i),s->cross_mix[i]);
 for(unsigned i=0;i<4;i++)for(unsigned j=0;j<2;j++)mac16(W(25+i),W(5+2*i+j),s->cross_gain[2*i+j]);
 for(unsigned i=0;i<S;i++){W(9)[i]=add(W(14)[i],W(15)[i]);W(10)[i]=add(W(13)[i],W(16)[i]);}
 add16(W(9),W(17));add16(W(10),W(18));add16(W(9),W(20));add16(W(10),W(19));
 for(unsigned i=0;i<S;i++)W(11)[i]=add(W(9)[i],W(10)[i]);
 scale16(W(11),s->wet[1]);scale16(W(9),s->wet[0]);scale16(W(10),s->wet[0]);
 add16(W(9),W(29));add16(W(10),W(30));memcpy(W(29),W(9),2*S*sizeof(uint32_t));
 filter16(W(9),&s->output_filter[0]);filter16(W(10),&s->output_filter[1]);
 for(unsigned i=0;i<3;i++)filter16(W(14+2*i),&s->stage_filter[i]);
 for(unsigned k=0;k<4;k++)for(unsigned i=0;i<S;i++){
  int64_t a=0;for(unsigned j=0;j<4;j++)a=round56(a+2*sx(W(25+j)[i])*s->mix_coeff[3-k+j]);W(5+k)[i]=accum_out(a);
 }
 for(unsigned i=0;i<4;i++){add16(W(5+i),W(11));filter16(W(5+i),&s->feedback_filter[i]);}
 memcpy(W(0),wetin,S*sizeof(uint32_t));
 output16(W(21),W(1),W(25),W(29),s->output_mix[0],s->output_mix[1],s->output_mix[4],s->output_mix[5],s->stereo);
 output16(W(s->stereo?23:22),W(3),W(27),W(30),s->output_mix[2],s->output_mix[3],s->output_mix[4],s->output_mix[5],s->stereo);
 if(s->stereo){duplicate32(temp,W(23));add16(ret[2],temp);add16(ret[2]+S,temp+S);duplicate32(temp,W(24));add16(ret[3],temp);add16(ret[3]+S,temp+S);}
 duplicate32(temp,W(21));add16(ret[0],temp);add16(ret[0]+S,temp+S);duplicate32(temp,W(22));add16(ret[1],temp);add16(ret[1]+S,temp+S);
 static const uint8_t output_stage[LINES]={0,14,16,18,1,2,3,4,5,6,7,8,9,10};
 for(unsigned k=0;k<LINES;k++){delay_line*l=&s->line[k];for(unsigned i=0;i<S;i++){l->samples[l->write]=W(output_stage[k])[i];if(++l->write==l->length)l->write=0;}}
 for(unsigned i=0;i<FRAMES;i++)input[i]=(int32_t)sx(wetin[i]);
 for(unsigned k=0;k<4;k++)for(unsigned i=0;i<FRAMES;i++)out[k][i]=(int32_t)sx(result[k][i]);
#undef W
 return 0;
}
