#include "gameplay/gameplay_sound_view.h"
#include "gameplay/gameplay_owner.h"
#include "replay/replay_owner.h"
#include <errno.h>
/* GameModule owns +28. This is an operation-scoped borrow, not a parallel
 * process publication; actual Player borrows keep the GameModule alive. */
int ssx3_native_gameplay_replay(const struct ssx3_native_gameplay_state *owner,
 struct ssx3_native_replay **out)
{
 if(!owner||!owner->constructed||!out)return EINVAL;
 if(owner->replay&&!owner->replay->constructed)return EINVAL;
 *out=owner->replay;return 0;
}
