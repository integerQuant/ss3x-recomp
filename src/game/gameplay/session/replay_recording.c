#include "gameplay/session/replay_recording.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course_input.h"
#include "player/manager/manager.h"
#include "replay/replay_owner.h"
#include <errno.h>
int ssx3_native_gameplay_initialize_replay_recording(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->replay||!g->players||!g->players->constructed)return EINVAL;
 if(!ssx3_native_gameplay_course_input_ready(g))return ENODATA;
 return ssx3_native_replay_initialize_recording(g->replay,g->players->human_count);
}
