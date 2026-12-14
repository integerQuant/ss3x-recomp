#include "gameplay/metrics/score_detail.h"
#include "gameplay/metrics/metrics.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
int32_t ssx3_rider_metrics_multiplied_score(const struct ssx3_rider_metrics *m)
{
 double v=ssx3_native_pc24_mul_pair_extended(m->score_scale,m->trick.multiplier);
 v=ssx3_native_pc24_mul_extended(v,m->trick.score);
 v=ssx3_native_pc24_mul_extended(v,10000.0f);
 v=ssx3_native_pc24_add_memory_extended(v,5.0f);
 uint32_t bits=ssx3_native_pc24_integer_low_word(v);int32_t score;
 memcpy(&score,&bits,sizeof score);return score-score%10;
}
int32_t ssx3_rider_metrics_score_category(int32_t score)
{
 if(score<1000)return 0;if(score<2500)return 1;if(score<4000)return 2;
 if(score<7500)return 3;if(score<11500)return 4;return 5;
}
