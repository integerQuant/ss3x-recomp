#include "gameplay/gameplay_award_list.h"
#include "gameplay/rider_award_results.h"
#include <errno.h>
#include <string.h>

static int append(struct ssx3_gameplay_award_row *rows,size_t capacity,size_t *count,
 int32_t reward,int32_t kind,int32_t item)
{
 if(*count==SIZE_MAX)return EOVERFLOW;
 if(rows){if(*count>=capacity)return ENOSPC;rows[*count]=(struct ssx3_gameplay_award_row){reward,kind,item};}
 ++*count;return 0;
}

int ssx3_gameplay_award_list_collect(const struct ssx3_rider_award_results *r,uint32_t money,
 struct ssx3_gameplay_award_row *rows,size_t capacity,size_t *out)
{
 if(!r||!out||(!rows&&capacity))return EINVAL;
 static const unsigned spans[8]={8,0,32,48,120,104,0,32};
 unsigned cursor[8]={0};size_t count=0;int e,total=0;
 for(unsigned reward=0;reward<32;reward++)for(unsigned kind=0;kind<10;kind++)total+=(int8_t)r->counts[reward][kind];
 if(!total&&!money){*out=0;return 0;}
 if(money){e=append(rows,capacity,&count,-1,-1,0);if(e)return e;}
 for(unsigned reward=0;reward<32;reward++){
  int has_items=(int8_t)r->counts[reward][8]>9||(int8_t)r->counts[reward][9]>0;
  for(unsigned kind=0;kind<8;kind++)if((int8_t)r->counts[reward][kind]>0)has_items=1;
  if(!has_items)continue;
  e=append(rows,capacity,&count,(int32_t)reward,-1,0);if(e)return e;
  for(unsigned kind=0;kind<8;kind++){
   int n=(int8_t)r->counts[reward][kind];
   while(n>0){
    unsigned item=cursor[kind];
    while(item<spans[kind]&&!(r->category_bits[kind][item>>3]&(1u<<(item&7))))++item;
    if(item>=spans[kind])return ENODATA;
    cursor[kind]=item+1;
    e=append(rows,capacity,&count,(int32_t)reward,(int32_t)kind,(int32_t)item);if(e)return e;
    --n;
   }
  }
  int special=(int8_t)r->counts[reward][8];
  if(special>9){e=append(rows,capacity,&count,(int32_t)reward,8,special-10);if(e)return e;}
  if((int8_t)r->counts[reward][9]>0){
   e=append(rows,capacity,&count,(int32_t)reward,9,r->final_value);if(e)return e;
  }
 }
 *out=count;return 0;
}
