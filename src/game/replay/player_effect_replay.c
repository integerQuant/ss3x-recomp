#include "replay/player_effect_replay.h"
#include "player/effects/effect_process.h"
#include "replay/replay_frames.h"
#include <errno.h>

static int transfer(struct ssx3_player_effect_process *p,struct ssx3_replay_frame *f,int restore)
{
 if(!p||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(!p->constructed||!p->world)return ENODATA;
 for(unsigned i=0;i<6;i++){
  struct ssx3_player_effect_setting *q=p->records[i].settings[8];
  if(!q||q->kind!=12||q->world!=p->world||q->binding.world!=p->world)return ENODATA;
  for(unsigned call=0;call<2;call++)for(unsigned j=0;j<19;j++){
   int e=restore?ssx3_replay_frame_read(f,&q->current[j],4):ssx3_replay_frame_write(f,&q->current[j],4);
   if(e)return e;
   e=restore?ssx3_replay_frame_read(f,&q->elapsed,4):ssx3_replay_frame_write(f,&q->elapsed,4);
   if(e)return e;
  }
 }
 return 0;
}
int ssx3_player_effect_replay_write(struct ssx3_player_effect_process *p,struct ssx3_replay_frame *f)
{return transfer(p,f,0);}
int ssx3_player_effect_replay_restore(struct ssx3_player_effect_process *p,struct ssx3_replay_frame *f)
{return transfer(p,f,1);}
