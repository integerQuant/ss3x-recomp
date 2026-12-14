#include "services/modes/game_result.h"
#include <string.h>
void ssx3_game_result_transfer_initialize(struct ssx3_game_result_transfer *transfer)
{
 memset(transfer,0,sizeof *transfer);
 for(unsigned i=0;i<2;i++) {
  transfer->leaderboard_rank[i]=-1;
  transfer->slots[i].ranking=-1;
 }
}
void ssx3_game_result_initialize(struct ssx3_game_result *result,int32_t live_score)
{
 memset(result,0,sizeof *result);
 result->best_trick_score=-1;result->total_score=live_score;
}
