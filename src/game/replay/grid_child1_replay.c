#include "grid/class4/attachments.h"
#include "grid/objects/object.h"
#include "services/process/game_process_context.h"
#include "rendering/renderer/owner.h"
#include "replay/replay_frames.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static void child1_word(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static uint32_t child1_read_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void child1_put(unsigned char *p,const void *v){uint32_t bits;memcpy(&bits,v,4);child1_word(p,bits);}
static void child1_get(const unsigned char *p,void *v){uint32_t bits=child1_read_word(p);memcpy(v,&bits,4);}
int ssx3_grid_child1_replay_write(const struct ssx3_grid_particle_child *c,const struct ssx3_grid_object *object,struct ssx3_replay_frame *f)
{
 if(!c||c->source_kind!=1||!object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char prefix[5];child1_word(prefix,object->draw.lighting_subject.handle);prefix[4]=c->emitter.finished;
 int e=ssx3_replay_frame_write(f,prefix,sizeof prefix);if(e||prefix[4])return e;
 unsigned char data[292]={0};const unsigned char *parameters=(const void *)&c->parameters;
 for(unsigned i=0;i<54;i++)child1_put(data+4*i,parameters+4*i);
 for(unsigned i=0;i<16;i++)child1_put(data+216+4*i,&c->transform[i]);
 child1_put(data+280,&c->emitter.remaining);child1_put(data+284,&c->emitter.curve.elapsed);data[288]=c->emitter.enabled;
 return ssx3_replay_frame_write(f,data,sizeof data);
}
int ssx3_grid_child1_replay_restore(struct ssx3_grid_particle_child **out,struct ssx3_native_game_process_context *process,struct ssx3_render_world *render,struct ssx3_grid_object *object,struct ssx3_replay_frame *f)
{
 if(!out||*out||!process||!render||!object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char prefix[5];int e=ssx3_replay_frame_read(f,prefix,sizeof prefix);if(e)return e;
 if(child1_read_word(prefix)!=object->draw.lighting_subject.handle)return ENOTSUP;
 struct ssx3_grid_particle_child *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->source_kind=1;c->process=process;c->object=object;++process->attachment_count_37de30;++process->emitter_count_37de34;*out=c;
 if(prefix[4]){c->emitter.finished=1;memcpy(c->transform,render->identity_matrix,sizeof c->transform);return 0;}
 unsigned char data[292];e=ssx3_replay_frame_read(f,data,sizeof data);if(e)return e;
 unsigned char *parameters=(void *)&c->parameters;for(unsigned i=0;i<54;i++)child1_get(data+4*i,parameters+4*i);
 for(unsigned i=0;i<16;i++)child1_get(data+216+4*i,&c->transform[i]);
 e=ssx3_particle_emitter_configure(&c->emitter,&c->parameters,c->transform,render->zero_vector,&render->random);if(e)return e;
 child1_get(data+280,&c->emitter.remaining);child1_get(data+284,&c->emitter.curve.elapsed);c->emitter.enabled=data[288];
 ssx3_particle_curve_calculate_bounds(&c->emitter.curve,&c->emitter.bounds);return 0;
}
