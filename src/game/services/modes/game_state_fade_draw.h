#ifndef SSX3_NATIVE_GAME_STATE_FADE_DRAW_H
#define SSX3_NATIVE_GAME_STATE_FADE_DRAW_H
#include "services/modes/game_state_fade.h"
struct ssx3_renderer;struct ssx3_command_banks;
struct ssx3_native_view_matrix_stack;
/*D7550: Source owns the actual state/renderer/view/banks.opaque receives
 * the original alpha predicate, never a presentation/GPU completion. The
 * original updates camera/view here but restores only its draw-state scope. */
int ssx3_native_game_state_fade_draw(struct ssx3_native_game_state_fade *,
 struct ssx3_renderer *,struct ssx3_command_banks *,
 struct ssx3_native_view_matrix_stack *,int *opaque,int *native_error);
#endif
