#include "scripts/actions/parser.h"
#include "scripts/actions/builtins.h"
#include "scripts/actions/math.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>

void ssx3_action_parser_initialize(struct ssx3_action_parser *p,const void *bytes,size_t size)
{
 memset(p,0,sizeof *p);
 ssx3_action_nodes_initialize(&p->nodes);
 ssx3_action_lexer_initialize(&p->lexer,bytes,size);
}
static int advance(struct ssx3_action_parser *p)
{
 if(ssx3_action_lexer_next(&p->lexer))return 1;
 p->native_error=EIO;
 return 0;
}
/* Source 200C70: right-associative conditional expression. Both arms are
 * parsed before the constant condition is folded, including their diagnostics.
 * Source's constant-fold branch retains the condition node in its arena. */
struct ssx3_action_node *ssx3_action_parse_expression(struct ssx3_action_parser *p)
{
 struct ssx3_action_node *condition=ssx3_action_parse_logical_or(p),*yes,*no,*result;
 if(!condition)return NULL;
 if(p->lexer.token!=6)return condition;
 if(!advance(p)){ssx3_action_node_release(&p->nodes,condition);return NULL;}
 yes=ssx3_action_parse_expression(p);
 if(!yes){ssx3_action_node_release(&p->nodes,condition);return NULL;}
 if(p->lexer.token!=7){
  p->lexer.had_error=1;
  ssx3_action_node_release(&p->nodes,condition);
  ssx3_action_node_release(&p->nodes,yes);
  return NULL;
 }
 if(!advance(p)){
  ssx3_action_node_release(&p->nodes,condition);
  ssx3_action_node_release(&p->nodes,yes);
  return NULL;
 }
 no=ssx3_action_parse_expression(p);
 if(!no){
  ssx3_action_node_release(&p->nodes,condition);
  ssx3_action_node_release(&p->nodes,yes);
  return NULL;
 }
 if(condition->kind==4){
  if(!ssx3_native_float_equal(condition->value.constant,0.0f)){
   ssx3_action_node_release(&p->nodes,no);return yes;
  }
  ssx3_action_node_release(&p->nodes,yes);return no;
 }
 result=ssx3_action_node_allocate(&p->nodes);
 if(!result){
  p->native_error=ENOMEM;
  ssx3_action_node_release(&p->nodes,condition);
  ssx3_action_node_release(&p->nodes,yes);
  ssx3_action_node_release(&p->nodes,no);
  return NULL;
 }
 result->kind=5;
 result->value.child[0]=condition;
 result->value.child[1]=yes;
 result->value.child[2]=no;
 return result;
}

/* 200B90 parses every RHS before applying its original constant folds. */
struct ssx3_action_node *ssx3_action_parse_logical_or(struct ssx3_action_parser *p)
{
 struct ssx3_action_node *left=ssx3_action_parse_logical_and(p),*right,*parent;
 int known_true;
 if(!left)return NULL;
 known_true=left->kind==4&&!ssx3_native_float_equal(left->value.constant,0.0f);
 while(p->lexer.token==12){
  if(!advance(p)){ssx3_action_node_release(&p->nodes,left);return NULL;}
  right=ssx3_action_parse_logical_and(p);
  if(!right){ssx3_action_node_release(&p->nodes,left);return NULL;}
  if(known_true){
   left->value.constant=1.0f;
   ssx3_action_node_release(&p->nodes,right);
  }else if(right->kind==4){
   if(!ssx3_native_float_equal(right->value.constant,0.0f)){
    right->value.constant=1.0f;
    known_true=1;
    ssx3_action_node_release(&p->nodes,left);
    left=right;
   }else ssx3_action_node_release(&p->nodes,right);
  }else if(left->kind==4){
   ssx3_action_node_release(&p->nodes,left);
   left=right;
  }else{
   parent=ssx3_action_node_allocate(&p->nodes);
   if(!parent){
    p->native_error=ENOMEM;
    ssx3_action_node_release(&p->nodes,left);
    ssx3_action_node_release(&p->nodes,right);
    return NULL;
   }
   parent->kind=6;parent->value.child[0]=left;parent->value.child[1]=right;
   left=parent;
  }
 }
 return left;
}

/* 200AB0: parse each RHS even after a compile-time false LHS. */
struct ssx3_action_node *ssx3_action_parse_logical_and(struct ssx3_action_parser *p)
{
 struct ssx3_action_node *left=ssx3_action_parse_comparison(p),*right,*parent;
 int known_false;
 if(!left)return NULL;
 known_false=left->kind==4&&ssx3_native_float_equal(left->value.constant,0.0f);
 while(p->lexer.token==13){
  if(!advance(p)){ssx3_action_node_release(&p->nodes,left);return NULL;}
  right=ssx3_action_parse_comparison(p);
  if(!right){ssx3_action_node_release(&p->nodes,left);return NULL;}
  if(known_false)ssx3_action_node_release(&p->nodes,right);
  else if(right->kind==4){
   if(ssx3_native_float_equal(right->value.constant,0.0f)){
    known_false=1;
    ssx3_action_node_release(&p->nodes,left);
    left=right;
   }else{
    ssx3_action_node_release(&p->nodes,right);
    if(left->kind==4)left->value.constant=1.0f;
   }
  }else if(left->kind==4){
   ssx3_action_node_release(&p->nodes,left);left=right;
  }else{
   parent=ssx3_action_node_allocate(&p->nodes);
   if(!parent){
    p->native_error=ENOMEM;
    ssx3_action_node_release(&p->nodes,left);
    ssx3_action_node_release(&p->nodes,right);
    return NULL;
   }
   parent->kind=7;parent->value.child[0]=left;parent->value.child[1]=right;
   left=parent;
  }
 }
 return left;
}

/* 2008A0 uses FCOMP for ordering and FUCOMPP for equality. */
struct ssx3_action_node *ssx3_action_parse_comparison(struct ssx3_action_parser *p)
{
 struct ssx3_action_node *left=ssx3_action_parse_sum(p),*right,*parent;
 if(!left)return NULL;
 while(p->lexer.token>=14&&p->lexer.token<=19){
  uint32_t token=p->lexer.token;
  if(!advance(p)){ssx3_action_node_release(&p->nodes,left);return NULL;}
  right=ssx3_action_parse_sum(p);
  if(!right){ssx3_action_node_release(&p->nodes,left);return NULL;}
  if(left->kind==4&&right->kind==4){
   int value;
   if(token>=18){
    int equal=ssx3_native_float_equal(right->value.constant,left->value.constant);
    value=token==18?equal:!equal;
   }else{
    enum ssx3_numeric_order order=ssx3_native_original_compare_f32(left->value.constant,right->value.constant);
    switch(token){
    case 14:value=order==SSX3_NUM_GREATER;break;
    case 15:value=order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL;break;
    case 16:value=order==SSX3_NUM_LESS;break;
    default:value=order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL;break;
    }
   }
   left->value.constant=value?1.0f:0.0f;
   ssx3_action_node_release(&p->nodes,right);
  }else{
   parent=ssx3_action_node_allocate(&p->nodes);
   if(!parent){
    p->native_error=ENOMEM;
    ssx3_action_node_release(&p->nodes,left);
    ssx3_action_node_release(&p->nodes,right);
    return NULL;
   }
   parent->kind=token-6;parent->value.child[0]=left;parent->value.child[1]=right;
   left=parent;
  }
 }
 return left;
}

/* 200690 keeps a pointer to its first literal even after inserting an
 * operator node; later literals fold into that same owned node. */
struct ssx3_action_node *ssx3_action_parse_sum(struct ssx3_action_parser *p)
{
 struct ssx3_action_node *left=ssx3_action_parse_product(p),*literal,*right,*parent;
 if(!left)return NULL;
 literal=left->kind==4?left:NULL;
 while(p->lexer.token==20||p->lexer.token==21){
  unsigned subtract=p->lexer.token==21;
  if(!advance(p)){ssx3_action_node_release(&p->nodes,left);return NULL;}
  right=ssx3_action_parse_product(p);
  if(!right){ssx3_action_node_release(&p->nodes,left);return NULL;}
  if(right->kind==4&&literal){
   literal->value.constant=subtract?
    ssx3_native_original_sub_f32(literal->value.constant,right->value.constant):
    ssx3_native_original_add_f32(right->value.constant,literal->value.constant);
   ssx3_action_node_release(&p->nodes,right);
  }else{
   unsigned kind=subtract?15:14;
   if(right->kind==4){
    literal=right;
    if(subtract)right->value.constant=ssx3_native_original_negate_f32(right->value.constant);
    kind=14;
   }
   parent=ssx3_action_node_allocate(&p->nodes);
   if(!parent){
    p->native_error=ENOMEM;
    ssx3_action_node_release(&p->nodes,left);
    ssx3_action_node_release(&p->nodes,right);
    return NULL;
   }
   parent->kind=kind;parent->value.child[0]=left;parent->value.child[1]=right;
   left=parent;
  }
 }
 return left;
}

/* 2002C0 folds subsequent numeric factors into the first literal node;
 * division by a newly encountered literal is stored as its reciprocal. */
struct ssx3_action_node *ssx3_action_parse_product(struct ssx3_action_parser *p)
{
 struct ssx3_action_node *left=ssx3_action_parse_primary(p),*literal,*right,*parent;
 if(!left)return NULL;
 literal=left->kind==4?left:NULL;
 while(p->lexer.token==22||p->lexer.token==23){
  unsigned divide=p->lexer.token==23;
  if(!advance(p)){ssx3_action_node_release(&p->nodes,left);return NULL;}
  right=ssx3_action_parse_primary(p);
  if(!right){ssx3_action_node_release(&p->nodes,left);return NULL;}
  if(right->kind==4&&literal){
   literal->value.constant=divide?
    ssx3_native_original_div_f32(literal->value.constant,right->value.constant):
    ssx3_native_original_mul_f32(right->value.constant,literal->value.constant);
   ssx3_action_node_release(&p->nodes,right);
  }else{
   unsigned kind=divide?17:16;
   if(right->kind==4){
    literal=right;
    if(divide)right->value.constant=ssx3_native_original_div_f32(1.0f,right->value.constant);
    kind=16;
   }
   parent=ssx3_action_node_allocate(&p->nodes);
   if(!parent){
    p->native_error=ENOMEM;
    ssx3_action_node_release(&p->nodes,left);
    ssx3_action_node_release(&p->nodes,right);
    return NULL;
   }
   parent->kind=kind;parent->value.child[0]=left;parent->value.child[1]=right;
   left=parent;
  }
 }
 return left;
}

static int same_name(const char *a,const char *b)
{
 while(*a&&*b){
  unsigned char x=(unsigned char)*a++,y=(unsigned char)*b++;
  if(x>='A'&&x<='Z')x+=(unsigned char)('a'-'A');
  if(y>='A'&&y<='Z')y+=(unsigned char)('a'-'A');
  if(x!=y)return 0;
 }
 return *a==*b;
}
static unsigned property_name(const char *name)
{
 static const char *const names[]={"value","held","pressed","released","repeat"};
 for(unsigned i=0;i<5;i++)if(same_name(name,names[i]))return i;
 return 6;
}
static struct ssx3_action_node *allocate_node(struct ssx3_action_parser *p)
{
 struct ssx3_action_node *n=ssx3_action_node_allocate(&p->nodes);
 if(!n)p->native_error=ENOMEM;
 return n;
}
static int parse_property(struct ssx3_action_parser *p,unsigned *property)
{
 *property=5;
 if(p->lexer.token!=4)return 1;
 if(!advance(p))return 0;
 if(p->lexer.token!=2){p->lexer.had_error=1;return 0;}
 *property=property_name(p->lexer.spelling);
 if(*property==6){p->lexer.had_error=1;return 0;}
 return advance(p);
}
/* 1FE6A0 / 200D60: argument parsing and literal folding precede node
 * construction. There is no evaluation of a nonconstant argument here. */
static struct ssx3_action_node *parse_builtin(struct ssx3_action_parser *p,unsigned kind)
{
 struct ssx3_action_node *a=NULL,*b=NULL,*n;
 if(p->lexer.token!=9){p->lexer.had_error=1;return NULL;}
 if(!advance(p))return NULL;
 a=ssx3_action_parse_expression(p);
 if(!a)return NULL;
 if(kind<=23){
  if(p->lexer.token!=8){p->lexer.had_error=1;goto fail;}
  if(!advance(p))goto fail;
  b=ssx3_action_parse_expression(p);
  if(!b)goto fail;
 }
 if(p->lexer.token!=10){p->lexer.had_error=1;goto fail;}
 if(!advance(p))goto fail;
 if(a->kind==4&&(!b||b->kind==4)){
  float value=a->value.constant;
  if(kind==20||kind==21){
   enum ssx3_numeric_order o=ssx3_native_original_compare_f32(value,b->value.constant);
   if(kind==20?o!=SSX3_NUM_GREATER:o!=SSX3_NUM_LESS)value=b->value.constant;
  }else if(kind==22){
   float logarithm=ssx3_action_log(value),out;
   double argument=ssx3_native_pc24_mul_pair_extended(logarithm,b->value.constant);
   int error=0;
   if(!ssx3_native_original_game_exp_f64(argument,&out,&error)){p->native_error=error?error:ENOTSUP;goto fail;}
   value=ssx3_native_original_load_store_f32(out);
  }else if(kind==23)value=ssx3_action_atan2(value,b->value.constant);
  else if(kind==24)value=ssx3_action_atan(value);
  else if(kind==25)value=ssx3_action_sin(value);
  else if(kind==26)value=ssx3_action_cos(value);
  else if(kind==27){
   float out;int error=0;
   if(!ssx3_native_original_game_exp_f64(ssx3_native_pc24_load_extended(value),&out,&error)){p->native_error=error?error:ENOTSUP;goto fail;}
   value=ssx3_native_original_load_store_f32(out);
  }else if(kind==28)value=ssx3_action_log(value);
  else if(kind==29)value=ssx3_action_floor(value);
  else if(kind==30)value=ssx3_action_ceil(value);
  else if(kind==31){uint32_t bits;memcpy(&bits,&value,4);bits&=0x7fffffffu;memcpy(&value,&bits,4);}
  else if(kind==32)value=ssx3_action_sqrt(value);
  else if(kind==33)value=ssx3_action_wrap_angle(value);
  a->value.constant=value;
  if(b)ssx3_action_node_release(&p->nodes,b);
  return a;
 }
 n=allocate_node(p);
 if(!n)goto fail;
 n->kind=kind;n->value.child[0]=a;
 if(b)n->value.child[1]=b;
 return n;
fail:
 ssx3_action_node_release(&p->nodes,a);
 ssx3_action_node_release(&p->nodes,b);
 return NULL;
}
struct ssx3_action_node *ssx3_action_parse_primary(struct ssx3_action_parser *p)
{
 struct ssx3_action_node *n,*child;uint32_t token=p->lexer.token;
 while(token==20){if(!advance(p))return NULL;token=p->lexer.token;}
 if(token==2){
  int32_t id=ssx3_action_builtin_button(p->lexer.spelling);
  if(id>=0){
   unsigned property;
   if(!advance(p)||!parse_property(p,&property))return NULL;
   n=allocate_node(p);if(!n)return NULL;
   n->kind=2;n->value.control.index=(uint32_t)id;n->value.control.property=property;return n;
  }
  id=ssx3_action_builtin_argument(p->lexer.spelling);
  if(id>=0){
   if(!advance(p))return NULL;
   n=allocate_node(p);if(!n)return NULL;
   n->kind=3;n->value.symbol=(uint32_t)id;return n;
  }
  struct ssx3_action_symbol *symbol=NULL;
  for(unsigned i=0;i<p->symbol_count;i++)if(same_name(p->symbols[i].name,p->lexer.spelling)){symbol=&p->symbols[i];break;}
  if(!symbol){p->lexer.had_error=1;return NULL;}
  if(!advance(p))return NULL;
  if(symbol==p->current_symbol){p->lexer.had_error=1;return NULL;}
  unsigned property;
  if(!parse_property(p,&property))return NULL;
  n=allocate_node(p);if(!n)return NULL;
  if(symbol->expression->kind==4){n->kind=4;memcpy(&n->value.constant,&symbol->expression->value.constant,sizeof(float));}
  else{n->kind=1;n->value.reference.symbol=symbol;n->value.reference.property=property;}
  return n;
 }
 if(token==11){
  float value=p->lexer.number;
  n=allocate_node(p);if(!n)return NULL;
  n->kind=4;n->value.constant=value;
  if(!advance(p)){ssx3_action_node_release(&p->nodes,n);return NULL;}
  return n;
 }
 if(token==21||token==24){
  if(!advance(p))return NULL;
  child=ssx3_action_parse_primary(p);if(!child)return NULL;
  if(child->kind==4){
   child->value.constant=token==21?ssx3_native_original_negate_f32(child->value.constant):
    (ssx3_native_float_equal(child->value.constant,0.0f)?1.0f:0.0f);
   return child;
  }
  n=allocate_node(p);if(!n){ssx3_action_node_release(&p->nodes,child);return NULL;}
  n->kind=token==21?18:19;n->value.child[0]=child;return n;
 }
 if(token==9){
  if(!advance(p))return NULL;
  child=ssx3_action_parse_expression(p);
  if(p->lexer.token!=10){p->lexer.had_error=1;ssx3_action_node_release(&p->nodes,child);return NULL;}
  if(!advance(p)){ssx3_action_node_release(&p->nodes,child);return NULL;}
  return child;
 }
 if(token>=25&&token<=38){
  if(!advance(p))return NULL;
  return parse_builtin(p,token-5);
 }
 p->lexer.had_error=1;return NULL;
}

/* 201070 / 200F40: definitions are made visible only after their terminating
 * semicolon. Error recovery consumes through the next semicolon or EOF. */
int ssx3_action_parse_program(struct ssx3_action_parser *p)
{
 if(!advance(p))return 0;
 while(p->lexer.token){
  struct ssx3_action_symbol *entry=NULL;
  int invalid=p->lexer.token!=2;
  if(!invalid){
   invalid=ssx3_action_builtin_button(p->lexer.spelling)>=0||
           ssx3_action_builtin_argument(p->lexer.spelling)>=0;
   for(unsigned i=0;!invalid&&i<p->symbol_count;i++)
    if(same_name(p->symbols[i].name,p->lexer.spelling))invalid=1;
  }
  if(!invalid){
   if(p->symbol_count==512){p->native_error=EOVERFLOW;return 0;}
   entry=&p->symbols[p->symbol_count];
   memcpy(entry->name,p->lexer.spelling,sizeof entry->name);
   p->current_symbol=entry;
   if(!advance(p))return 0;
   if(p->lexer.token!=3)invalid=1;
   else{
    if(!advance(p))return 0;
    entry->expression=ssx3_action_parse_expression(p);
    if(p->native_error)return 0;
    if(!entry->expression||p->lexer.token!=5)invalid=1;
   }
  }
  if(invalid){
   p->lexer.had_error=1;
   while(p->lexer.token&&p->lexer.token!=5)if(!advance(p))return 0;
   if(!advance(p))return 0;
   continue;
  }
  if(!advance(p))return 0;
  p->symbol_count++;
 }
 return !p->lexer.had_error;
}
