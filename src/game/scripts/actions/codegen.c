#include "scripts/actions/codegen.h"
#include "scripts/actions/names.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

struct pending { struct ssx3_action_instruction ins; size_t target; };
struct generator {struct pending *items;size_t count,capacity;uint64_t used;int error,swap_air;};
static int equal_name(const char *a,const char *b)
{
 while(*a&&*b){unsigned char x=(unsigned char)*a++,y=(unsigned char)*b++;
  if(x>='A'&&x<='Z')x+=(unsigned char)('a'-'A');
  if(y>='A'&&y<='Z')y+=(unsigned char)('a'-'A');if(x!=y)return 0;}
 return *a==*b;
}
static size_t emit(struct generator *g,unsigned op,unsigned dst,unsigned left,unsigned right,float immediate)
{
 if(g->count==g->capacity){
  size_t capacity=g->capacity?g->capacity*2:256;
  if(capacity<g->capacity||capacity>SIZE_MAX/sizeof *g->items){g->error=EOVERFLOW;return SIZE_MAX;}
  void *memory=realloc(g->items,capacity*sizeof *g->items);
  if(!memory){g->error=ENOMEM;return SIZE_MAX;}
  g->items=memory;g->capacity=capacity;
 }
 size_t i=g->count++;g->items[i]=(struct pending){.ins={.opcode=op,.destination=dst,.left=left,.right=right,.immediate=immediate},.target=SIZE_MAX};return i;
}
static int take(struct generator *g)
{for(unsigned i=0;i<64;i++)if(!(g->used&(UINT64_C(1)<<i))){g->used|=UINT64_C(1)<<i;return (int)i;}g->error=EOVERFLOW;return -1;}
static void release(struct generator *g,int slot)
{if(slot>=0&&slot<64)g->used&=~(UINT64_C(1)<<(unsigned)slot);}
static int make_result(struct generator *g,int requested)
{return requested>=0?requested:take(g);}
static int generate(struct generator *g,const struct ssx3_action_node *node,int requested,unsigned property)
{
 if(g->error||!node)return -1;
 unsigned kind=node->kind;
 if(kind==1){
  unsigned selected=node->value.reference.property;
  if(selected==5)selected=property;
  return generate(g,node->value.reference.symbol->expression,requested,selected);
 }
 if(kind==2||kind==3){
  unsigned operand;
  if(kind==2){
   unsigned selected=node->value.control.property;
   if(selected==5)selected=property;
   uint32_t index=node->value.control.index;
   if(g->swap_air){
    if(index==10)index=14;
    else if(index==14)index=10;
   }
   if(selected>5||index>154u||(96u+index*6u+selected)>1023u){g->error=EOVERFLOW;return -1;}
   operand=96u+index*6u+selected;
  }else{
   operand=64u+node->value.symbol;
   /* The current native invocation establishes only the zero padtype slot. */
   if(operand!=64){g->error=ENOTSUP;return -1;}
  }
  if(requested<0)return (int)operand;
  if(emit(g,1,(unsigned)requested,operand,0,0)==SIZE_MAX)return -1;
  return requested;
 }
 if(kind==4){
  int result=make_result(g,requested);if(result<0)return -1;
  if(emit(g,0,(unsigned)result,0,0,node->value.constant)==SIZE_MAX)return -1;
  return result;
 }
 if(kind==5){
  int condition=generate(g,node->value.child[0],-1,property);
  if(condition<0)return -1;
  size_t branch=emit(g,2,0,(unsigned)condition,0,0);
  release(g,condition);if(branch==SIZE_MAX)return -1;
  int result=make_result(g,requested);if(result<0)return -1;
  if(generate(g,node->value.child[1],result,property)<0)return -1;
  size_t jump=emit(g,3,0,0,0,0);if(jump==SIZE_MAX)return -1;
  g->items[branch].target=g->count;
  if(generate(g,node->value.child[2],result,property)<0)return -1;
  g->items[jump].target=g->count;
  return result;
 }
 if(kind<6||kind>33){g->error=EINVAL;return -1;}
 unsigned opcode=kind<=17?kind-2:kind==18?30:kind==19?31:kind-4;
 int left=generate(g,node->value.child[0],-1,property);if(left<0)return -1;
 int binary=(kind<=17)||(kind>=20&&kind<=23);
 int right=binary?generate(g,node->value.child[1],-1,property):0;
 if(binary&&right<0)return -1;
 release(g,left);if(binary)release(g,right);
 int result=make_result(g,requested);if(result<0)return -1;
 if(emit(g,opcode,(unsigned)result,(unsigned)left,(unsigned)right,0)==SIZE_MAX)return -1;
 return result;
}
int ssx3_action_compile_map(struct ssx3_action_parser *p,struct ssx3_native_action_map *out,int method_on_lt)
{
 if(!p||!out||out->instructions||p->native_error||p->lexer.had_error)return 0;
 struct generator g={0};size_t offsets[SSX3_GAME_ACTION_COUNT];
 for(unsigned i=0;i<SSX3_GAME_ACTION_COUNT;i++)offsets[i]=SIZE_MAX;
 for(unsigned i=0;i<SSX3_GAME_ACTION_COUNT;i++){
  const struct ssx3_action_symbol *symbol=NULL;
  const char *name=ssx3_game_action_names[i];
  if(equal_name(name,"AttackLeft"))name="White";
  else if(equal_name(name,"AttackRight"))name="Black";
  for(unsigned j=0;j<p->symbol_count;j++)if(equal_name(p->symbols[j].name,name)){symbol=&p->symbols[j];break;}
  if(!symbol)continue;
  g.swap_air=method_on_lt&&(i==0x15||(i>=0x1f&&i<=0x2d));
  offsets[i]=g.count;g.used=0;
  if(generate(&g,symbol->expression,0,5)<0||emit(&g,32,0,0,0,0)==SIZE_MAX)goto fail;
 }
 if(!g.count){g.error=EINVAL;goto fail;}
 struct ssx3_action_instruction *result=calloc(g.count,sizeof *result);
 if(!result){g.error=ENOMEM;goto fail;}
 for(size_t i=0;i<g.count;i++)result[i]=g.items[i].ins;
 for(size_t i=0;i<g.count;i++)if(g.items[i].target!=SIZE_MAX){
  if(g.items[i].target>=g.count||g.items[i].target<=i||g.items[i].target-i>0xffffu){free(result);g.error=EOVERFLOW;goto fail;}
  result[i].target=&result[g.items[i].target];
 }
 struct ssx3_native_action_map candidate={0};
 for(unsigned i=0;i<SSX3_GAME_ACTION_COUNT;i++)if(offsets[i]!=SIZE_MAX)candidate.actions[i]=&result[offsets[i]];
 candidate.instructions=result;candidate.instruction_count=g.count;*out=candidate;free(g.items);return 1;
fail:
 p->native_error=g.error?g.error:EINVAL;free(g.items);return 0;
}
