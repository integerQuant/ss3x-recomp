#include "replay/replay_original_actors.h"
#include "replay/replay_frames.h"
#include "gameplay/session/owner.h"
#include "gameplay/world/world.h"
#include "grid/world/world.h"
#include "grid/motion/path.h"
#include "services/process/game_process_context.h"
#include "services/process/process_callbacks.h"
#include "grid/motion/deform_geometry.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <string.h>
struct actor_import {struct ssx3_native_gameplay_state *game;struct ssx3_replay_frame *from,*to;};
static uint32_t word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int take(struct actor_import *o,unsigned char *p,uint32_t size)
{return ssx3_replay_frame_read(o->from,p,size);}
static int put(struct actor_import *o,const unsigned char *p,uint32_t size)
{return ssx3_replay_frame_write(o->to,p,size);}
static int copy(struct actor_import *o,uint32_t size)
{
 uint32_t available;int e=ssx3_replay_frame_remaining(o->from,&available);if(e)return e;if(size>available)return ENODATA;
 while(size){unsigned char span[512];uint32_t n=size>sizeof span?(uint32_t)sizeof span:size;e=take(o,span,n);if(e)return e;e=put(o,span,n);if(e)return e;size-=n;}return 0;
}
static int path_cursor(struct actor_import *o,const unsigned char *p)
{
 uint32_t key=word(p),index=word(p+4);struct ssx3_grid_world *w=&o->game->world->parent.grid.world;
 unsigned category=key&255u;size_t slot=key>>8;
 struct ssx3_world_resource_collection *c=category==255?w->shared:category<w->category_count?w->categories[category]:NULL;
 struct ssx3_grid_path *path=c&&c->slots[8]&&slot<c->count[8]?c->slots[8][slot].object:NULL;
 if(!path||!path->ready)return ENODATA;if(index>INT32_MAX||index>=path->count)return ERANGE;return 0;
}
static int controller(struct actor_import *o,uint32_t kind,uint32_t object)
{
 unsigned char p[148];uint32_t size;int e;
 switch(kind){case 1:size=88;break;case 2:size=64;break;case 3:size=64;break;case 4:size=72;break;case 5:size=124;break;case 6:size=148;break;case 7:size=52;break;default:return ENOTSUP;}
 e=take(o,p,size);if(e)return e;
 if(kind==1){e=path_cursor(o,p+80);if(e)return e;memset(p+60,0,4);memset(p+67,0,13);}
 if(kind==2){uint32_t count=word(p);if(!count||count>INT32_MAX)return ERANGE;e=path_cursor(o,p+52);if(e)return e;if(word(p+60)!=object)return EILSEQ;
  uint32_t available;e=ssx3_replay_frame_remaining(o->from,&available);if(e)return e;if(count>available/4)return ENODATA;
  memset(p+25,0,3);memset(p+45,0,3);e=put(o,p,size);if(e)return e;return copy(o,count*4);}
 if(kind==3||kind==4)memset(p+53,0,11);
 if(kind==5){memset(p+68,0,12);memset(p+124,0,4);return put(o,p,128);}
 if(kind==6){if(word(p)!=object)return EILSEQ;memset(p+70,0,14);}
 if(kind==7){if(word(p)!=object)return EILSEQ;memset(p+40,0,12);}
 return put(o,p,size);
}
static int attachments(struct actor_import *o,uint32_t object)
{
 unsigned char p[52];int e=take(o,p,sizeof p);if(e)return e;
 uint32_t flags=word(p),kind=word(p+4),impulse=word(p+8),particles=word(p+12),splines=word(p+16);
 if(flags&~63u||particles>32||splines>INT32_MAX||!!(flags&16u)!=!!particles||!!(flags&32u)!=!!splines)return EILSEQ;
 if((flags&1u)&&(kind<1||kind>7))return ENOTSUP;if((flags&8u)&&impulse!=1)return ENOTSUP;
 for(uint32_t i=0;i<particles;i++)if(p[20+i]<1||p[20+i]>3)return ENOTSUP;
 memset(p+20+particles,0,32-particles);e=put(o,p,sizeof p);if(e)return e;
 if(flags&1u){e=controller(o,kind,object);if(e)return e;}
 if(flags&2u){unsigned char uv[80];e=take(o,uv,sizeof uv);if(e)return e;memset(uv+24,0,8);memset(uv+65,0,15);e=put(o,uv,sizeof uv);if(e)return e;}
 if(flags&4u){e=copy(o,28);if(e)return e;}
 if(flags&8u){unsigned char impulse_record[53];e=take(o,impulse_record,sizeof impulse_record);if(e)return e;memset(impulse_record+37,0,12);e=put(o,impulse_record,sizeof impulse_record);if(e)return e;}
 for(uint32_t i=0;i<particles;i++){
  if(p[20+i]==1){unsigned char prefix[5];e=take(o,prefix,sizeof prefix);if(e)return e;if(word(prefix)!=object)return EILSEQ;e=put(o,prefix,sizeof prefix);if(e)return e;
   if(!prefix[4]){unsigned char data[292];e=take(o,data,sizeof data);if(e)return e;memset(data+289,0,3);e=put(o,data,sizeof data);if(e)return e;}}
  else if(p[20+i]==2){unsigned char prefix[84];e=take(o,prefix,sizeof prefix);if(e)return e;if(word(prefix)!=object)return EILSEQ;memset(prefix+16,0,4);e=put(o,prefix,sizeof prefix);if(e)return e;
   if(!word(prefix+12)){unsigned char data[232];e=take(o,data,sizeof data);if(e)return e;memset(data+226,0,2);e=put(o,data,sizeof data);if(e)return e;}}
  else {unsigned char data[52];e=take(o,data,sizeof data);if(e)return e;if(word(data)!=object)return EILSEQ;memset(data+40,0,12);e=put(o,data,sizeof data);if(e)return e;}
 }
 for(uint32_t i=0;i<splines;i++){unsigned char spline[52];e=take(o,spline,sizeof spline);if(e)return e;if(word(spline+48)!=object)return EILSEQ;
  unsigned char cursor[8];memcpy(cursor,spline+32,4);memset(cursor+4,0,4);e=path_cursor(o,cursor);if(e)return e;
  memset(spline+40,0,8);e=put(o,spline,sizeof spline);if(e)return e;}
 return 0;
}
static int actor(struct actor_import *o)
{
 unsigned char prefix[26];int e=take(o,prefix,8);if(e)return e;uint32_t kind=word(prefix)&65535u;
 if(kind==18){e=put(o,prefix,8);if(e)return e;return copy(o,512);}
 if(kind==6||kind==12||kind>22)return ENOTSUP;
 e=take(o,prefix+8,8);if(e)return e;
 if(kind==0||(kind>=1&&kind<=4)||kind==13||kind==14||kind==17){
  e=take(o,prefix+16,10);if(e)return e;e=put(o,prefix,sizeof prefix);if(e)return e;
  if(prefix[25]){e=attachments(o,word(prefix+8));if(e)return e;}
  if(kind==0)return copy(o,8);if(kind==13||kind==17)return 0;
  if(kind==14){unsigned char tail[73];e=take(o,tail,sizeof tail);if(e)return e;memset(tail+45,0,4);memset(tail+61,0,4);return put(o,tail,sizeof tail);}
  unsigned char tail[69];uint32_t size=kind==4?69:41;e=take(o,tail,size);if(e)return e;memset(tail+17,0,4);e=put(o,tail,size);if(e)return e;
  return kind==2?copy(o,4):kind==3?copy(o,24):0;
 }
 e=put(o,prefix,16);if(e)return e;
 if(kind==22){o->to->xbox_fade_records=1;return 0;}
 if(kind==5){unsigned char head[36];e=take(o,head,sizeof head);if(e)return e;uint32_t count=word(head);
  if(count>INT32_MAX)return ERANGE;e=ssx3_grid_deform_geometry_count((int32_t)count);if(e)return e;
  uint32_t available;e=ssx3_replay_frame_remaining(o->from,&available);if(e)return e;if((uint64_t)count*80u+48u>available)return ENODATA;
  e=put(o,head,sizeof head);if(e)return e;e=copy(o,count*80);if(e)return e;unsigned char tail[48];e=take(o,tail,sizeof tail);if(e)return e;memset(tail+40,0,8);return put(o,tail,sizeof tail);}
 if(kind==7)return copy(o,8);if(kind==8)return copy(o,48);if(kind==9)return copy(o,36);if(kind==10||kind==16||kind==19)return 0;
 if(kind==11)return copy(o,12);
 if(kind==15){unsigned char tail[44];e=take(o,tail,sizeof tail);if(e)return e;memset(tail+12,0,16);return put(o,tail,sizeof tail);}
 if(kind==20||kind==21){unsigned char head[60];e=take(o,head,sizeof head);if(e)return e;uint32_t count=word(head),stride=kind==20?80:96;
  if(count<3||count>INT32_MAX)return ERANGE;uint32_t available;e=ssx3_replay_frame_remaining(o->from,&available);if(e)return e;if(count>available/stride)return ENODATA;
  e=put(o,head,sizeof head);if(e)return e;return copy(o,count*stride);}
 return ENOTSUP;
}
int ssx3_replay_original_actors(struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *from,struct ssx3_replay_frame *to)
{
 if(!g||!g->process||!g->world||!from||!to||from==to||from->encoding!=SSX3_REPLAY_FRAME_ORIGINAL||to->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(!g->process->callbacks||!ssx3_process_callbacks_is_actor(g->process->callbacks))return EPERM;
 struct actor_import o={g,from,to};unsigned char header[8];int e=take(&o,header,sizeof header);if(e)return e;uint32_t count=word(header),available;
 if(count>INT32_MAX||word(header+4))return EILSEQ;e=ssx3_replay_frame_remaining(from,&available);if(e)return e;if(count>available/8)return ENODATA;
 e=put(&o,header,sizeof header);if(e)return e;for(uint32_t i=0;i<count;i++){e=actor(&o);if(e)return e;}
 e=take(&o,header,sizeof header);if(e)return e;count=word(header);if(count>INT32_MAX||word(header+4))return EILSEQ;
 e=ssx3_replay_frame_remaining(from,&available);if(e)return e;if(count>available/4)return ENODATA;e=put(&o,header,sizeof header);if(e)return e;return copy(&o,count*4);
}
