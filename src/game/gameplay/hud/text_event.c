#include "gameplay/hud/notice.h"
#include <errno.h>
#include <stdint.h>
int ssx3_hud_notice_text_event(struct ssx3_hud_notice *h,uint32_t event,
 const uint16_t *text,size_t units)
{
 if(!h)return EINVAL;
 unsigned slot;if(event==12)slot=0;else if(event==14)slot=1;else return ENOTSUP;
 h->hud_flags|=slot?UINT32_C(0x40000):UINT32_C(0x20000);
 if(!slot)h->source_a44=0.0f;
 h->text_ready[slot]=0;
 if(!text||!units)return ENODATA;
 uint16_t *out=slot?h->source_a48:h->source_944;
 for(size_t i=0;i<128;i++){
  if(i>=units)return ENODATA;
  uint16_t value=text[i];out[i]=value;
  if(!value){h->text_ready[slot]=1;return 0;}
 }
 return EOVERFLOW;
}
