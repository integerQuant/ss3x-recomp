#include "scripts/actions/operators.h"

uint32_t ssx3_action_operator_token(const unsigned char *text,size_t size,size_t *consumed)
{
 if(!text||!size||!consumed)return 0;
 unsigned char c=text[0],next=size>1?text[1]:0;uint32_t token;
 size_t count=1;
 switch(c){
 case '!':if(next=='='){token=0x13;count=2;}else token=0x18;break;
 case '+':if(next=='+'){token=1;count=2;}else token=0x14;break;
 /* The original checks the next byte for '+' here, not another '-'. */
 case '-':if(next=='+'){token=1;count=2;}else token=0x15;break;
 case '.':token=4;break;
 case '*':token=0x16;break;
 case '/':token=0x17;break;
 case '=':if(next=='='){token=0x12;count=2;}else token=3;break;
 case '<':if(next=='='){token=0x11;count=2;}else token=0x10;break;
 case '>':if(next=='='){token=0x0f;count=2;}else token=0x0e;break;
 case '&':if(next=='&'){token=0x0d;count=2;}else token=1;break;
 case '|':if(next=='|'){token=0x0c;count=2;}else token=1;break;
 case '(':token=9;break;
 case ')':token=10;break;
 case ',':token=8;break;
 case '?':token=6;break;
 case ';':token=5;break;
 case ':':token=7;break;
 default:return 0;
 }
 *consumed=count;return token;
}
