#ifndef SSX3_NATIVE_WSCRIPT_MISSIONS_H
#define SSX3_NATIVE_WSCRIPT_MISSIONS_H
#include "scripts/wscript_mission_asset.h"
#include <stdint.h>
struct ssx3_wscript_process;struct ssx3_world_section_map;
struct ssx3_wscript_mission_node {
 struct ssx3_wscript_mission_node *next;
 struct ssx3_wscript_mission_definition definition;
 struct ssx3_world_section_map *runtime_values;
 int32_t section,state,current_child,challenge_id;
 unsigned activation_stage,completion_stage;int activation_error,completion_error;
 int32_t completion_amount,completion_peak,completion_next;size_t completion_section,completion_record;
 uint8_t is_challenge;
};
/* 1682E0 constructs the three intrusive list heads. */
void ssx3_wscript_mission_lists_construct(struct ssx3_wscript_process *);
/* 166970/1669D0/168680/168370: exact metadata-resolved construction and
 * original list insertion. World metadata owners outlive every node. */
int ssx3_wscript_mission_construct(struct ssx3_wscript_process *,const struct ssx3_wscript_mission_definition *,int32_t section,int32_t challenge_id,int challenge,int pending,struct ssx3_wscript_mission_node **);
/* 166B00 / 166B30 / 166B70 list operations at the real VM caller positions. */
void ssx3_wscript_mission_move_active(struct ssx3_wscript_process *,struct ssx3_wscript_mission_node *);
void ssx3_wscript_mission_move_standby(struct ssx3_wscript_process *,struct ssx3_wscript_mission_node *,int clear_selector);
int ssx3_wscript_missions_reset_selection(struct ssx3_wscript_process *);
/* 166020: consult only actual active nodes and subtype +60 kind. */
int ssx3_wscript_mission_has_active_challenge(const struct ssx3_wscript_process *);
struct ssx3_wscript_event;
int ssx3_wscript_mission_dispatch_event(struct ssx3_wscript_process *,struct ssx3_wscript_mission_node *,const struct ssx3_wscript_event *,int child);
int ssx3_wscript_mission_update(struct ssx3_wscript_process *,struct ssx3_wscript_mission_node *);
int ssx3_wscript_mission_activate_selected(struct ssx3_wscript_process *,struct ssx3_wscript_mission_node *);
int ssx3_wscript_challenge_complete_resume(struct ssx3_wscript_process *,struct ssx3_wscript_mission_node *);
int ssx3_wscript_mission_next(struct ssx3_wscript_process *,int32_t identifier);
int ssx3_wscript_mission_command(struct ssx3_wscript_process *,int32_t identifier,int32_t operation);
int ssx3_wscript_challenge_playback_request(struct ssx3_wscript_process *,int preview,int *completed,int *accepted);
int ssx3_wscript_challenge_start_frame(struct ssx3_wscript_process *);
int ssx3_wscript_challenge_request(struct ssx3_wscript_process *,int32_t request,int32_t identifier,int *result);
int ssx3_wscript_challenge_failure_request(struct ssx3_wscript_process *,int32_t,int32_t);
int ssx3_wscript_challenge_failure_abort(struct ssx3_wscript_process *);
int ssx3_wscript_challenge_resume_frame(struct ssx3_wscript_process *);
int ssx3_wscript_mission_activate(struct ssx3_wscript_process *,struct ssx3_wscript_mission_node *);
int ssx3_wscript_execute_mission_program(struct ssx3_wscript_process *,struct ssx3_wscript_mission_node *,const struct ssx3_wscript_mission_program_ref *);
int ssx3_wscript_execute_child_program(struct ssx3_wscript_process *,struct ssx3_wscript_mission_child *,const struct ssx3_wscript_mission_program_ref *);
/* 1687B0: caller has already detached and retired any VM users. */
void ssx3_wscript_mission_destroy(struct ssx3_wscript_mission_node **);
struct ssx3_sound_cancel_outcome;
int ssx3_wscript_challenge_failure_abort_continue(struct ssx3_wscript_process *,struct ssx3_sound_cancel_outcome *);
#endif
