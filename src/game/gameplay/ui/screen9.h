#ifndef SSX3_NATIVE_GAMEPLAY_SCREEN9_H
#define SSX3_NATIVE_GAMEPLAY_SCREEN9_H
struct ssx3_native_gameplay_state;
struct ssx3_game_mode_selection;
struct ssx3_player_manager;
struct ssx3_final_standings_layout {int rows,head_to_head;};
int ssx3_gameplay_final_standings_layout(const struct ssx3_game_mode_selection *,const struct ssx3_player_manager *,struct ssx3_final_standings_layout *);
struct ssx3_ui_context;
int ssx3_gameplay_context_pause_allowed(struct ssx3_ui_context *,int *,int *);
/* C4BE0(9) allocates and registers a derived context; activation is the
 * later real UI actor callback, not part of this constructor. */
int ssx3_gameplay_screen10_is_context(const struct ssx3_native_gameplay_state *,const struct ssx3_ui_context *);
struct ssx3_replay_timed_state;
int ssx3_gameplay_results_request_exit(struct ssx3_native_gameplay_state *,struct ssx3_replay_timed_state **);
int ssx3_gameplay_results_kind(struct ssx3_native_gameplay_state *,int records,int awards,unsigned *);
int ssx3_gameplay_results_register_context(struct ssx3_native_gameplay_state *,unsigned,struct ssx3_ui_context **);
int ssx3_gameplay_screen10_register_context(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_screen9_register(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_screen21_register_context(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_screen20_register_context(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_screen8_register_context(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_screen9_register_context(struct ssx3_native_gameplay_state *,struct ssx3_ui_context **);
int ssx3_gameplay_screen9_retire_context(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *);
/* CBE60: one call per real GameModule frame after real UI work. */
int ssx3_gameplay_hud_ready_tick(struct ssx3_native_gameplay_state *);
int ssx3_gameplay_hud_ready_pending(struct ssx3_native_gameplay_state *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_hud_ready_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_gameplay_controller_request(struct ssx3_native_gameplay_state *,int force,int *requested);
int ssx3_gameplay_hud_transition_tick(struct ssx3_native_gameplay_state *);
/* C64C9: supplied by the real current state owner, not a HUD-owned flag. */
int ssx3_gameplay_state_signal_current_ready(struct ssx3_native_gameplay_state *);
/* Close all screen9 contexts in the actual engine list. Refuses other owners. */
int ssx3_gameplay_screen9_close_all(struct ssx3_native_gameplay_state *);
struct ssx3_sound_cancel_outcome;
int ssx3_gameplay_screen9_retire_context_continue(struct ssx3_native_gameplay_state *,struct ssx3_ui_context *,struct ssx3_sound_cancel_outcome *);
#endif
