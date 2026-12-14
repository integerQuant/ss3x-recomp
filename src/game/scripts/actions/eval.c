#include "scripts/actions/map.h"
#include "scripts/actions/control.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include <string.h>

/* The compiler/loader must establish all temporary definitions, nonzero
 * constant slots, branch targets, and controller indices before publication. */
static int operand(const struct ssx3_native_game_controls *controls,const float slots[64],
                   uint16_t code,float *value)
{
 if(code<64){*value=slots[code];return 1;}
 if(code==64){*value=0.0f;return 1;}
 if(code<96)return 0; /* Original local constant slots still unqualified. */
 if(code>=0x3fcu){*value=0.0f;return 1;}
 unsigned n=code-96;
 *value=ssx3_action_control_value(controls,n/6,(enum ssx3_action_control_property)(n%6),SSX3_ACTION_CONTROL_VALUE);
 return 1;
}

int ssx3_native_action_value(const struct ssx3_native_action_map *map,
 const struct ssx3_native_game_controls *controls,uint32_t action,float *value)
{
 if(!map||!controls||!value||action>=SSX3_GAME_ACTION_COUNT||!map->actions[action])return 0;
 const struct ssx3_action_instruction *pc=map->actions[action];
 float slots[64];
 for(;;){
  const struct ssx3_action_instruction *ins=pc++;
  float a,b;enum ssx3_numeric_order order;
  switch(ins->opcode){
  case 0:slots[ins->destination]=ins->immediate;break;
  case 1:if(!operand(controls,slots,ins->left,&a))return 0;slots[ins->destination]=ssx3_native_original_load_store_f32(a);break;
  case 2:if(!operand(controls,slots,ins->left,&a))return 0;if(ssx3_native_float_equal(a,0.0f))pc=ins->target;break;
  case 3:pc=ins->target;break;
  case 4:case 5:{
   if(!operand(controls,slots,ins->left,&a))return 0;
   int left=!ssx3_native_float_equal(a,0.0f),result=left;
   if((ins->opcode==4&&!left)||(ins->opcode==5&&left)){
    if(!operand(controls,slots,ins->right,&b))return 0;
    result=!ssx3_native_float_equal(b,0.0f);
   }
   slots[ins->destination]=(float)result;break;
  }
  case 6:case 7:case 8:case 9:
   if(!operand(controls,slots,ins->left,&a))return 0;
   a=ssx3_native_original_load_store_f32(a);
   if(!operand(controls,slots,ins->right,&b))return 0;
   order=ssx3_native_original_compare_f32(b,a);
   if(ins->opcode==6)slots[ins->destination]=(float)(order==SSX3_NUM_LESS);
   else if(ins->opcode==7)slots[ins->destination]=(float)(order==SSX3_NUM_LESS||order==SSX3_NUM_EQUAL);
   else if(ins->opcode==8)slots[ins->destination]=(float)(order==SSX3_NUM_GREATER);
   else slots[ins->destination]=(float)(order==SSX3_NUM_GREATER||order==SSX3_NUM_EQUAL);
   break;
  case 10:case 11:
   if(!operand(controls,slots,ins->left,&a))return 0;
   a=ssx3_native_original_load_store_f32(a);
   if(!operand(controls,slots,ins->right,&b))return 0;
   slots[ins->destination]=(float)(ssx3_native_float_equal(a,b)==(ins->opcode==10));break;
  case 12:case 13:case 14:case 15:
   if(!operand(controls,slots,ins->left,&a))return 0;
   a=ssx3_native_original_load_store_f32(a);
   if(!operand(controls,slots,ins->right,&b))return 0;
   if(ins->opcode==12)slots[ins->destination]=ssx3_native_original_add_f32(b,a);
   else if(ins->opcode==13)slots[ins->destination]=ssx3_native_original_sub_f32(a,b);
   else if(ins->opcode==14)slots[ins->destination]=ssx3_native_original_mul_f32(b,a);
   else slots[ins->destination]=ssx3_native_original_div_f32(a,b);
   break;
  case 16:case 17:{
   if(!operand(controls,slots,ins->left,&a))return 0;
   a=ssx3_native_original_load_store_f32(a);
   if(!operand(controls,slots,ins->right,&b))return 0;
   order=ssx3_native_original_compare_f32(b,a);
   int first=ins->opcode==16?(order==SSX3_NUM_LESS):(order==SSX3_NUM_GREATER);
   if(!operand(controls,slots,first?ins->left:ins->right,&a))return 0;
   slots[ins->destination]=ssx3_native_original_load_store_f32(a);break;
  }
  case 18:{
   /* 1FFDAE loads and stores the exponent before evaluating the base. */
   if(!operand(controls,slots,ins->right,&b))return 0;
   b=ssx3_native_original_load_store_f32(b);
   if(!operand(controls,slots,ins->left,&a))return 0;
   a=ssx3_native_original_load_store_f32(a);
   float logarithm=ssx3_action_log(a);
   double argument=ssx3_native_pc24_mul_pair_extended(logarithm,b);
   int error=0;
   if(!ssx3_native_original_game_exp_f64(argument,&slots[ins->destination],&error))return 0;
   break;
  }
  case 19:
   /* Original evaluates and stores the right operand first. */
   if(!operand(controls,slots,ins->right,&b))return 0;
   b=ssx3_native_original_load_store_f32(b);
   if(!operand(controls,slots,ins->left,&a))return 0;
   a=ssx3_native_original_load_store_f32(a);
   slots[ins->destination]=ssx3_action_atan2(a,b);break;
  case 20:case 21:case 22:case 24:case 25:case 26:case 28:
   if(!operand(controls,slots,ins->left,&a))return 0;
   a=ssx3_native_original_load_store_f32(a);
   if(ins->opcode==20)slots[ins->destination]=ssx3_action_atan(a);
   else if(ins->opcode==21)slots[ins->destination]=ssx3_action_sin(a);
   else if(ins->opcode==22)slots[ins->destination]=ssx3_action_cos(a);
   else if(ins->opcode==24)slots[ins->destination]=ssx3_action_log(a);
   else if(ins->opcode==25)slots[ins->destination]=ssx3_action_floor(a);
   else if(ins->opcode==26)slots[ins->destination]=ssx3_action_ceil(a);
   else slots[ins->destination]=ssx3_action_sqrt(a);
   break;
  case 23:{
   if(!operand(controls,slots,ins->left,&a))return 0;
   a=ssx3_native_original_load_store_f32(a);
   double argument=ssx3_native_pc24_load_extended(a);
   int error=0;float result;
   if(!ssx3_native_original_game_exp_f64(argument,&result,&error))return 0;
   /* 1FFF21 reloads the stored result before its destination store. */
   slots[ins->destination]=ssx3_native_original_load_store_f32(result);
   break;
  }
  case 27:{
   if(!operand(controls,slots,ins->left,&a))return 0;
   a=ssx3_native_original_load_store_f32(a);uint32_t bits;memcpy(&bits,&a,sizeof bits);
   bits&=0x7fffffffu;memcpy(&slots[ins->destination],&bits,sizeof bits);break;
  }
  case 29:if(!operand(controls,slots,ins->left,&a))return 0;
   a=ssx3_native_original_load_store_f32(a);
   slots[ins->destination]=ssx3_action_wrap_angle(a);break;
  case 30:if(!operand(controls,slots,ins->left,&a))return 0;slots[ins->destination]=ssx3_native_original_negate_f32(a);break;
  case 31:if(!operand(controls,slots,ins->left,&a))return 0;slots[ins->destination]=(float)ssx3_native_float_equal(a,0.0f);break;
  case 32:*value=ssx3_native_original_load_store_f32(slots[0]);return 1;
  default:if(ins->opcode<=32)return 0;break; /* Source skips unknown opcodes. */
  }
 }
}

/* 1FCC30/1FD130 shares the actual evaluation with 1FCBD0/1FD0E0, then
 * applies the source quiet comparison. Numeric callers retain the value. */
int ssx3_native_action_test(const struct ssx3_native_action_map *map,
 const struct ssx3_native_game_controls *controls,uint32_t action,int *nonzero)
{
 if(!nonzero)return 0;
 float value;
 if(!ssx3_native_action_value(map,controls,action,&value))return 0;
 *nonzero=!ssx3_native_float_equal(value,0.0f);
 return 1;
}
