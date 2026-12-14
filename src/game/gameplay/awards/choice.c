#include "gameplay/awards/choice.h"
#include "services/numeric/game_random.h"
#include <errno.h>
int ssx3_rider_award_choice(const uint8_t *owned,size_t bytes,int32_t total,struct ssx3_game_random *rng,int32_t *choice){
 if(!owned||!rng||!choice||total<0||(size_t)total>bytes*8)return EINVAL;
 int32_t available=0;for(int32_t i=0;i<total;i++)if(!(owned[(unsigned)i>>3]&(1u<<((unsigned)i&7))))++available;
 if(!available){*choice=-1;return 0;}
 uint32_t target=ssx3_game_random_next(rng)%(uint32_t)available;
 for(int32_t i=0;i<total;i++)if(!(owned[(unsigned)i>>3]&(1u<<((unsigned)i&7)))){
  if(target==0){*choice=i;return 0;}--target;
 }
 return EINVAL;
}
