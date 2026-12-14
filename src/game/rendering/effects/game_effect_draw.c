#include "rendering/effects/game_effect_draw.h"
#include "rendering/effects/game_effect_buckets.h"
#include <errno.h>
int ssx3_game_effect_draw_six(struct ssx3_game_effect_buckets *registry,const struct ssx3_game_effect_draw_context *context)
{
 if(!registry||!context)return EINVAL;
 static const int32_t order[6]={1,5,6,2,3,4};
 for(unsigned i=0;i<6;i++){int e=ssx3_game_effect_bucket_draw(registry,order[i],context);if(e)return e;}
 return 0;
}
