#include "services/process/engine_tick.h"
#include "services/numeric/renderer_numeric.h"
#include <string.h>
/*205420 arithmetic/update body; the owning execution manager performs the
 * authenticated205472 Source-event tail after this body returns. */
int ssx3_native_engine_tick_advance(struct ssx3_native_engine_tick *engine)
{
 ++engine->count;
 int32_t previous=ssx3_float_to_game_int(engine->fraction);
 float sum=ssx3_native_original_add_f32(engine->step,engine->fraction);
 int32_t current=ssx3_float_to_game_int(sum);
 uint32_t count=(uint32_t)current-(uint32_t)previous;int32_t signed_count;memcpy(&signed_count,&count,sizeof count);
 engine->fraction=ssx3_native_original_sub_f32(sum,ssx3_native_original_i32_f32(signed_count));
 if(count)do{engine->ops->update(engine);if(engine->native_error)return 0;}while(--count);
 return 1;
}
