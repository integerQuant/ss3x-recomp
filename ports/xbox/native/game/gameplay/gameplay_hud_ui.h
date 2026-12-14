#ifndef SSX3_NATIVE_GAMEPLAY_HUD_UI_H
#define SSX3_NATIVE_GAMEPLAY_HUD_UI_H
#include "gameplay/hud_notice.h"
#include "frontend/ui_textures.h"
#include "frontend/ui_sound_owner.h"
struct ssx3_native_gameplay_state;struct ssx3_native_ui_input;
/* Owned by the actual gameplay state; process, renderer and locale outlive it. */
struct ssx3_gameplay_hud_ui {
 struct ssx3_native_gameplay_state *game;
 struct ssx3_ui_textures textures;
 struct ssx3_native_ui_input *input;
 struct ssx3_native_ui_sound_owner *sound;
 struct ssx3_hud_notice_owner hud;
};
/* CD06F..CD182. The original GameModule loading/frame guards must admit this
 * call. On failure this owner retains real partial allocations for close. */
int ssx3_gameplay_hud_ui_open(struct ssx3_gameplay_hud_ui *,struct ssx3_native_gameplay_state *,const struct ssx3_game_configuration *);
/* C7E00(2): real selection stores and the category-4 no-screen branch.
 * Screen construction branches explicitly refuse until their concrete
 * C4BE0 context and callbacks are implemented. A refusal is terminal for
 * its enclosing state entry because Source stores may already have run. */
struct ssx3_ui_context;struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_hud_select_state2(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_hud_select_state2_context(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_hud_retire_selected_context_continue(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *,struct ssx3_sound_cancel_outcome *);
/* CC68F/1A78A0, after real producers and queued draw consumers have joined. */
int ssx3_gameplay_hud_ui_close(struct ssx3_gameplay_hud_ui *);
#endif
