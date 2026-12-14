#include "frontend/first_state_owner.h"
#include <errno.h>

struct ssx3_native_game_state_result ssx3_native_first_state_ready(struct ssx3_native_game_state *base)
{
 struct ssx3_native_first_state *s=(struct ssx3_native_first_state *)base;
 struct ssx3_native_game_state_result result={0,0,0};
 if(!ssx3_native_game_state_fade_request_stop(&s->fade))return result;
 if(s->movie){
  int error=0;
  if(!ssx3_native_movie_close(&s->movie,&error)){result.native_error=error?error:EIO;return result;}
  /* A child may have retired while reporting its real first failure. The
   * source stores and preference close still follow the consumed owner. */
  if(error)result.native_error=error;
 }
 s->movie_pending=0;
 *s->process->movie_requests=0;
 s->movie_update_suppressed=0;
 if(!ssx3_native_first_state_preferences_close(s)){if(!result.native_error)result.native_error=EIO;return result;}
 result.value=1;
 return result;
}
