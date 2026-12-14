#include "gameplay/states/transition_manager.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include "rendering/renderer/internal.h"
#include "scripts/runtime/script_scope.h"
#include "scripts/runtime/script_event_value.h"
#include <errno.h>
#include <string.h>

/* F78D0: modes 0/1 have real initialized color values. Other selectors read
 * unwritten callee-stack cells; Source type7 overrides those cells with white. */
static struct ssx3_transition_shape *shape(struct ssx3_transition_manager *m,int32_t type,int32_t color)
{
 const float black[4]={1,0,0,0},white[4]={1,1,1,1};
 const float *rgba=(type==7||color==1)?white:black;
 switch(type){
 case 1:case 7:return ssx3_transition_shape_solid(m->pool,rgba);
 case 2:return ssx3_transition_shape_linear(m->pool,rgba,-1,0);
 case 3:return ssx3_transition_shape_linear(m->pool,rgba,1,0);
 case 4:return ssx3_transition_shape_linear(m->pool,rgba,0,-1);
 case 5:return ssx3_transition_shape_linear(m->pool,rgba,0,1);
 case 6:return ssx3_transition_shape_radial(m->pool,rgba,&m->renderer->owner->world->random);
 default:return NULL;
 }
}
/* F6A40(type9) -> F6940 -> 14F930 decrements the actual active group before
 * reset. A native failure preserves that continuation rather than decrementing
 * a second time. */
int ssx3_transition_script_stop(struct ssx3_transition_manager *m)
{
 if(!m)return EINVAL;
 if(!m->script_stop_pending&&m->script_type!=9){--m->script.active_groups;m->script_stop_pending=1;}
 if(m->script_stop_pending){int e=ssx3_transition_manager_reset(m);if(e)return e;m->script_stop_pending=0;}
 m->script_type=9;m->script_id=-1;m->script_fade_in=m->script_hold=m->script_fade_out=m->script_elapsed=0;
 m->script_error=0;return 0;
}
/* F6940's seven typed scalar arguments are consumed synchronously and copied
 * into the embedded F68D0 owner; no caller stack pointer survives this call. */
int ssx3_transition_script_select(struct ssx3_transition_manager *m,const struct ssx3_transition_script_command *c)
{
 if(!m||!c||m->closing||!m->pool)return EINVAL;
 if(m->script_error)return m->script_error;
 int e=ssx3_transition_script_stop(m);if(e)return e;
 if(c->type==9)return 0;
 double end=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(c->total_frames),c->fade_in_frames);
 end=ssx3_native_pc24_add_memory_extended(end,c->fade_out_frames);
 enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(end,ssx3_native_pc24_load_extended(c->current_frames));
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)return 0;
 /* Type0 returns null shapes, and out-of-range Source entries are null; the
  * subsequent draw dereferences that absent backing. Type8 is handled by the
  * enclosing F5480 branch. Preserve these domains as guards. */
 if(c->type<1||c->type>6)return ENOTSUP; /* Type7 capture needs defined image backing. */
 if(c->type!=7&&(c->color<0||c->color>1))return ENOTSUP;
 if(!m->renderer||!m->renderer->owner||!m->renderer->owner->world)return ENODATA;
 unsigned available=0;for(unsigned i=0;i<4;i++)if(!m->pool->occupied[i])++available;
 if(available<(c->type==7?1u:2u))return ENOTSUP; /* Source fallback owner not admitted */
 m->script_type=c->type;m->script_id=c->script_id;m->script_color=c->color;
 m->script_fade_in=ssx3_native_original_mul_f32(c->fade_in_frames,0x1.111112p-6f);
 m->script_fade_out=ssx3_native_original_mul_f32(c->fade_out_frames,0x1.111112p-6f);
 m->script_hold=ssx3_native_original_mul_f32(c->total_frames,0x1.111112p-6f);
 m->script_elapsed=0.0f;++m->script.active_groups;
 struct ssx3_transition_shape *second=shape(m,c->type,c->color),*first=NULL;
 if(c->type!=7)first=shape(m,c->type,c->color);
 if(!second||(c->type!=7&&!first)){e=ENOTSUP;goto failed;}
 if(c->type==7)e=ssx3_transition_manager_start_capture(m,2,NULL,second,0,0,m->script_hold,NULL);
 else e=ssx3_transition_manager_start_plain(m,2,first,second,m->script_hold,m->script_fade_out,m->script_fade_in,NULL);
 if(e)goto failed;
 return 0;
failed:
 /* The owner remains reachable for real stop/reset after a partial native
  * transition. Unpublished pool entries are released through their owner. */
 if(first)(void)ssx3_transition_shape_release(m->pool,&first);
 if(second)(void)ssx3_transition_shape_release(m->pool,&second);
 m->script_error=e;return e;
}
/* F6A70 receives actual elapsed frame input from its script actor caller. */
int ssx3_transition_script_advance(struct ssx3_transition_manager *m,float elapsed_frames)
{
 if(!m)return EINVAL;if(m->script_error)return m->script_error;
 if(m->script_id<0)return 0;
 double elapsed=ssx3_native_pc24_mul_pair_extended(elapsed_frames,0x1.111112p-6f);
 m->script_elapsed=ssx3_native_pc24_add_store(elapsed,m->script_elapsed);
 double end=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(m->script_hold),m->script_fade_out);
 end=ssx3_native_pc24_add_memory_extended(end,m->script_fade_in);
 end=ssx3_native_pc24_sub_memory_extended(end,0.01f);
 enum ssx3_numeric_order order=ssx3_native_pc24_compare_registers(end,ssx3_native_pc24_load_extended(m->script_elapsed));
 if(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL)return ssx3_transition_script_stop(m);
 return 0;
}

/* F5480 reads the live authored event during the observer callback. The
 * enclosing composite owns and checks the channel side effects before this
 * call; only scalar values are copied into the Transition owner. */
int ssx3_transition_script_event(struct ssx3_transition_manager *m,
 const struct ssx3_native_script_scope *scope,const struct ssx3_native_script_event_item *event,float frame)
{
 if(!scope||!event||!event->extra||event->extra_bytes<1)return EINVAL;
 const unsigned char *extra=event->extra;int8_t type;memcpy(&type,extra,1);
 if(type==8||!event->parameter||type<1||!m)return 0;
 if(type==9)return ssx3_transition_script_stop(m);
 if(type==7||type>9)return ENOTSUP; /* 14FAD0 capture has unwritten first-use backing. */
 if(event->extra_bytes<6)return ENODATA;
 int8_t color;int16_t arg7,arg5;
 memcpy(&color,extra+1,1);memcpy(&arg7,extra+2,2);memcpy(&arg5,extra+4,2);
 struct ssx3_transition_script_command c={.script_id=scope->script_id,.type=type,.color=color,
  .current_frames=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(frame),ssx3_native_original_i32_f32((int32_t)event->start))),
  .total_frames=ssx3_native_original_i32_f32(arg5),
  .fade_in_frames=ssx3_native_original_u32_f32(event->parameter),.fade_out_frames=ssx3_native_original_i32_f32(arg7)};
 return ssx3_transition_script_select(m,&c);
}
