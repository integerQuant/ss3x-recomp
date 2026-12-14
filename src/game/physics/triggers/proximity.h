#ifndef SSX3_NATIVE_PLAYER_PROXIMITY_H
#define SSX3_NATIVE_PLAYER_PROXIMITY_H
struct ssx3_player_reset_services;
/*4BF50 reads the same actual saved profile, current selection snapshot and
 *live course selection as its original caller. No relation is synthesized. */
int ssx3_player_proximity_relationship(const struct ssx3_player_reset_services *,unsigned first,unsigned second,int *kind);
struct ssx3_player;struct ssx3_player_manager;
/*144B0..145B7: same two real Player records, with the original asymmetric
 *contact flag publication and actual profile relationship. */
int ssx3_player_proximity_pair(struct ssx3_player *,struct ssx3_player *,unsigned,unsigned,const struct ssx3_player_reset_services *);
/* 14400/14150: ranking2 is admitted for two real Humans in State3,
 * session1/category3/event1. Other nonzero selectors remain guarded. */
int ssx3_player_manager_update_proximity(struct ssx3_player_manager *,const struct ssx3_player_reset_services *);
int ssx3_player_manager_proximity_abort(struct ssx3_player_manager *,int *completed);
/* 4BEF0 reads the category byte of that same saved row. */
int ssx3_player_proximity_category(const struct ssx3_player_reset_services *,unsigned first,unsigned second,int *kind);
struct ssx3_sound_cancel_outcome;
int ssx3_player_manager_proximity_abort_continue(struct ssx3_player_manager *,struct ssx3_sound_cancel_outcome *);
#endif
