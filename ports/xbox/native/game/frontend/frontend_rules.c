#include "frontend/frontend_rules.h"
#include <string.h>
void ssx3_frontend_rules_clear(struct ssx3_frontend_rules *rules)
{if(rules)memset(rules,0,sizeof *rules);}
static void bit(uint32_t *word,unsigned shift,uint32_t value)
{uint32_t mask=UINT32_C(1)<<shift;*word=(*word&~mask)|((value<<shift)&mask);}
static int8_t signed_byte(uint8_t bits){int8_t value;memcpy(&value,&bits,1);return value;}
void ssx3_frontend_rules_set(struct ssx3_frontend_rules *rules,int32_t selector,uint32_t value)
{
 if(!rules)return;
 switch(selector){
 case 1:bit(&rules->flags,2,value);break;
 case 2:rules->value=value;break;
 case 3:bit(&rules->player[0].flags,3,value);break;
 case 4:bit(&rules->flags,0,value);break;
 case 5:bit(&rules->flags,3,value);break;
 case 6:bit(&rules->flags,4,value);break;
 case 7:bit(&rules->player[0].flags,4,value);break;
 case 8:bit(&rules->flags,1,value);break;
 case 9:bit(&rules->flags,5,value);break;
 case 10:bit(&rules->flags,6,value);break;
 case 11:bit(&rules->flags,7,value);break;
 case 12:bit(&rules->flags,8,value);break;
 case 13:bit(&rules->flags,9,value);break;
 case 14:bit(&rules->player[0].flags,5,value);break;
 default:break;
 }
}
uint32_t ssx3_frontend_rules_get(const struct ssx3_frontend_rules *rules,int32_t selector)
{
 if(!rules)return UINT32_MAX;
 switch(selector){
 case 1:return (rules->flags>>2)&1;case 2:return rules->value;
 case 3:return (rules->player[0].flags>>3)&1;case 4:return rules->flags&1;
 case 5:return (rules->flags>>3)&1;case 6:return (rules->flags>>4)&1;
 case 7:return (rules->player[0].flags>>4)&1;case 8:return (rules->flags>>1)&1;
 case 9:return (rules->flags>>5)&1;case 10:return (rules->flags>>6)&1;
 case 11:return (rules->flags>>7)&1;case 12:return (rules->flags>>8)&1;
 case 13:return (rules->flags>>9)&1;case 14:return (rules->player[0].flags>>5)&1;
 default:return UINT32_MAX;
 }
}
const uint8_t *ssx3_frontend_rules_rows(uint8_t event,unsigned *count)
{
 static const uint8_t full[]={0,1,2,3,4,5,6,7,8,9,14};
 static const uint8_t second[]={0,3,4,5,7,8,10,11,13,14};
 static const uint8_t short_rows[]={0,3,4,5,7,8,11,14};
 if(!count)return NULL;
 switch(event){
 case 0:case 4:*count=sizeof full;return full;
 case 1:*count=sizeof second;return second;
 case 2:case 3:case 5:*count=sizeof short_rows;return short_rows;
 default:*count=0;return NULL;
 }
}
const struct ssx3_frontend_rule_choice *ssx3_frontend_rule_choices(unsigned rule,unsigned *count)
{
 static const struct ssx3_frontend_rule_choice toggle[]={
  {"kT_CMNOff",0,1},{"kT_CMNOn",1,1}};
 static const struct ssx3_frontend_rule_choice headstart[]={
  {"10s",10,0},{"5s",5,0},{"3s",3,0},{"kT_CMNOff",0,1},
  {"-3s",UINT32_C(0xfffffffd),0},{"-5s",UINT32_C(0xfffffffb),0},
  {"-10s",UINT32_C(0xfffffff6),0}};
 if(!count)return NULL;
 if(rule==2){*count=sizeof headstart/sizeof *headstart;return headstart;}
 if(rule>=1&&rule<=14){*count=sizeof toggle/sizeof *toggle;return toggle;}
 *count=0;return NULL;
}
const char *ssx3_frontend_rule_title(unsigned rule)
{
 static const char *const titles[]={"kT_CMNContinue","kT_11SuperAI","kT_11HeadStart",
  "kT_11StartEventFullBoost","kT_OVRCMNUnlimBoost","kT_11NoBoost","kT_11KOBoostOnly",
  "kT_OVRCMNNoUberTrick","kT_OVRCMNNoUberRail","kT_11NoKnockdowns","kT_11Multipliers",
  "kT_OVRCMNNoPtIcons","kT_11PowerUps","kT_OVRCMNNoCheckpoints","kT_OVRCMNLeakAdren"};
 return rule<15?titles[rule]:NULL;
}
const char *ssx3_frontend_rule_help(unsigned rule)
{
 static const char *const help[]={"kT_OVRCMNContinueRules","kT_11HELPSuperAI","kT_11HELPAIHeadstart",
  "kT_11HELPStartFullBst","kT_11HELPUnlimBoost","kT_11HELPNoBoost","kT_11HELPKOBstOnly",
  "kT_11HELPNoUberTrick","kT_11HELPNoUberRail","kT_11HELPNoKO","kT_11HELPNoMult",
  "kT_11HELPNoPtIcon","kT_11HELPNoPowerUp","kT_11HELPNoCheckpoint","kT_11HELPLeakAdren"};
 return rule<15?help[rule]:NULL;
}
void ssx3_frontend_rules_dependencies(struct ssx3_frontend_rules *rules,int8_t disabled[14],unsigned selector,uint32_t value)
{
 static const uint16_t compatible[15]={0xffff,0x3fff,0x3fff,0x3fe7,0x1fcb,0x1fd3,0x3ee7,0x3fff,0x3fff,0x3fdf,0x3fff,0x3fff,0x3fff,0x3fff,0x3fe7};
 if(!rules||!disabled||selector>=15)return;
 for(unsigned rule=1;rule<15;rule++)if(!(compatible[selector]&(1u<<(rule-1)))){
  uint8_t n=(uint8_t)disabled[rule-1];
  if(value){disabled[rule-1]=signed_byte((uint8_t)(n+1));ssx3_frontend_rules_set(rules,(int32_t)rule,0);}
  else {int8_t next=signed_byte((uint8_t)(n-1));disabled[rule-1]=next<1?0:next;}
 }
}
