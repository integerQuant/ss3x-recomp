#include "scripts/actions/map.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static int supported(unsigned op)
{(void)op;return 1;}

/* Establish operand ownership at binding publication, not at each use. */
static int read_operand(uint16_t operand,uint64_t defined)
{
 if(operand<64)return (defined&(UINT64_C(1)<<operand))!=0;
 return operand==64||operand>=96;
}
static void merge(uint8_t *reached,uint64_t *incoming,size_t to,uint64_t defined)
{if(reached[to])incoming[to]&=defined;else{reached[to]=1;incoming[to]=defined;}}

void ssx3_native_action_close(struct ssx3_native_action_map *map)
{if(map){free(map->instructions);memset(map,0,sizeof *map);}}

int ssx3_native_action_decode(struct ssx3_native_action_map *map,const uint32_t *words,size_t count,
 const uint32_t offsets[SSX3_GAME_ACTION_COUNT])
{
 if(!map||map->instructions||!words||!count||!offsets||count>UINT32_MAX)return 0;
 size_t *positions=malloc(count*sizeof *positions);
 struct ssx3_action_instruction *instructions=calloc(count,sizeof *instructions);
 if(!positions||!instructions){free(positions);free(instructions);return 0;}
 for(size_t i=0;i<count;i++)positions[i]=SIZE_MAX;
 size_t n=0;
 for(size_t i=0;i<count;){
  uint32_t word=words[i];unsigned op=word&63u;
  if(!supported(op)){free(positions);free(instructions);return 0;}
  positions[i]=n;
  struct ssx3_action_instruction *ins=&instructions[n++];
  ins->opcode=(uint8_t)op;ins->destination=(uint8_t)((word>>6)&63u);
  ins->left=(uint16_t)((word>>12)&1023u);ins->right=(uint16_t)(word>>22);
  if(op==2)ins->left=(uint16_t)((word>>6)&1023u);
  if(op==0){if(i+1>=count){free(positions);free(instructions);return 0;}
   memcpy(&ins->immediate,&words[i+1],sizeof ins->immediate);i+=2;
  }else ++i;
 }
 for(size_t i=0;i<count;i++)if(positions[i]!=SIZE_MAX){
  struct ssx3_action_instruction *ins=&instructions[positions[i]];
  if(ins->opcode==2||ins->opcode==3){
   size_t target=i+1+(words[i]>>16);
   if(target>=count||positions[target]==SIZE_MAX){free(positions);free(instructions);return 0;}
   ins->target=&instructions[positions[target]];
  }
 }
 uint8_t *reached=calloc(n,1);uint64_t *incoming=calloc(n,sizeof *incoming);
 if(!reached||!incoming){free(reached);free(incoming);free(positions);free(instructions);return 0;}
 struct ssx3_native_action_map candidate={0};
 for(unsigned a=0;a<SSX3_GAME_ACTION_COUNT;a++)if(offsets[a]!=UINT32_MAX){
  if(offsets[a]>=count||positions[offsets[a]]==SIZE_MAX)goto invalid;
  size_t entry=positions[offsets[a]];candidate.actions[a]=instructions+entry;
  memset(reached,0,n);memset(incoming,0,n*sizeof *incoming);reached[entry]=1;
  for(size_t i=entry;i<n;i++)if(reached[i]){
   struct ssx3_action_instruction *ins=instructions+i;uint64_t defined=incoming[i];unsigned op=ins->opcode;
   if(op==32){if(!(defined&1u))goto invalid;continue;}
   if(op==2){if(!read_operand(ins->left,defined))goto invalid;}
   else if(op==1||(op>=20&&op<=31)){if(!read_operand(ins->left,defined))goto invalid;}
   else if(op>=4&&op<=19){if(!read_operand(ins->left,defined)||!read_operand(ins->right,defined))goto invalid;}
   if(op==0||op==1||(op>=4&&op<=31))defined|=UINT64_C(1)<<ins->destination;
   if(op==2||op==3){size_t target=(size_t)(ins->target-instructions);if(target<=i)goto invalid;merge(reached,incoming,target,defined);}
   if(op!=3){if(i+1>=n)goto invalid;merge(reached,incoming,i+1,defined);}
  }
 }
 candidate.instructions=instructions;candidate.instruction_count=n;*map=candidate;
 free(reached);free(incoming);free(positions);return 1;
invalid:
 free(reached);free(incoming);free(positions);free(instructions);return 0;
}
