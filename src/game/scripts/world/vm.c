#include "scripts/world/vm.h"
#include "scripts/world/process.h"
#include "scripts/world/missions.h"
#include "grid/objects/object.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "audio/world/sound_object_records.h"
#include "grid/actors/script_actor_ops.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* 16A3B0/16A4B0/16A5A0/16A690/16A760. Mixed arithmetic is
 * asymmetric: a left integer truncates a right float before the operation. */
static int arithmetic(unsigned op,const struct ssx3_world_map_value *l,const struct ssx3_world_map_value *r,struct ssx3_world_map_value *out)
{
 uint32_t lt=l->type,rt=r->type;uint32_t lb=l->value.bits,rb=r->value.bits;
 if(lt==3&&rt==3&&op==12){out->type=3;out->value.bits=lb+rb;return 0;}
 if((lt!=1&&lt!=2)||(rt!=1&&rt!=2)||(op==17&&(lt!=1||rt!=1)))return 0;
 if(lt==1){if(rt==2){float f;memcpy(&f,&rb,4);rb=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(f));}
  uint32_t bits=0;if(op==12)bits=lb+rb;else if(op==13)bits=lb-rb;else if(op==14)bits=lb*rb;
  else {int32_t x,y;memcpy(&x,&lb,4);memcpy(&y,&rb,4);if(!y||(x==INT32_MIN&&y==-1))return EDOM;int32_t v=op==15?x/y:x%y;memcpy(&bits,&v,4);}
  out->type=1;out->value.bits=bits;return 0;
 }
 float a,b;memcpy(&a,&lb,4);if(rt==1)b=ssx3_native_original_i32_f32((int32_t)rb);else memcpy(&b,&rb,4);double x=ssx3_native_pc24_load_extended(a),v;
 if(op==12)v=ssx3_native_pc24_add_memory_extended(x,b);else if(op==13)v=ssx3_native_pc24_sub_memory_extended(x,b);else if(op==14)v=ssx3_native_pc24_mul_extended(x,b);else v=ssx3_native_pc24_divide_memory(x,b);
 float f=ssx3_native_pc24_store_extended(v);memcpy(&out->value.bits,&f,4);out->type=2;return 0;
}
/* 16A000..16A190 compare equal tags as signed raw words, including
 * float tags. Only mixed float/int compares numeric floating values. */
static int ordered(unsigned op,const struct ssx3_world_map_value *l,const struct ssx3_world_map_value *r)
{
 int cmp=0;uint32_t a=l->value.bits,b=r->value.bits;
 if(l->type==r->type){int32_t x,y;memcpy(&x,&a,4);memcpy(&y,&b,4);cmp=(x>y)-(x<y);}
 else if(l->type==3&&r->type==1)cmp=(a>b)-(a<b);
 else if(l->type==1&&r->type==2){float f;memcpy(&f,&b,4);b=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_load_extended(f));int32_t x,y;memcpy(&x,&a,4);memcpy(&y,&b,4);cmp=(x>y)-(x<y);}
 else if(l->type==2&&r->type==1){float x,y;memcpy(&x,&a,4);y=ssx3_native_original_i32_f32((int32_t)b);enum ssx3_numeric_order c=ssx3_native_original_compare_f32(x,y);if(c==SSX3_NUM_UNORDERED)return 0;cmp=c==SSX3_NUM_LESS?-1:c==SSX3_NUM_GREATER?1:0;}
 else return 0;
 return op==5?cmp>=0:op==6?cmp>0:op==7?cmp<=0:cmp<0;
}
/* A retained Source VM frame, bounded to a root child-handler native47
 * completion whose 114D60 Sound child reports a real pending wait. */
struct ssx3_wscript_vm_continuation {
 const struct ssx3_wscript_program *program;unsigned function,destination;
 struct ssx3_world_map_value *regs;struct ssx3_wscript_vm_argument *stack;
 size_t pc,sp,register_count;struct ssx3_wscript_mission_node *node;
 struct ssx3_wscript_mission_child *child;struct ssx3_grid_object *object;
};
static void continuation_free(struct ssx3_wscript_vm_continuation *c)
{
 if(!c)return;const struct ssx3_wscript_function *f=&c->program->functions[c->function];
 for(size_t i=f->local_count;i>0;i--)ssx3_world_map_value_assign(&c->stack[i-1].value,&(struct ssx3_world_map_value){0});
 for(size_t i=c->register_count;i>0;i--)ssx3_world_map_value_assign(&c->regs[i-1],&(struct ssx3_world_map_value){0});
 free(c->stack);free(c->regs);if(c->object)ssx3_grid_object_query_release(c->object);ssx3_wscript_program_release(c->program);free(c);
}
/* Each reached native operation is admitted by its actual service owner. */
static int execute_frame(struct ssx3_wscript_process *process,const struct ssx3_wscript_program *program,unsigned function,struct ssx3_world_section_map *map,const struct ssx3_world_map_value *argument,struct ssx3_world_map_value *result,struct ssx3_wscript_vm_continuation *resume,unsigned depth)
{
 if(!process||!program||function>=program->function_count||!map||!result)return EINVAL;
 const struct ssx3_wscript_function *f=&program->functions[function];
 size_t register_count=program->functions[0].register_count;
 if(register_count<2)return ERANGE;
 struct ssx3_world_map_value *regs=NULL;struct ssx3_wscript_vm_argument *stack=NULL;size_t pc=0,sp=0;int error=0;
 if(resume){regs=resume->regs;stack=resume->stack;pc=resume->pc;sp=resume->sp;
  ssx3_world_map_value_assign(&regs[resume->destination],&(struct ssx3_world_map_value){0});}
 else {regs=calloc(register_count,sizeof *regs);stack=calloc(f->local_count,sizeof *stack);
  if(!regs||(f->local_count&&!stack)){free(regs);free(stack);return ENOMEM;}
  if(!ssx3_world_section_map_retain(map)){free(stack);free(regs);return EOVERFLOW;}
  regs[0].type=4;regs[0].value.map=map;if(argument)ssx3_world_map_value_assign(&regs[1],argument);pc=f->instruction;}
 while(pc<program->instruction_count){uint32_t ins=program->instructions[pc++];unsigned op=ins&255,dst=(ins>>8)&255,a=(ins>>16)&255,b=ins>>24;
  if(op<=2){int take=op==0;
   if(op){if(dst>=register_count){error=ERANGE;break;}struct ssx3_world_map_value *v=&regs[dst];int truth;
    if(v->type==0)truth=0;else if(v->type==1||v->type==3)truth=v->value.bits!=0;else if(v->type==2){float f32;memcpy(&f32,&v->value.bits,4);truth=f32!=0.0f;}else if(v->type==4)truth=v->value.map!=NULL;else if(v->type==5)truth=v->value.program!=NULL;else truth=1;
    take=op==1?truth:!truth;}
   if(take)pc=(ins>>16)&65535u;continue;
  }
  if(op==3||op==4||(op>=5&&op<=10)){if(dst>=register_count||a>=register_count||b>=register_count){error=ERANGE;break;}
   struct ssx3_world_map_value *l=&regs[a],*r=&regs[b];int v=0;
   if(op==3)v=ssx3_world_map_value_equal(l,r);
   else if(op>=5&&op<=8){if(l->type>=4||r->type>=4){error=ENOTSUP;break;}v=ordered(op,l,r);}
   else if(op==4){if(l->type==r->type||(l->type==2&&r->type==1)||(l->type==1&&r->type==2)||(l->type==3&&r->type==1))v=!ssx3_world_map_value_equal(l,r);}
   else {int lv=l->type&&(l->type==4?l->value.map!=NULL:l->type==5?l->value.program!=NULL:l->value.bits!=0),rv=r->type&&(r->type==4?r->value.map!=NULL:r->type==5?r->value.program!=NULL:r->value.bits!=0);v=op==10?(lv&&rv):(!l->type?0:(lv||rv));}
   struct ssx3_world_map_value value={.value.bits=(uint32_t)v,.type=1};ssx3_world_map_value_assign(&regs[dst],&value);continue;
  }
  if(op==34||op==35){if(dst>=register_count||a>=register_count){error=ERANGE;break;}struct ssx3_world_map_value value={0};struct ssx3_world_map_value *src=&regs[a];
   if(src->type==1){value.type=1;value.value.bits=op==34?!src->value.bits:0u-src->value.bits;}
   else if(src->type==2){float f;memcpy(&f,&src->value.bits,4);if(op==34){value.type=1;value.value.bits=(f==0.0f);}else{value.type=2;float neg=ssx3_native_pc24_store_extended(-ssx3_native_pc24_load_extended(f));memcpy(&value.value.bits,&neg,4);}}
   ssx3_world_map_value_assign(&regs[dst],&value);continue;}
  if(op==19||op==11){if(dst>=register_count||a>=register_count){error=ERANGE;break;}ssx3_world_map_value_assign(&regs[dst],&regs[a]);continue;}
  if(op>=20&&op<=23){if(dst>=register_count||pc>=program->instruction_count){error=ERANGE;break;}struct ssx3_world_map_value value={.value.bits=program->instructions[pc++],.type=op==20?3:(op==23?2:1)};ssx3_world_map_value_assign(&regs[dst],&value);continue;}
  if((op>=12&&op<=15)||op==17){if(dst>=register_count||a>=register_count||b>=register_count){error=ERANGE;break;}struct ssx3_world_map_value value={0};error=arithmetic(op,&regs[a],&regs[b],&value);if(error)break;ssx3_world_map_value_assign(&regs[dst],&value);continue;}
  if(op==18||op==28){if(dst>=register_count||a>=register_count||b>=register_count||regs[dst].type!=4||!regs[dst].value.map){error=ERANGE;break;}if(op==28&&regs[a].type>=4){error=ENOTSUP;break;}error=ssx3_world_section_map_assign(regs[dst].value.map,&regs[a],&regs[b]);if(error)break;if(op==28)regs[a].value.bits++;continue;}
  if(op==24){if(dst>=register_count||a>=register_count||b>=register_count||regs[a].type!=4||!regs[a].value.map){error=ERANGE;break;}struct ssx3_world_map_value empty={0};struct ssx3_world_map_value *found=ssx3_world_section_map_lookup(regs[a].value.map,&regs[b],&empty);ssx3_world_map_value_assign(&regs[dst],found);continue;}
  if(op==25){if(dst>=register_count){error=ERANGE;break;}struct ssx3_world_section_map *newmap=NULL;error=ssx3_world_section_map_open(&newmap,32);if(error)break;struct ssx3_world_map_value v={.value.map=newmap,.type=4};ssx3_world_map_value_assign(&regs[dst],&v);ssx3_world_section_map_release(&newmap);continue;}
  if(op==36){if(dst>=register_count||a>=register_count||b>=register_count||pc>=program->instruction_count){error=ERANGE;break;}if(regs[dst].type>=4||regs[a].type>=4||regs[b].type>=4){error=ENOTSUP;break;}uint32_t target=program->instructions[pc++];struct ssx3_world_map_value zero={.value.bits=0,.type=2};int negative=ordered(8,&regs[b],&zero);if(ordered(negative?5:7,&regs[dst],&regs[a])){struct ssx3_world_map_value v={0};error=arithmetic(12,&regs[dst],&regs[b],&v);if(error)break;ssx3_world_map_value_assign(&regs[dst],&v);pc=target;}continue;}
  if(op==27){if(dst>=register_count||a>=register_count||b>=register_count){error=ERANGE;break;}if(!regs[a].type)continue;if(regs[a].type!=5||!regs[a].value.program||regs[0].type!=4||!regs[0].value.map){error=ERANGE;break;}
   struct ssx3_world_map_value ret={0};error=execute_frame(process,regs[a].value.program,regs[a].auxiliary,regs[0].value.map,&regs[b],&ret,NULL,depth+1);if(!error)ssx3_world_map_value_assign(&regs[dst],&ret);ssx3_world_map_value_assign(&ret,&(struct ssx3_world_map_value){0});if(error)break;continue;}
  if(op==29){if(dst>=register_count||pc>=program->instruction_count){error=ERANGE;break;}struct ssx3_world_map_value v={.value.program=program,.auxiliary=program->instructions[pc++],.type=5};ssx3_world_map_value_assign(&regs[dst],&v);continue;}
  if(op==26)continue; /* jump table directly reaches the loop */
  if(op==16||op==30){if(dst>=register_count){error=ERANGE;break;}ssx3_world_map_value_assign(&regs[dst],&(struct ssx3_world_map_value){0});continue;}
  if(op==42){struct ssx3_world_map_value empty={0};ssx3_world_map_value_assign(result,&empty);break;}
  if(op==31){if(dst>=register_count){error=ERANGE;break;}ssx3_world_map_value_assign(result,&regs[dst]);break;}
  if(op==33){if(dst>=register_count||b>sp){error=ERANGE;break;}sp-=b;
   struct ssx3_wscript_vm_continuation *candidate=NULL;struct ssx3_wscript_mission_node *node=process->mission_current;
   int admissible=!resume&&depth==0&&process->vm_depth==1&&a==47&&b==0&&process->mission_frame.active&&
    (process->mission_frame.stage==1||process->mission_frame.stage==2||process->mission_frame.stage==3)&&
    process->mission_child_current&&node&&node->is_challenge&&node->current_child>=0&&
    (size_t)node->current_child+1==node->definition.child_count&&!process->vm_continuation;
   if(admissible){candidate=calloc(1,sizeof *candidate);if(!candidate){error=ENOMEM;break;}
    if(!ssx3_wscript_program_retain(program)){free(candidate);error=EOVERFLOW;break;}
    candidate->object=process->current_object;
    if(candidate->object&&!ssx3_grid_object_query_retain(candidate->object)){ssx3_wscript_program_release(program);free(candidate);error=EBUSY;break;}}
   unsigned saved_suspend=process->vm_can_suspend;process->vm_can_suspend=admissible;
   struct ssx3_world_map_value returned={0};error=ssx3_wscript_invoke_native(process,a,stack+sp,b,&returned);
   process->vm_can_suspend=saved_suspend;
   if(error==EBUSY&&candidate&&node->completion_stage==10&&!node->completion_error){
    candidate->program=program;candidate->function=function;candidate->destination=dst;candidate->regs=regs;candidate->stack=stack;
    candidate->pc=pc;candidate->sp=sp;candidate->register_count=register_count;candidate->node=node;candidate->child=process->mission_child_current;
    process->vm_continuation=candidate;ssx3_world_map_value_assign(&returned,&(struct ssx3_world_map_value){0});return EBUSY;}
   if(candidate){if(candidate->object)ssx3_grid_object_query_release(candidate->object);ssx3_wscript_program_release(program);free(candidate);}
   if(error){fprintf(stderr,"WSCRIPT_NATIVE_STOP id=%u error=%d pc=%zu function=%u\n",a,error,pc-1,function);ssx3_world_map_value_assign(&returned,&(struct ssx3_world_map_value){0});break;}
   ssx3_world_map_value_assign(&regs[dst],&returned);ssx3_world_map_value_assign(&returned,&(struct ssx3_world_map_value){0});continue;}
  if(op==32){if(sp>=f->local_count||a>=register_count){error=ERANGE;break;}stack[sp].slot=dst;ssx3_world_map_value_assign(&stack[sp].value,&regs[a]);sp++;continue;}
  if(op>=37&&op<=41){if(sp>=f->local_count){error=ERANGE;break;}uint32_t bits;
   if(op==37||op==38||op==39){if(pc>=program->instruction_count){error=ERANGE;break;}bits=program->instructions[pc++];}
   else if(op==40)bits=a;
   else {float value=ssx3_native_original_i32_f32((int32_t)a);memcpy(&bits,&value,4);}
   struct ssx3_world_map_value value={.value.bits=bits,.type=(op==38||op==41)?2:1};stack[sp].slot=dst;ssx3_world_map_value_assign(&stack[sp].value,&value);sp++;continue;
  }
  /* 16AB4F skips opcode bytes greater than 42. */
  continue;
 }
 for(size_t i=f->local_count;i>0;i--)ssx3_world_map_value_assign(&stack[i-1].value,&(struct ssx3_world_map_value){0});
 for(size_t i=register_count;i>0;i--)ssx3_world_map_value_assign(&regs[i-1],&(struct ssx3_world_map_value){0});
 free(stack);free(regs);if(resume){resume->stack=NULL;resume->regs=NULL;ssx3_wscript_program_release(resume->program);if(resume->object)ssx3_grid_object_query_release(resume->object);free(resume);process->vm_continuation=NULL;}return error;
}

int ssx3_wscript_vm_execute(struct ssx3_wscript_process *process,const struct ssx3_wscript_program *program,unsigned function,struct ssx3_world_section_map *map,struct ssx3_world_map_value *result)
{
 if(!process||!program)return EINVAL;
 if(process->vm_depth==SIZE_MAX||!ssx3_wscript_program_retain(program))return EOVERFLOW;
 const void *previous_owner=process->vm_native_owner;uint64_t previous_generation=process->vm_native_generation;
 uint64_t own_generation=0;
 if(!previous_owner){
  if(process->vm_native_sequence==UINT64_MAX){ssx3_wscript_program_release(program);return EOVERFLOW;}
  own_generation=++process->vm_native_sequence;
  process->vm_native_owner=process;process->vm_native_generation=own_generation;
 }
 ++process->vm_depth;
 int e=execute_frame(process,program,function,map,NULL,result,NULL,0);
 --process->vm_depth;
 if(own_generation){
  if(process->object_stop_borrowers&&process->actor_services&&process->actor_services->process&&
     process->actor_services->process->frontend&&process->actor_services->process->frontend->audio&&
     process->actor_services->process->frontend->audio->owner){
   struct ssx3_sound_cancel_outcome stop_out={0};
   int ae=ssx3_sound_object_stop_abort_owned_continue(process->actor_services->process->frontend->audio->owner,process,own_generation,&stop_out);
   if(!e&&ae)e=ae;
  }
  process->vm_native_owner=previous_owner;process->vm_native_generation=previous_generation;
 }
 ssx3_wscript_program_release(program);return e;
}

void ssx3_wscript_vm_abort(struct ssx3_wscript_process *p)
{if(p&&p->vm_continuation){struct ssx3_wscript_vm_continuation *c=p->vm_continuation;p->vm_continuation=NULL;
 if(c->node&&!c->node->completion_error)c->node->completion_error=ECANCELED;continuation_free(c);}}
int ssx3_wscript_vm_resume(struct ssx3_wscript_process *p)
{
 if(!p||!p->vm_continuation)return EINVAL;if(p->vm_depth==SIZE_MAX)return EOVERFLOW;struct ssx3_wscript_vm_continuation *c=p->vm_continuation;
 const void *previous_owner=p->vm_native_owner;uint64_t previous_generation=p->vm_native_generation;
 uint64_t own_generation=0;
 if(!previous_owner){
  if(p->vm_native_sequence==UINT64_MAX)return EOVERFLOW;
  own_generation=++p->vm_native_sequence;
  p->vm_native_owner=p;p->vm_native_generation=own_generation;
 }
 struct ssx3_wscript_mission_child *saved=p->mission_child_current;p->mission_child_current=c->child;
 ++p->vm_depth;int e=ssx3_wscript_challenge_complete_resume(p,c->node);
 if(!e){struct ssx3_world_map_value result={0};e=execute_frame(p,c->program,c->function,c->regs[0].value.map,NULL,&result,c,0);
  ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}
 --p->vm_depth;p->mission_child_current=saved;
 if(own_generation){
  if(p->object_stop_borrowers&&p->actor_services&&p->actor_services->process&&
     p->actor_services->process->frontend&&p->actor_services->process->frontend->audio&&
     p->actor_services->process->frontend->audio->owner){
   struct ssx3_sound_cancel_outcome stop_out={0};
   int ae=ssx3_sound_object_stop_abort_owned_continue(p->actor_services->process->frontend->audio->owner,p,own_generation,&stop_out);
   if(!e&&ae)e=ae;
  }
  p->vm_native_owner=previous_owner;p->vm_native_generation=previous_generation;
 }
 if(e!=EBUSY&&p->vm_continuation)ssx3_wscript_vm_abort(p);return e;
}
