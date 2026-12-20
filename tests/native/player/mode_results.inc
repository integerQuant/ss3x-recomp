#include "services/modes/game_mode.h"
#include "gameplay/session/ordering.h"
#include "frontend/startup/owner.h"
#include "gameplay/metrics/number.h"
#include "gameplay/awards/apply.h"
#include "services/modes/mode_rank_award.h"
#include "services/modes/mode_result_service.h"
#include "services/game/game_score_defaults.h"
#include "frontend/menus/rules.h"
#include "peak_unlocks.inc"
#include "career_inbox.inc"
/*One connected result check on the actual loaded Human and retained native
 *service, profile, score-table, award, Replay and locale owners. Numeric score/
 *ready inputs are explicit; no complete race or frame is claimed. */
static int player_fixture_mode_results(struct player_speech_fixture *f,struct ssx3_player *p)
{
 f->stage="real handler0 result, saved leaderboard and award owners";
 struct ssx3_native_game_process_context *process=f->game.process;
 struct ssx3_game_mode_process *m=&process->game_mode;
 struct ssx3_game_services_owner *services=f->inputs.services;
 struct ssx3_character_process *characters=f->inputs.characters;
 struct ssx3_game_services_data *data=f->inputs.service_data;
 if(!process->frontend||!p->metrics||!characters||!data)return ENODATA;
 f->stage="detached peak unlock and map completion checks";
 int unlock_error=check_peak_unlocks(&m->map_catalog,characters);if(unlock_error)return unlock_error;
 int inbox_error=check_career_inbox();if(inbox_error)return inbox_error;
 unlock_error=check_live_peak_profiles();if(unlock_error)return unlock_error;
 struct ssx3_game_mode_selection saved=m->selection;
 uint32_t active[19];memcpy(active,characters->active_selections,sizeof active);
 struct ssx3_frontend_rules *rules=&process->frontend->frontend_rules,old_rules=*rules;
 struct ssx3_game_result old_stats=p->metrics->statistics;
 float elapsed=p->contact_elapsed_4d0;int32_t replay=f->game.replay->state;
 int e=0,opened=0;
 #define MODE_CHECK(x) do{if(!(x)){fprintf(stderr,"Mode/result line=%d error=%d\n",__LINE__,e);e=EIO;goto done;}}while(0)
 f->stage="real six-way proximity initialization";
 e=ssx3_player_manager_initialize_proximity(f->game.players);if(e)goto done;
 for(unsigned i=0;i<6;i++)MODE_CHECK(!p->proximity[i].active&&!p->proximity[i].contact&&!p->proximity[i].collision_tick&&!p->proximity[i].reaction_tick);
 MODE_CHECK(p->course_start_baseline_538==p->track.course_remaining&&p->reset.value_150==-1);
 f->stage="real timed Wrong Way HUD record";
 ssx3_rider_metrics_clear_hud(p->metrics);
 e=ssx3_rider_metrics_wrong_way(p->metrics);if(e)goto done;
 struct ssx3_rider_hud_effect *notice=&p->metrics->hud[35];
 MODE_CHECK(notice->kind==51&&!strcmp(notice->text,"Wrong Way!")&&notice->duration==1.5f&&notice->subject==0&&notice->value==0);
 unsigned ticks=0;while(notice->kind!=52&&ticks++<100)ssx3_rider_hud_effect_tick(notice);
 MODE_CHECK(notice->kind==52&&ticks<100);
 f->stage="actual GameMode allocation and handler0 start";
 if(!m->manager){e=ssx3_native_game_process_open_game_modes(process);if(e)goto done;opened=1;}
 ssx3_frontend_rules_clear(rules);
 m->selection.session=1;m->selection.category=1;m->selection.course=5;m->selection.event=1;
 e=ssx3_game_mode_select_handler0(m,1,f->game.players,services,characters,data);if(e)goto done;
 int32_t current,round_value,timer;uint8_t flag_b,flag_a;
 e=ssx3_game_mode_hud_state(m,&current,&round_value,&flag_b,&timer,&flag_a);if(e)goto done;
 MODE_CHECK(current==3&&timer>0);
 for(unsigned round=0;round<3;round++){uint32_t score;e=ssx3_game_mode_round_score(m,0,(int32_t)round,&score);if(e)goto done;MODE_CHECK(score==0);}
 ssx3_rider_metrics_set_score(p->metrics,50000000);p->contact_elapsed_4d0=0.0f;f->game.replay->state=15;
 ssx3_game_mode_selection_restore(&m->selection,characters);
 struct ssx3_rider_award_services awards={.services=services,.catalog=&m->map_catalog,
  .results=&process->rider_awards,.random=f->sound->process->random,.ui=f->game.ui,
  .live_phase=&f->game.replay->state,.next_threshold=&process->rider_award_next_threshold};
 e=ssx3_game_services_rider_award_profiles(services,&awards);if(e)goto done;
 f->stage="full handler0 CD9F0 result and actual saved leaderboard";
 e=ssx3_game_mode_handler0_submit_result(m,f->game.players,&awards,data,rules,process->frontend->locale,f->game.replay,0,&p->metrics->statistics);if(e)goto done;
 uint32_t recorded;e=ssx3_game_mode_round_score(m,0,2,&recorded);if(e)goto done;
 MODE_CHECK(recorded==50000000&&p->score_winner_178);
 int32_t profile;if(!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>=2){e=ENODATA;goto done;}
 MODE_CHECK(!memcmp(&data->results.slots[profile].value,&p->metrics->statistics,sizeof p->metrics->statistics)&&data->results.slots[profile].ranking==0);
 struct ssx3_game_score_entry (*scores)[5]=NULL;e=ssx3_game_services_scores_borrow(services,&scores);if(e)goto done;
 int found=0;for(unsigned row=0;row<26;row++)for(unsigned rank=0;rank<5;rank++)if(scores[row][rank].score==50000000&&scores[row][rank].name[0])found=1;
 MODE_CHECK(found&&data->results.leaderboard_rank[profile]==0);
 /*An actual authored requirement selects the matching profile score. The
  *second award executes its non-improvement/half-value branch on that SAME
  *owner; no score record, amount return or service callback is mocked. */
 int course=-1,event=-1,character=characters->selections[characters->active_selections[0]].character;
 for(unsigned peak=0;peak<3&&course<0;peak++)for(unsigned row=0;row<4&&course<0;row++)for(unsigned i=0;i<5;i++){
  int ev=m->map_catalog.score_requirements[peak][row][i][0],co=m->map_catalog.score_requirements[peak][row][i][1];
  if(ev>=0&&ev<=3&&co>=0&&co<17&&ssx3_character_score_for_event(&characters->profiles[profile][character],co,ev)){course=co;event=ev;break;}
 }
 MODE_CHECK(course>=0);
 f->stage="actual54490 rank awards and real profile progress";
 for(unsigned repeat=0;repeat<2;repeat++){
  uint32_t before=process->rider_awards.progress_total;
  e=ssx3_mode_result_apply_rank_award(&awards,data,f->game.replay,profile,character,course,event,3);if(e)goto done;
  struct ssx3_mode_award_words *words=NULL;e=ssx3_game_services_award_words_borrow(services,&words);if(e)goto done;
  MODE_CHECK(words&&words->medal==3&&words->amount>0&&process->rider_awards.progress_total-before>=words->amount);
  struct ssx3_character_score *score=ssx3_character_score_for_event(&characters->profiles[profile][character],course,event);
  MODE_CHECK(score&&score->selection>=0&&score->selection<=3);
 }
 done:
 /* Keep the real selected handler live until its next CD870 dispatch or
  * actual owner retirement. CE1D0 is an effectful game operation that leaves
  * selected=-1; it cannot serve as cleanup for this still-borrowed manager. */
 /*The lazy service owner still borrows the process GameMode. Its actual
  *outer fixture retires services first, then this newly opened manager. */
 if(opened){int close=ssx3_native_game_process_close_game_modes(process);if(close!=EBUSY&&!e)e=close?close:EIO;}
 m->selection=saved;memcpy(characters->active_selections,active,sizeof active);*rules=old_rules;
 p->metrics->statistics=old_stats;p->contact_elapsed_4d0=elapsed;f->game.replay->state=replay;
 if(!e)e=ssx3_player_reset(p,&f->reset);
 #undef MODE_CHECK
 if(!e)puts("PLAYER_MODE_RESULT_PASS actual_handler0_start_RNG_scores_round_result_retained_Human_real_55AC0_leaderboard_name_stats_profile_54490_award_words_progress_repeated_rank_existing_owners_wrong_way_timed_HUD_proximity_init explicit_score_ready_inputs_no_full_race_frame_HUD_or_recursive_threshold_acceptance");
 return e;
}
