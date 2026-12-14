#ifndef SSX3_NATIVE_PLAYER_MANAGER_COUNTDOWN_H
#define SSX3_NATIVE_PLAYER_MANAGER_COUNTDOWN_H
struct ssx3_player_manager;
int ssx3_player_manager_timed_phase(const struct ssx3_player_manager *);
int ssx3_player_manager_timed_roster(const struct ssx3_player_manager *,int);
int ssx3_player_manager_timed_race(const struct ssx3_player_manager *,int);
/* 15610/15620: real Manager state4 entry and per-dispatch callback.
 * The actual 15440 Manager transition/update caller owns their invocation;
 * neither function advances a frame or claims the enclosing Manager update. */
int ssx3_player_manager_countdown_enter(struct ssx3_player_manager *);
int ssx3_player_manager_countdown_update(struct ssx3_player_manager *);
/* Bounded 15440 dispatch for an actual Manager frame: state 3 -> 4 or
 * already in 4. This is a component of 11E90, not a frame driver. */
int ssx3_player_manager_dispatch_countdown(struct ssx3_player_manager *);
int ssx3_player_manager_dispatch_state(struct ssx3_player_manager *);
#endif
