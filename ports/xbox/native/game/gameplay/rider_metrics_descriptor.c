#include "gameplay/rider_metrics_descriptor.h"
#include "gameplay/rider_metrics.h"
#include "gameplay/rider_metrics_assets.h"
#include "player/player_owner.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <string.h>

static int32_t signed_word(uint32_t word){int32_t v;memcpy(&v,&word,4);return v;}
static int32_t nearest_half_turn(float radians)
{
 int32_t v=signed_word(ssx3_native_pc24_integer_low_word(
  ssx3_native_pc24_mul_pair_extended(radians,0x1.ca5dcp+5f)));
 int32_t r=v%180;uint32_t a=(uint32_t)v-(uint32_t)r;
 if(r < -90)a-=180;else if(r>90)a+=180;
 return signed_word(a);
}
static int less_or_unordered(float a,float b)
{enum ssx3_numeric_order o=ssx3_native_original_compare_f32(a,b);return o==SSX3_NUM_LESS||o==SSX3_NUM_UNORDERED;}
static void set_bits(uint32_t *word,uint32_t mask,uint32_t bits)
{*word=(*word&~mask)|(bits&mask);}

int ssx3_rider_metrics_descriptor(struct ssx3_rider_metrics *m,const struct ssx3_rider_metrics_assets *assets,
 struct ssx3_rider_trick_code *out,int32_t a1,int32_t a2,int32_t a3,int32_t a4,int *found)
{
 if(!m||!m->player||!assets||!out||!found)return EINVAL;
 struct ssx3_rider_trick_state *t=&m->trick;
 out->first=out->second=0;*found=1;
 if(t->mode_68){
  set_bits(&out->first,7,(uint32_t)t->previous_air);
  set_bits(&out->second,7,(uint32_t)t->mode_68);
  if(a3)set_bits(&out->second,0x7000000u,0x3000000u);
  return 0;
 }
 if(t->flags[0])t->rotation_primary=-ssx3_native_original_load_store_f32(t->rotation_primary);
 if(t->air_state==4)t->rotation_secondary=-ssx3_native_original_load_store_f32(t->rotation_secondary);
 int32_t a=nearest_half_turn(t->rotation_primary);
 int32_t b=nearest_half_turn(t->rotation_secondary);
 int turns=a/180,flips=b/360;
 int nturn=turns<0?-turns:turns,nflip=flips<0?-flips:flips;
 if(t->ground_state){
  if(nturn<2 && (nturn!=1||less_or_unordered(t->ground_time,3.0f))){
   unsigned subtype=(unsigned)(t->air_state!=0)*2u+(t->ground_state==1?1u:2u);
   set_bits(&out->second,0xf00000u,subtype<<20);
   if(nturn>9)nturn=10;set_bits(&out->first,0x78u,(uint32_t)nturn<<3);return 0;
  }
  int subtype;
  if(nturn>=12)subtype=15;
  else if(nturn>=2)subtype=nturn>=6?14:13;
  else if(!less_or_unordered(t->ground_time,12.0f))subtype=t->ground_state==1?11:12;
  else if(!less_or_unordered(t->ground_time,9.0f))subtype=t->ground_state==1?9:10;
  else if(!less_or_unordered(t->ground_time,6.0f))subtype=t->ground_state==1?7:8;
  else subtype=t->ground_state==1?5:6;
  set_bits(&out->second,0xf00000u,(uint32_t)subtype<<20);return 0;
 }
 if(t->air_state){
  enum ssx3_numeric_order o=ssx3_native_original_compare_f32(t->air_time,50.0f);
  if(o==SSX3_NUM_LESS||o==SSX3_NUM_EQUAL){out->first=5;return 0;}
  set_bits(&out->first,7,(uint32_t)t->air_state);
  if(nturn>9)nturn=10;set_bits(&out->first,0x78u,(uint32_t)nturn<<3);
  if(m->player->spawn_stance){
   if(t->air_state==1){set_bits(&out->first,7,2);return 0;}
   if(t->air_state==2){set_bits(&out->first,7,1);return 0;}
  }
  return 0;
 }
 int remflip=nflip,remturn=nturn,combined=0;
 while(remflip>0&&remturn>2){--remflip;remturn-=3;++combined;}
 int ixturn=(a>0||nturn>14)?nturn+14:nturn;
 int ixflip=(b<0||nflip>5)?nflip+5:nflip;
 int recent=0;while(recent<3&&t->recent_tricks[recent])++recent;
 if(t->previous_ground==1)set_bits(&out->first,0x380u,0x280u);
 else if(t->previous_ground==2)set_bits(&out->first,0x380u,0x300u);
 else if(t->previous_air)set_bits(&out->first,0x380u,t->flags[0]?0x180u:0x100u);
 else if(t->flags[2])set_bits(&out->first,0x380u,0x200u);
 else if(t->flags[0])set_bits(&out->first,0x380u,0x80u);
 if(ixturn>28||ixflip>10){out->first=(out->first&0xf07fffffu)|0x400000u;out->second=0;return 0;}
 unsigned kind=(t->flags[1] && a2 ? assets->descriptor_table_alternate : assets->descriptor_table)[ixflip+ixturn*11];
 set_bits(&out->first,0xfc00000u,kind<<22);
 if(!kind){
  if(nturn>0)set_bits(&out->first,0xc00u,a<1?0x400u:0x800u);
  if(!nflip)set_bits(&out->first,0xf000u,(uint32_t)nturn<<12);
  set_bits(&out->first,0x70000u,(uint32_t)nflip<<16);
  if(nflip>0){
   unsigned bits;
   enum ssx3_numeric_order o=ssx3_native_original_compare_f32(t->rotation_secondary,0.0f);
   if(combined>0&&combined==nflip)bits=(o==SSX3_NUM_GREATER)?0x200000u:0x180000u;
   else bits=(o==SSX3_NUM_GREATER)?0x80000u:0x100000u;
   set_bits(&out->first,0x380000u,bits);
  }
 }
 if((kind||nflip>0)&&nflip>0&&nturn!=nflip*3&&nturn<15)
  set_bits(&out->first,0xf0000000u,(uint32_t)nturn<<28);
 if(a4==1)set_bits(&out->second,0x7000000u,0x4000000u);
 else if(a4==2)set_bits(&out->second,0x7000000u,0x5000000u);
 else if(a3)set_bits(&out->second,0x7000000u,0x3000000u);
 else if(!kind && (!combined || (out->first&0xf0000000u))) {
  if(a1 && !t->flags[0])set_bits(&out->second,0x7000000u,0x2000000u);
  else if(!nturn&&!nflip&&recent>0)set_bits(&out->second,0x7000000u,0x1000000u);
 }
 if(recent>0){
  set_bits(&out->second,0x3f8u,t->recent_tricks[0]<<3);
  if(recent>1){
   out->second|=0x400u;
   if(recent==2)set_bits(&out->second,0x3f800u,t->recent_tricks[1]<<11);
   else out->second=(out->second&0xfffc0fffu)|0xc00u;
  }
 }
 if(t->value_74)set_bits(&out->second,0xc0000u,t->value_74<<18);
 if(nflip<1&&nturn<1&&recent<1&&!t->value_74)*found=0;
 return 0;
}
