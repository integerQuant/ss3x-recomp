#include "frontend/lodge/brag_values.h"
#include <string.h>
/* 9B2F0 reverses the player for kinds 0,1,2,7. */
int32_t ssx3_fe_brag_value_get(const struct ssx3_frontend_rules *v,unsigned player,unsigned kind)
{
 if(!v||player>1||kind>7)return -1;
 const struct ssx3_frontend_rule_player *self=&v->player[player],*other=&v->player[player?0:1];uint32_t bits;
 switch(kind){
 case 0:bits=other->word8;break;case 1:bits=(other->flags>>3)&1u;break;
 case 2:bits=other->flags&1u;break;case 3:bits=(self->flags>>4)&1u;break;
 case 4:bits=(self->flags>>5)&1u;break;case 5:bits=(self->flags>>1)&1u;break;
 case 6:bits=(self->flags>>2)&1u;break;default:bits=other->word4;break;
 }
 int32_t value;memcpy(&value,&bits,sizeof value);return value;
}
void ssx3_fe_brag_value_set(struct ssx3_frontend_rules *v,unsigned player,unsigned kind,uint32_t value)
{
 if(!v||player>1||kind>7)return;
 struct ssx3_frontend_rule_player *self=&v->player[player],*other=&v->player[player?0:1],*target;unsigned shift;
 switch(kind){
 case 0:other->word8=value;return;case 7:other->word4=value;return;
 case 1:target=other;shift=3;break;case 2:target=other;shift=0;break;
 case 3:target=self;shift=4;break;case 4:target=self;shift=5;break;
 case 5:target=self;shift=1;break;default:target=self;shift=2;break;
 }
 uint32_t mask=UINT32_C(1)<<shift;target->flags=(target->flags&~mask)|((value<<shift)&mask);
}
void ssx3_fe_brag_values_reset(struct ssx3_frontend_rules *v)
{ssx3_frontend_rules_clear(v);}
