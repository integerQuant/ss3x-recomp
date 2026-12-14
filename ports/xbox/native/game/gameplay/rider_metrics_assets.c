#include "gameplay/rider_metrics_assets.h"
#include "gameplay/rider_metrics.h"
#include <errno.h>
#include <string.h>
#include "gameplay/rider_metrics_authored.inc"
const struct ssx3_rider_metrics_assets *ssx3_rider_metrics_authored_assets(void)
{return &authored;}
void ssx3_rider_metrics_assets_initialize(struct ssx3_rider_metrics_assets *out)
{*out=authored;}
int ssx3_rider_metrics_format_trick(const struct ssx3_rider_metrics_assets *a,
 const struct ssx3_rider_trick_code *code,char *out,size_t capacity)
{
 if(!a||!code||!out)return EINVAL;
 uint32_t x=code->first,y=code->second;
 unsigned indexes[17]={x&7u,(x>>3)&15u,(x>>7)&7u,(x>>10)&3u,(x>>12)&15u,(x>>16)&7u,(x>>19)&7u,(x>>22)&63u,x>>28,(y>>3)&127u,(y>>10)&1u,(y>>11)&127u,y&7u,(y>>18)&3u,(y>>20)&15u,(y>>24)&7u,y>>27};
 const char *parts[17];size_t sizes[17],used=0;
 for(unsigned i=0;i<17;i++){
  parts[i]=a->parts[i][indexes[i]];if(!parts[i])return EINVAL;
  sizes[i]=strlen(parts[i]);if(sizes[i]>=capacity-used)return EOVERFLOW;
  used+=sizes[i];
 }
 used=0;for(unsigned i=0;i<17;i++){memcpy(out+used,parts[i],sizes[i]);used+=sizes[i];}
 out[used]=0;return 0;
}
