#include "gameplay/views/viewport_effect.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "services/process/game_process_context.h"
#include "rendering/effects/game_effect_buckets.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "services/process/process_startup.h"
#include "rendering/startup/process.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct viewport_state {int32_t mode;float factors[4];};
struct ssx3_gameplay_viewport_effect {
 struct ssx3_game_effect_node node;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_renderer_owner *renderer;
 int32_t state,pauses;
 float elapsed,duration;
 unsigned elapsed_written,duration_written,children;
 struct viewport_state saved,target;
};
/* 1C31A0 returns renderer+16C0; 1C3170 writes all five words. */
static void read_state(const struct ssx3_renderer_owner *r,struct viewport_state *s)
{s->mode=r->viewport_limit_mode;memcpy(s->factors,r->viewport_factors,sizeof s->factors);}
static void write_state(struct ssx3_renderer_owner *r,const struct viewport_state *s)
{r->viewport_limit_mode=s->mode;memcpy(r->viewport_factors,s->factors,sizeof s->factors);r->viewport_limit_initialized=1;}
static int capture(struct ssx3_gameplay_viewport_effect *o)
{
 if(!o||!o->renderer||!o->renderer->viewport_limit_initialized)return ENODATA;
 read_state(o->renderer,&o->saved);
 o->target.mode=o->saved.mode==2?2:1;
 o->target.factors[0]=o->saved.mode==2?0.0f:0.125f;
 o->target.factors[1]=o->saved.mode==2?1.0f:0.75f;
 o->target.factors[2]=o->target.factors[3]=1.0f;return 0;
}
static struct ssx3_game_effect_result before(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_node *other)
{(void)n;(void)other;return (struct ssx3_game_effect_result){.consumed=1};}
static struct ssx3_game_effect_result replace(struct ssx3_game_effect_node *n,struct ssx3_game_effect_node *other)
{return before(n,other);}
static int draw(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_draw_context *c)
{(void)n;(void)c;return 0;} /* 140580 */
static struct ssx3_game_effect_result destroy(struct ssx3_game_effect_node *n)
{
 struct ssx3_gameplay_viewport_effect *o=(struct ssx3_gameplay_viewport_effect *)n;
 if(!o->game||o->game->viewport_effect!=o||!o->renderer||!o->renderer->viewport_limit_borrowers)
  return (struct ssx3_game_effect_result){.native_error=EINVAL};
 if(o->children)return (struct ssx3_game_effect_result){.native_error=EBUSY};
 if(o->state)write_state(o->renderer,&o->saved);
 ssx3_game_effect_node_remove(n);o->game->viewport_effect=NULL;
 --o->renderer->viewport_limit_borrowers;free(o);
 return (struct ssx3_game_effect_result){.consumed=1};
}
static int update_node(struct ssx3_game_effect_node *n,const struct ssx3_game_effect_frame_context *c)
{(void)c;return ssx3_native_gameplay_viewport_frame(((struct ssx3_gameplay_viewport_effect *)n)->game);}
static int spatial_node(struct ssx3_game_effect_node *n){(void)n;return 0;}
static const struct ssx3_game_effect_ops ops={destroy,before,replace,draw,update_node,spatial_node};
int ssx3_native_gameplay_open_viewport_effect(struct ssx3_native_gameplay_state *g,struct ssx3_renderer *r)
{
 if(!g||!g->constructed||!g->process||!r||!r->owner||&r->owner->renderer!=r)return EINVAL;
 if(g->viewport_effect)return EBUSY;
 if(!g->process->startup||!g->process->startup->renderer_process||
    g->process->startup->renderer_process->renderer!=r->owner)return ENODATA;
 if(!g->process->effect_buckets.opened||g->process->effect_buckets.count<=3||!r->owner->viewport_limit_initialized)return ENODATA;
 if(g->process->effect_buckets.buckets[3].flags&1u)return ENOTSUP;
 if(r->owner->viewport_limit_borrowers==UINT_MAX)return EOVERFLOW;
 struct ssx3_gameplay_viewport_effect *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 o->node.ops=&ops;o->game=g;o->renderer=r->owner;o->elapsed_written=1;o->duration_written=1;
 int e=ssx3_game_effect_bucket_insert(&g->process->effect_buckets,3,&o->node);
 if(e){free(o);return e;}
 ++o->renderer->viewport_limit_borrowers;g->viewport_effect=o;
 return capture(o);
}
int ssx3_native_gameplay_viewport_state(const struct ssx3_native_gameplay_state *g,int32_t *out)
{if(!g||!g->constructed||!g->viewport_effect||!out)return EINVAL;*out=g->viewport_effect->state;return 0;}
int ssx3_native_gameplay_viewport_capture(struct ssx3_native_gameplay_state *g)
{if(!g||!g->constructed||!g->viewport_effect)return EINVAL;return capture(g->viewport_effect);}
int ssx3_native_gameplay_viewport_reset(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->viewport_effect)return EINVAL;
 struct ssx3_gameplay_viewport_effect *o=g->viewport_effect;
 if(o->state){o->state=0;write_state(o->renderer,&o->saved);}return 0;
}
int ssx3_native_gameplay_viewport_enable(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->viewport_effect)return EINVAL;
 struct ssx3_gameplay_viewport_effect *o=g->viewport_effect;
 if(!o->state){int e=capture(o);if(e)return e;}
 o->state=1;write_state(o->renderer,&o->target);return 0;
}
/* 1403E0 and 1405B0 share the reversal calculation but differ in
 * which direction complements the stored ratio. Their state-0/1 branches
 * deliberately leave some Source fields untouched. */
static int transition(struct ssx3_gameplay_viewport_effect *o,float duration,int to_target)
{
 int32_t state=o->state;
 if((state==2||state==3)&&(!o->elapsed_written||!o->duration_written))return ENODATA;
 if(to_target&&state==0){
  int e=capture(o);if(e)return e;
  o->elapsed=0.0f;o->elapsed_written=1;o->duration=duration;o->duration_written=1;
 }else if(!to_target&&state==1){
  o->elapsed=0.0f;o->elapsed_written=1;o->duration=duration;o->duration_written=1;
 }else if(state==2||state==3){
  double ratio=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(o->elapsed),o->duration);
  o->duration=duration;o->duration_written=1;
  if((to_target&&state==2)||(!to_target&&state==3))
   ratio=ssx3_native_pc24_subtract_reverse_memory(ratio,1.0f);
  float stored=ssx3_native_pc24_store_extended(ratio);
  o->elapsed=ssx3_native_original_mul_f32(stored,duration);o->elapsed_written=1;
 }
 o->state=to_target?3:2;return 0;
}
int ssx3_native_gameplay_viewport_fade_out(struct ssx3_native_gameplay_state *g,float duration)
{if(!g||!g->constructed||!g->viewport_effect)return EINVAL;return transition(g->viewport_effect,duration,0);}
int ssx3_native_gameplay_viewport_fade_in(struct ssx3_native_gameplay_state *g,float duration)
{if(!g||!g->constructed||!g->viewport_effect)return EINVAL;return transition(g->viewport_effect,duration,1);}
int ssx3_native_gameplay_viewport_pause(struct ssx3_native_gameplay_state *g,int pause)
{
 if(!g||!g->constructed||!g->viewport_effect)return EINVAL;
 struct ssx3_gameplay_viewport_effect *o=g->viewport_effect;
 if(o->state==2||o->state==3)o->pauses=0;
 else if((uint8_t)pause){uint32_t bits;memcpy(&bits,&o->pauses,4);++bits;memcpy(&o->pauses,&bits,4);}
 else if(o->pauses>0)--o->pauses;
 return 0;
}
static float interpolate(float target,float saved,float fraction)
{
 double value=ssx3_native_pc24_sub_extended(target,saved);
 value=ssx3_native_pc24_mul_extended(value,fraction);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(value,saved));
}
/* CC1C1/CC215's bucket3 +04 dispatch; frequency is the real 37E18C+14,
 * converted and stored as F32 before the x87 divide and elapsed addition. */
int ssx3_native_gameplay_viewport_frame(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->viewport_effect||!g->process)return EINVAL;
 struct ssx3_gameplay_viewport_effect *o=g->viewport_effect;
 if(o->pauses||(o->state!=2&&o->state!=3))return 0;
 if(!o->elapsed_written||!o->duration_written)return ENODATA;
 int32_t frequency;int e=ssx3_native_game_process_frequency(g->process,&frequency);if(e)return e;
 float rate=ssx3_native_original_i32_f32(frequency);
 double increment=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),rate);
 o->elapsed=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(increment,o->elapsed));
 if(ssx3_native_original_compare_f32(o->elapsed,o->duration)==SSX3_NUM_GREATER)
  return o->state==2?ssx3_native_gameplay_viewport_reset(g):ssx3_native_gameplay_viewport_enable(g);
 float fraction=ssx3_native_original_div_f32(o->elapsed,o->duration);
 if(o->state==2)fraction=ssx3_native_original_sub_f32(1.0f,fraction);
 struct viewport_state next;next.mode=o->saved.mode;
 next.factors[2]=interpolate(o->target.factors[2],o->saved.factors[2],fraction);
 next.factors[3]=interpolate(o->target.factors[3],o->saved.factors[3],fraction);
 next.factors[0]=interpolate(o->target.factors[0],o->saved.factors[0],fraction);
 next.factors[1]=interpolate(o->target.factors[1],o->saved.factors[1],fraction);
 write_state(o->renderer,&next);return 0;
}
int ssx3_native_gameplay_close_viewport_effect(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed)return EINVAL;
 if(!g->viewport_effect)return 0;
 if(g->post_menu&&!g->post_menu->closing)return EBUSY;
 if(!g->process)return EINVAL;
 struct ssx3_game_effect_buckets *b=&g->process->effect_buckets;
 if(b->retiring==&g->viewport_effect->node||b->merging==&g->viewport_effect->node)return EBUSY;
 struct ssx3_game_effect_result result=destroy(&g->viewport_effect->node);
 return result.native_error?result.native_error:(result.consumed?0:EBUSY);
}

int ssx3_native_gameplay_viewport_retain_child(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->viewport_effect)return EINVAL;
 if(g->viewport_effect->children==UINT_MAX)return EOVERFLOW;
 ++g->viewport_effect->children;return 0;
}
int ssx3_native_gameplay_viewport_release_child(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->viewport_effect||!g->viewport_effect->children)return EINVAL;
 --g->viewport_effect->children;return 0;
}
