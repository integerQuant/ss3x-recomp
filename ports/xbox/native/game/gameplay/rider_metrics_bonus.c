#include "gameplay/rider_metrics_bonus.h"
#include "gameplay/rider_metrics.h"
#include "gameplay/rider_metrics_assets.h"
#include <stddef.h>
int32_t ssx3_rider_metrics_match_bonus(const struct ssx3_rider_metrics_assets *assets,struct ssx3_rider_trick_code *code)
{
 uint32_t a=code->first,b=code->second;
 uint8_t fields[7]={(a>>10)&3u,(a>>12)&15u,(a>>16)&7u,(a>>19)&7u,
                     a>>28,(b>>3)&127u,(b>>11)&127u};
 for(size_t i=0;i<24;i++){
  size_t j=0;while(j<7&&assets->bonuses[i].fields[j]==fields[j])++j;
  if(j==7){code->first=0;code->second=assets->bonuses[i].kind<<27;return assets->bonuses[i].score;}
 }
 return 0;
}
