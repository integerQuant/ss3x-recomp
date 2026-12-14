#include "frontend/lodge_attributes.h"
#include <errno.h>
#include <string.h>
/* 2F324C values selected by 4E1F0. The second word of each source record is
 * not read by this caller. Row order is the original 28CDE4 descriptor order. */
static const int32_t prices[12]={0,250,500,750,1000,1250,1500,1750,2000,2500,5000,250};
static int32_t wrap_add(int32_t a,int32_t b){uint32_t r=(uint32_t)a+(uint32_t)b;int32_t v;memcpy(&v,&r,4);return v;}
static int32_t wrap_sub(int32_t a,int32_t b){uint32_t r=(uint32_t)a-(uint32_t)b;int32_t v;memcpy(&v,&r,4);return v;}
int ssx3_lodge_attributes_price(const struct ssx3_lodge_attributes *s,unsigned row,int32_t *out,int *error)
{if(!error||!out)return 0;*error=0;if(!s||row>=7){*error=EINVAL;return 0;}int32_t index=s->tier[row]-1;
 if(index< -1||index>10){*error=ERANGE;return 0;}*out=prices[index+1];return 1;}
int ssx3_lodge_attributes_open(struct ssx3_lodge_attributes *s,const int32_t values[7],int32_t credit,int *error)
{
 if(!error)return 0;*error=0;if(!s||!values){*error=EINVAL;return 0;}
 memset(s,0,sizeof *s);s->credit=credit;
 for(unsigned i=0;i<7;i++){if(values[i]<-128||values[i]>127){*error=ERANGE;return 0;}s->original[i]=values[i];s->tier[i]=values[i]/5;}
 return 1;
}
int ssx3_lodge_attributes_step(struct ssx3_lodge_attributes *s,unsigned row,int action,int *accepted,int *error)
{
 if(!error||!accepted)return 0;*error=0;*accepted=0;
 if(!s||row>=7||(action!=-1&&action!=1)){*error=EINVAL;return 0;}
 if(action<0&&s->pending[row]<=0)return 1;
 int32_t index=s->tier[row]-1;
 /* Original reads this indexed table before its later tier guard. Refuse an
  * invalid native index instead of inventing an adjacent table value. */
 if(index< -1||index>10){*error=ERANGE;return 0;}
 int32_t price=prices[index+1];
 if(action>0){if(s->tier[row]>10||s->credit<wrap_add(s->cost,price))return 1;
  if(s->tier[row]*5+5<=wrap_add(s->original[row],s->pending[row])){*accepted=-1;return 1;}
  s->pending[row]++;s->cost=wrap_add(s->cost,price);
 }else{s->pending[row]--;s->cost=wrap_sub(s->cost,price);}
 *accepted=1;return 1;
}
