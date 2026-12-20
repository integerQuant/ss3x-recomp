#include "services/errors/diagnostics.h"
#include "services/modes/game_mode.h"
#include "gameplay/session/ordering.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "gameplay/metrics/metrics.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "services/numeric/renderer_numeric.h"
#include "gameplay/metrics/number.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/startup/owner.h"
#include <errno.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
/* Each handler has a distinct native type and destructor. Constructor only
 * establishes ownership; reconstructed handler0 operations follow below.
 * Other effectful handler methods remain guarded. */
#define MODE_TYPE(N) \
 struct ssx3_game_mode_handler_##N {void (*destroy)(struct ssx3_game_mode_handler_##N *);}; \
 static void destroy_##N(struct ssx3_game_mode_handler_##N *h){free(h);} \
 static struct ssx3_game_mode_handler_##N *allocate_##N(void){ \
  struct ssx3_game_mode_handler_##N *h=malloc(sizeof *h);if(h)h->destroy=destroy_##N;return h;}
/* CDCF1 allocates the actual 0x7c handler; constructor writes only vtable.
 * Each row is initialized by the real D0B40/CEA10 producers, not here. */
struct ssx3_game_mode_handler_0 {void (*destroy)(struct ssx3_game_mode_handler_0 *);uint32_t score[3][10];};
static void destroy_0(struct ssx3_game_mode_handler_0 *h){free(h);}
static struct ssx3_game_mode_handler_0 *allocate_0(void){struct ssx3_game_mode_handler_0 *h=malloc(sizeof *h);if(h)h->destroy=destroy_0;return h;}
struct ssx3_game_mode_handler_1 {void (*destroy)(struct ssx3_game_mode_handler_1 *);uint8_t round2,round3;int32_t participants[3][6];uint32_t times[3][10];};
static void destroy_1(struct ssx3_game_mode_handler_1 *h){free(h);}
static struct ssx3_game_mode_handler_1 *allocate_1(void){struct ssx3_game_mode_handler_1 *h=malloc(sizeof *h);if(h)h->destroy=destroy_1;return h;}
MODE_TYPE(2) MODE_TYPE(5) MODE_TYPE(6)
#define CHALLENGE_TYPE(N) \
 struct ssx3_game_mode_handler_##N {void (*destroy)(struct ssx3_game_mode_handler_##N *);int32_t target;uint16_t count;int16_t difficulty;}; \
 static void destroy_##N(struct ssx3_game_mode_handler_##N *h){free(h);} \
 static struct ssx3_game_mode_handler_##N *allocate_##N(void){struct ssx3_game_mode_handler_##N *h=malloc(sizeof *h);if(h)h->destroy=destroy_##N;return h;}
CHALLENGE_TYPE(4) CHALLENGE_TYPE(7)
#undef CHALLENGE_TYPE
struct ssx3_game_mode_handler_9 {void (*destroy)(struct ssx3_game_mode_handler_9 *);uint16_t counts[2];};
static void destroy_9(struct ssx3_game_mode_handler_9 *h){free(h);}
static struct ssx3_game_mode_handler_9 *allocate_9(void){struct ssx3_game_mode_handler_9 *h=malloc(sizeof *h);if(h)h->destroy=destroy_9;return h;}
struct ssx3_game_mode_handler_8 {void (*destroy)(struct ssx3_game_mode_handler_8 *);uint32_t times[10];};
static void destroy_8(struct ssx3_game_mode_handler_8 *h){free(h);}
static struct ssx3_game_mode_handler_8 *allocate_8(void){struct ssx3_game_mode_handler_8 *h=malloc(sizeof *h);if(h)h->destroy=destroy_8;return h;}
#undef MODE_TYPE
int ssx3_game_mode_set_track(struct ssx3_game_mode_process *p,const char *text)
{
 if(!p)return EINVAL;
 size_t length=text?strlen(text):0;
 if(length>INT32_MAX)return EOVERFLOW;
 /* The authenticated writers copy text into an unshared title string.
  * 202FA0 reuses capacity, otherwise releases before the new allocation.
  * Preserve that completed release on a real native allocation failure. */
 if(length>p->track_capacity){
  free(p->track_override);p->track_override=NULL;p->track_capacity=0;
  p->track_override=malloc(length+1);if(!p->track_override)return ENOMEM;
  p->track_capacity=length;
 }
 if(p->track_override){
  if(length)memmove(p->track_override,text,length);
  p->track_override[length]=0;
 }
 return 0;
}
void ssx3_game_mode_dispose_title(struct ssx3_game_mode_process *p)
{
 if(!p)return;
 free(p->track_override);p->track_override=NULL;p->track_capacity=0;
}
struct ssx3_game_mode_manager {
 int32_t current,selected,previous,source_mode,first_limit,second_limit;
 int32_t first_entries[10],second_entries[10],first_marker,second_marker;
 int32_t first_phase,second_phase,elapsed,round_value;
 uint32_t active;
 uint8_t enabled,flag_a,flag_b,flag_c,flag_d,flag_e,rank_dirty_8a;
};
int ssx3_game_mode_results10_state(const struct ssx3_game_mode_process *p,int32_t *limit,int32_t *first_phase)
{
 if(!p||!limit||!first_phase)return EINVAL;if(!p->published)return ENODATA;
 *limit=p->published->first_limit;*first_phase=p->published->first_phase;return 0;
}
/* C0+89/+8A, read from the actual published mode manager. */
int ssx3_game_mode_script_gates(const struct ssx3_game_mode_process *p,uint8_t *a,uint8_t *b)
{
 if(!p||!a||!b)return EINVAL;if(!p->published)return ENODATA;
 *a=p->published->flag_e;*b=p->published->rank_dirty_8a;return 0;
}
int ssx3_game_mode_hud_state(const struct ssx3_game_mode_process *p,int32_t *current,int32_t *round_value,uint8_t *flag_b,int32_t *elapsed,uint8_t *flag_a)
{
 if(!p||!current||!round_value||!flag_b||!elapsed||!flag_a)return EINVAL;
 if(!p->published)return ENODATA;
 *current=p->published->current;*round_value=p->published->round_value;*flag_b=p->published->flag_b;*elapsed=p->published->elapsed;*flag_a=p->published->flag_a;return 0;
}
int ssx3_game_mode_result_first_phase(const struct ssx3_game_mode_process *p,int32_t *value)
{if(!p||!value)return EINVAL;if(!p->published)return ENODATA;*value=p->published->first_phase;return 0;}
static int challenge_threshold(struct ssx3_game_mode_process *,const struct ssx3_player_manager *,int *);
/* CD340 -> selected handler0 CEEA0. Its first argument (Player selection)
 * is unused by this handler; only manager state1 adds timer ticks. */
int ssx3_game_mode_threshold_award(struct ssx3_game_mode_process *p,const struct ssx3_player_manager *players,
 int32_t selection,int32_t amount,int *accepted)
{
 if(!p||!p->published||!players||!accepted)return EINVAL;
 struct ssx3_game_mode_manager *m=p->published;
 if((m->selected==4&&p->h4)||(m->selected==7&&p->h7))return challenge_threshold(p,players,accepted);
 if((m->selected==5&&p->h5)||(m->selected==6&&p->h6)){*accepted=1;return 0;}
 if((m->selected==1&&p->h1)||(m->selected==2&&p->h2)||(m->selected==8&&p->h8)){*accepted=1;return 0;}
 if(m->selected==9&&p->h9){
  if(selection<0||selection>1)return ERANGE;
  uint16_t *counts=p->h9->counts;counts[selection]++;
  int16_t a,b;memcpy(&a,&counts[selection],2);memcpy(&b,&counts[!selection],2);
  if(a<=b){*accepted=0;return 0;}
  if(m->previous==1){
   if((uint32_t)players->state_ticks>(uint32_t)m->elapsed){*accepted=0;return 0;}
   uint32_t ticks=(uint32_t)m->elapsed+(uint32_t)amount*60u;memcpy(&m->elapsed,&ticks,4);
  }
  *accepted=1;return 0;
 }
 if(m->selected!=0||!p->h0)return ENOTSUP;
 if(m->current!=1){*accepted=1;return 0;}
 uint32_t ticks;memcpy(&ticks,&m->elapsed,4);ticks+=(uint32_t)amount*UINT32_C(60);
 memcpy(&m->elapsed,&ticks,4);
 *accepted=ticks>=(uint32_t)players->state_ticks;return 0;
}
/* Observe the live CF280 counters for component diagnostics. */
int ssx3_game_mode_multiplayer_threshold_counts(const struct ssx3_game_mode_process *p,uint16_t out[2])
{
 if(!p||!out||!p->published||p->published->selected!=9||!p->h9)return EINVAL;
 out[0]=p->h9->counts[0];out[1]=p->h9->counts[1];return 0;
}
#define TRY3(P,N) do {for(unsigned attempt=0;attempt<3 && !(P)->h##N;attempt++)(P)->h##N=allocate_##N();} while(0)
int ssx3_game_mode_prepare(struct ssx3_game_mode_process *p,const void *executable,size_t bytes)
{
 if(!p||p->prepared)return EINVAL;
 int error=ssx3_game_mode_title_decode(&p->title,executable,bytes);if(error)return error;
 error=ssx3_frontend_map_catalog_decode(&p->map_catalog,executable,bytes);if(error)return error;
 /* Process selection storage already exists. A Source lazy-service
  * constructor may have captured its real state before title preparation;
  * decoding immutable title tables must not reset that state. */
 p->selection.title=&p->title;p->prepared=1;return 0;
}
int ssx3_game_mode_open(struct ssx3_game_mode_process *p,struct ssx3_game_mode_manager **out)
{
 if(!p||!out)return EINVAL;
 if(p->manager){*out=p->manager;return 0;}
 if(p->partial)return EBUSY;
 p->manager=malloc(sizeof *p->manager);p->partial=1;
 /* CDC90 clears all ten slots; slot three has no constructed handler. */
 p->h0=NULL;p->h1=NULL;p->h2=NULL;p->h4=NULL;p->h5=NULL;
 p->h6=NULL;p->h7=NULL;p->h8=NULL;p->h9=NULL;
 TRY3(p,0);p->h1=allocate_1();p->h2=allocate_2();p->h5=allocate_5();
 TRY3(p,4);p->h6=allocate_6();TRY3(p,7);p->h8=allocate_8();TRY3(p,9);
 if(!p->h5)p->h5=allocate_5();if(!p->h6)p->h6=allocate_6();
 if(!p->manager){*out=NULL;return ENOMEM;}
 p->published=p->manager;
 p->manager->current=0;p->manager->selected=0;p->manager->previous=-1;p->manager->active=0;
 p->partial=0;*out=p->manager;return 0;
}
#undef TRY3
/* CE1D0 followed by the selected handler's shared +10 target CE3C0.
 * Caller admits a real selected handler before entering this operation. */
static int reset_handler(struct ssx3_game_mode_process *p,int32_t selected)
{
 if(!p||!p->manager)return EINVAL;
 if(p->selected_start.caller)return EBUSY;
 struct ssx3_game_mode_manager *m=p->manager;
 switch(selected){
 case 0:if(!p->h0)return ENOENT;break;case 1:if(!p->h1)return ENOENT;break;
 case 2:if(!p->h2)return ENOENT;break;case 4:if(!p->h4)return ENOENT;break;
 case 5:if(!p->h5)return ENOENT;break;case 6:if(!p->h6)return ENOENT;break;
 case 7:if(!p->h7)return ENOENT;break;case 8:if(!p->h8)return ENOENT;break;
 case 9:if(!p->h9)return ENOENT;break;default:return EINVAL;
 }
 m->flag_e=0;m->selected=-1;m->current=0;m->first_phase=0;m->second_phase=0;
 m->first_limit=0;m->second_limit=0;m->first_marker=-1;m->second_marker=-1;
 m->previous=-1;m->elapsed=0;m->round_value=0;m->active=0;
 m->enabled=1;m->flag_a=0;m->flag_b=0;m->flag_c=0;m->flag_d=0;
 for(unsigned i=0;i<10;i++)m->first_entries[i]=0;
 for(unsigned i=0;i<10;i++)m->second_entries[i]=0;
 for(unsigned i=0;i<10;i++){p->slots[i]=0;p->ranks[i]=0x09090909;p->results[i]=0x09090909;}
 /* CE3C0 writes three independent DWORDs (33A5A0/5A8/5AC) as well
  * as the two WORDs. These are actual game values, not audit counters. */
 p->counter_a=0;p->small_a=0;memset(p->player_status,0,sizeof p->player_status);
 return 0;
}
int ssx3_game_mode_reset_selected(struct ssx3_game_mode_process *p)
{return !p||!p->manager?EINVAL:reset_handler(p,p->manager->selected);}
int ssx3_game_mode_close(struct ssx3_game_mode_process *p)
{
 if(!p||(!p->manager&&!p->partial))return EINVAL;
 if(p->service_borrowers||p->selected_start.caller)return EBUSY;
 if(p->h0)p->h0->destroy(p->h0);if(p->h1)p->h1->destroy(p->h1);
 if(p->h2)p->h2->destroy(p->h2);if(p->h4)p->h4->destroy(p->h4);
 if(p->h5)p->h5->destroy(p->h5);if(p->h6)p->h6->destroy(p->h6);
 if(p->h7)p->h7->destroy(p->h7);if(p->h8)p->h8->destroy(p->h8);
 if(p->h9)p->h9->destroy(p->h9);free(p->manager);p->manager=NULL;p->partial=0;
 /* All readers have joined; the source's stale alias is never a native
  * object and the next construction publishes a fresh owner. */
 p->handler0_scores_ready=0;p->published=NULL;p->h0=NULL;p->h1=NULL;p->h2=NULL;p->h4=NULL;p->h5=NULL;
 p->h6=NULL;p->h7=NULL;p->h8=NULL;p->h9=NULL;return 0;
}
int ssx3_game_mode_update_total_ranking(struct ssx3_game_mode_process *mode,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_game_services_data *data,unsigned index)
{
 if(!mode||!mode->manager||!players||!services||!data||players->player_count<0||players->player_count>6||index>=(unsigned)players->player_count||!players->players[index])return EINVAL;
 struct ssx3_player *player=players->players[index];
 int error=ssx3_gameplay_ordering_record_total(mode,index,player);if(error)return error;
 int ready=0;error=ssx3_gameplay_ordering_competitors_ready(players,&ready);if(error||!ready)return error;
 int present=0;if(!ssx3_game_services_kind0_present(services,&present,&error))return error?error:EIO;
 (void)present;struct ssx3_game_mode_manager *m=mode->manager;
 if(mode->selection.session==2){
  error=ssx3_gameplay_ordering_sort(mode,2,1);if(error)return error;
  m->rank_dirty_8a=1;uint32_t first,second;
  memcpy(&first,&mode->results[0],sizeof first);memcpy(&second,&mode->results[1],sizeof second);
  unsigned winner=second<first?0u:1u;if(index!=winner)player->score_winner_178=0;return 0;
 }
 if(m->first_limit>=0){
  if(m->first_limit>=6||m->first_limit>=players->player_count)return ERANGE;
  for(int32_t i=0;i<=m->first_limit;i++){
   struct ssx3_player *p=players->players[i];if(!p)return ENODATA;
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
   if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){uint32_t value;
    error=ssx3_gameplay_ordering_project_score(p,&value);if(error)return error;
    memcpy(&mode->results[i],&value,sizeof value);}
  }
 }
 struct ssx3_character_process *characters=NULL;
 if(!ssx3_game_services_characters(services,&characters,&error))return error?error:EIO;
 int32_t selected;error=ssx3_gameplay_ordering_first_selected(characters,data,&selected);if(error)return error;
 if(selected<0||selected>=10)return ERANGE;
 m->rank_dirty_8a=1;error=ssx3_gameplay_ordering_sort(mode,2,1);if(error)return error;
 if(mode->ranks[selected]==0&&!player->score_disqualified_4e0){
  player->score_winner_178=1;m->second_phase=m->first_phase;m->first_phase=0;m->enabled=1;
 }else player->score_winner_178=0;
 return 0;
}

/* CD360/CE4A0: only called after the source mode lifecycle has initialized
 * the requested cells through D0B40 and CEA10. Full mode/frame callers
 * remain distinct. */
int ssx3_game_mode_round_score(const struct ssx3_game_mode_process *p,int32_t player,int32_t round,uint32_t *score)
{
 if(!p||!p->published||!score)return EINVAL;
 int selected=p->published->selected;
 if(selected==0){
  if(!p->h0)return ENODATA;
  if(round>p->published->current){*score=0;return 0;}
  if(round<0||round>=3||player<0||player>=10)return ERANGE;
  if(!p->handler0_scores_ready)return ENODATA;
  *score=p->h0->score[round][player];return 0;
 }
 switch(selected){case 1:if(!p->h1)return ENODATA;break;case 2:if(!p->h2)return ENODATA;break;case 4:if(!p->h4)return ENODATA;break;case 5:if(!p->h5)return ENODATA;break;case 6:if(!p->h6)return ENODATA;break;case 7:if(!p->h7)return ENODATA;break;case 8:if(!p->h8)return ENODATA;break;case 9:if(!p->h9)return ENODATA;break;default:return ENODATA;}
 *score=0;return 0;
}

/* CEA10 entry through CEAD2. Called only by the complete handler-0 result
 * operation, which must continue with the real round-specific branch. */
static int handler_0_record(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 unsigned index,int *ready)
{
 if(!p||!p->manager||!p->h0||!players||!ready)return EINVAL;
 if(players->player_count<0||players->player_count>6||index>=(unsigned)players->player_count||index>=10||!players->players[index])return ERANGE;
 int32_t round=p->manager->current;if(round<1||round>3)return ERANGE;
 const struct ssx3_player *player=players->players[index];
 if(!player->metrics)return ENODATA;
 uint32_t score;memcpy(&score,&player->metrics->statistics.total_score,sizeof score);
 if(player->score_disqualified_4e0){score=0;p->player_status[index]=1;}
 else p->player_status[index]=0;
 p->h0->score[round-1][index]=score;
 return ssx3_gameplay_ordering_competitors_ready(players,ready);
}
/* 51200(0)/51280(0): actual raw-player-zero character settings pair.
 * Source treats both fields as signed 16-bit words for comparisons. */
static int handler_0_adjust_profile(struct ssx3_character_process *c,int increase)
{
 if(!c||c->active_selections[0]>=6)return ENODATA;
 int character=c->selections[c->active_selections[0]].character;if(character<0||character>=10)return ERANGE;
 struct ssx3_character_settings *s=&c->profiles[0][character];
 uint16_t value=s->current[1],step=s->previous[1];
 if(increase){step=(uint16_t)(step+1);if((int16_t)step>1){if((int16_t)value<2)value=(uint16_t)(value+1);step=0;}}
 else {step=(uint16_t)(step-1);if((int16_t)step< -1){if(value)value=(uint16_t)(value-1);step=0;}}
 s->current[1]=value;s->previous[1]=step;return 0;
}
/* CEA10 round branches. All owned values are live mode/Player/character data;
 * the caller has completed handler_0_record and real 51AF0 selection lookup. */
static int handler_0_finish(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_character_process *characters,unsigned index,int32_t selected)
{
 struct ssx3_game_mode_manager *m=p->manager;struct ssx3_game_mode_handler_0 *h=p->h0;
 if(selected<0||selected>=10||m->first_limit<0||m->first_limit>=10)return ERANGE;
 unsigned count=(unsigned)m->first_limit+1;int e;struct ssx3_player *player=players->players[index];
 if(m->current==3){
  m->rank_dirty_8a=1;
  int32_t n=players->computer_count+1;if(n<0||n>players->player_count||n>10)return ERANGE;
  for(int32_t i=0;i<n;i++){
   struct ssx3_player *q=players->players[i];if(!q)return ENODATA;
   enum ssx3_numeric_order order=ssx3_native_original_compare_f32(q->contact_elapsed_4d0,0.0f);
   if(order==SSX3_NUM_LESS||order==SSX3_NUM_UNORDERED){e=ssx3_gameplay_ordering_project_score(q,&h->score[2][i]);if(e)return e;}
  }
  for(unsigned i=0;i<count;i++)memcpy(&p->results[i],&h->score[2][i],sizeof(uint32_t));
  e=ssx3_gameplay_ordering_sort(p,count,1);if(e)return e;
  m->second_phase=m->first_phase;
  int qualified=p->ranks[index]<=2;
  if(p->selection.session==0&&qualified){m->first_phase=0;m->second_phase=0;}
  else m->first_phase=3;
  player->score_winner_178=(uint8_t)qualified;
  if(p->selection.session==0){e=handler_0_adjust_profile(characters,qualified);if(e)return e;}
 }else if(m->current==2){
  for(unsigned i=0;i<count;i++){uint32_t sum=h->score[0][i]+h->score[1][i];memcpy(&p->results[i],&sum,sizeof sum);}
  e=ssx3_gameplay_ordering_sort(p,count,1);if(e)return e;
  for(unsigned i=0;i<count;i++)memcpy(&p->results[i],&h->score[1][i],sizeof(uint32_t));
  m->second_phase=m->first_phase;int qualified=p->ranks[index]<=2;
  m->first_phase=qualified?3:1;player->score_winner_178=(uint8_t)qualified;
  if(p->selection.session==0&&(!qualified||p->ranks[index]==0)){
   e=handler_0_adjust_profile(characters,qualified);if(e)return e;
  }
 }else if(m->current==1){
  m->second_phase=m->first_phase;
  for(unsigned i=0;i<count;i++){uint32_t sum=h->score[0][i]+h->score[1][i];memcpy(&p->results[i],&sum,sizeof sum);}
  e=ssx3_gameplay_ordering_sort(p,count,1);if(e)return e;
  m->first_phase=p->ranks[index]<=2?3:m->current+1;
  for(unsigned i=0;i<count;i++)memcpy(&p->results[i],&h->score[0][i],sizeof(uint32_t));
  if(p->ranks[index]>2){e=ssx3_gameplay_ordering_sort(p,count,1);if(e)return e;}
  player->score_winner_178=(uint8_t)(p->ranks[index]<=2);
 }
 if(!players->humans[0])return ENODATA;
 players->humans[0]->effect_scalar_364=p->ranks[selected]==0?0.7f:p->ranks[selected]==1?0.35f:0.0f;
 return 0;
}

int ssx3_game_mode_handler0_result(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,struct ssx3_character_process *characters,
 const struct ssx3_game_services_data *data,unsigned index)
{
 if(!p||!p->manager||p->manager->selected!=0||!players||!services||!characters||!data)return EINVAL;
 int present,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 int32_t selected;e=ssx3_gameplay_ordering_first_selected(characters,data,&selected);if(e)return e;
 int ready;e=handler_0_record(p,players,index,&ready);if(e||!ready)return e;
 return handler_0_finish(p,players,characters,index,selected);
}

/* CD2D0; CCCEC invokes this using the separate game RNG result only when
 * replay is inactive. Call at that source position, never as an implicit draw. */
void ssx3_game_mode_random_construct(struct ssx3_game_mode_process *p)
{if(!p)return;
 ssx3_game_random_seed(&p->mode_random,0);
}
void ssx3_game_mode_random_seed(struct ssx3_game_mode_process *p,uint32_t seed)
{if(p)ssx3_game_random_seed(&p->mode_random,seed);}
/* CE9C0: exactly 25 pairs of draws, including swaps with the same index. */
static int handler_0_shuffle(struct ssx3_game_mode_process *p,int32_t *v,unsigned n)
{
 if(!p||!v||!n)return EINVAL;
 for(unsigned i=0;i<25;i++){
  unsigned a=ssx3_game_random_next(&p->mode_random)%n;
  unsigned b=ssx3_game_random_next(&p->mode_random)%n;
  int32_t t=v[a];v[a]=v[b];v[b]=t;
 }
 return 0;
}
/* CEEE0, participant setup. This consumes the real snapshot and mode RNG.
 * Course groups come from the real process map catalog (2F069C). */
static int handler_0_participants(struct ssx3_game_mode_process *p,struct ssx3_game_services_owner *services,
 const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data)
{

 int present,e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 int32_t selected;e=ssx3_gameplay_ordering_first_selected(characters,data,&selected);if(e)return e;
 if(selected<0||selected>=19||characters->active_selections[selected]>=6)return ERANGE;
 const struct ssx3_character_selection *snap=&data->current_selections[characters->active_selections[selected]];
 int first=snap->character;int course=p->selection.course;if(course<0||course>=23)return ERANGE;
 int group=p->map_catalog.course_peak[course],second=3;
 if(group==0)second=first==3?5:3;
 else if(group==1)second=first==7?4:7;
 else if(group==2)second=first==8?6:8;
 int32_t pool[10];unsigned n=0;
 for(int i=0;i<10;i++)if(i!=first&&i!=second)pool[n++]=i;
 e=handler_0_shuffle(p,pool,n);if(e)return e;
 struct ssx3_game_mode_manager *m=p->manager;
 m->first_entries[0]=first;m->second_entries[0]=snap->variant;
 m->first_entries[1]=second;m->second_entries[1]=0;
 for(unsigned i=0;i<n&&i+2<10;i++){m->first_entries[i+2]=pool[i];m->second_entries[i+2]=0;}
 if(p->selection.session!=0)m->first_entries[1]=pool[n-1];
 return 0;
}
/* 4FF80: original seeded opponent score, including signed wrapping and
 * truncating remainder. Source inputs come from the actual mode and profile. */
static int32_t handler_0_opponent_score(struct ssx3_game_mode_process *p,int32_t round,unsigned opponent,int16_t level)
{
 if(round==0)round=1;
 for(unsigned i=0;i<30;i++)if(p->map_catalog.competition_scores[i][0]==p->selection.course&&p->map_catalog.competition_scores[i][1]==round){
  if(opponent>=6)return -1;
  float factor=1.0f;if(level==0&&opponent)factor=0.9f;else if(level==2&&opponent)factor=1.2f;
  int32_t units=(int32_t)p->map_catalog.competition_scores[i][2+opponent]*100;
  float base_float=ssx3_native_original_i32_f32(units);
  uint32_t base=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(base_float,factor));
  int32_t random=(int32_t)(ssx3_game_random_next(&p->mode_random)%200)-100;
  uint32_t product=base*(uint32_t)random;int32_t signed_product;memcpy(&signed_product,&product,4);
  float product_float=ssx3_native_original_i32_f32(signed_product);
  uint32_t increment=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(product_float,0.0005f));
  uint32_t total_bits=base+increment;int32_t total;memcpy(&total,&total_bits,4);
  return total-(total%20);
 }
 return -1;
}
/* CF080: build every competition score row on the actual handler owner. */
static int handler_0_initial_scores(struct ssx3_game_mode_process *p,struct ssx3_game_services_owner *services,
 const struct ssx3_character_process *characters)
{
 int present,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 if(!characters||characters->active_selections[0]>=6)return ENODATA;
 int character=characters->selections[characters->active_selections[0]].character;
 if(character<0||character>=10)return ERANGE;
 int16_t level=(int16_t)characters->profiles[0][character].current[1];
 struct ssx3_game_mode_manager *m=p->manager;int humans=m->first_limit-m->second_limit+1;
 if(humans<0||humans>10||m->second_limit<0||m->first_limit>=10||m->second_limit>6)return ERANGE;
 for(int i=0;i<humans;i++){
  p->ranks[i]=5-i;
  for(int round=0;round<3;round++)p->h0->score[round][i]=0;
  p->results[i]=0;
 }
 for(int i=0;i<m->second_limit;i++){
  int index=humans+i;
  for(int round=0;round<3;round++){
   int32_t score;
   if(p->selection.session!=0&&round!=0)memcpy(&score,&p->h0->score[0][index],4);
   else score=handler_0_opponent_score(p,round+1,(unsigned)i,level);
   memcpy(&p->h0->score[round][index],&score,4);
  }
  p->ranks[index]=i;memcpy(&p->results[index],&p->h0->score[0][index],4);
 }
 return ssx3_gameplay_ordering_sort(p,(unsigned)m->first_limit+1,1);
}
/* CE2E0, handler-0 +0C virtual (results differ from CE3C0). */
static void handler_0_reset_shared(struct ssx3_game_mode_process *p)
{
 for(unsigned i=0;i<10;i++){p->slots[i]=0;p->ranks[i]=0x09090909;p->results[i]=0;}
 p->counter_a=0;p->small_a=0;memset(p->player_status,0,sizeof p->player_status);
}
/* 505F0 reads source round timing from the same mutable authored tables. */
static int handler_0_round_seconds(const struct ssx3_game_mode_process *p,int round,int32_t *seconds)
{
 int event=p->selection.event;
 if(event>=6&&event<=11){
  if(round<0||round>3)return ERANGE;
  unsigned row=3u*(unsigned)(event-6)+(unsigned)round;
  /*50090 round3 aliases the next row. Final row18 +6 is exactly the
   *second lodge threshold, Source2F3B7E, borrowed from that SAME owner. */
  *seconds=row==18?(uint16_t)p->map_catalog.lodge_targets[1]:p->map_catalog.competition_events[row][3];return 0;
 }
 if(round==0)round=1;
 for(unsigned pass=0;pass<2;pass++){
  int course=pass?p->selected_event:p->selection.course;
  for(unsigned i=0;i<30;i++)if(p->map_catalog.competition_scores[i][0]==course&&p->map_catalog.competition_scores[i][1]==round){*seconds=p->map_catalog.competition_scores[i][7];return 0;}
 }
 *seconds=-1;return 0;
}
/* D0B40: handler-0 setup, with actual participant, score and Player owners. */
static int handler_0_start_inner(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,
 const struct ssx3_game_services_data *data)
{
 if(!p||!p->manager||p->manager->selected!=0||!p->h0||!players||!services||!characters||!data)return EINVAL;
 int present,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 struct ssx3_game_mode_manager *m=p->manager;if(p->selected_start.executing)p->selected_start.touched=1;m->flag_b=0;m->round_value=0;
 if(p->selection.session!=0){
  m->first_limit=5;m->second_limit=m->previous==1?4:5;m->second_marker=-1;m->flag_c=0;m->flag_d=(m->previous==1);
  memset(p->h0->score,0,sizeof p->h0->score);p->handler0_scores_ready=1;handler_0_reset_shared(p);
  if(m->enabled==1){e=handler_0_participants(p,services,characters,data);if(e)return e;}
  m->first_phase=3;m->second_phase=3;
  e=handler_0_initial_scores(p,services,characters);if(e)return e;
 }
 int32_t seconds;e=handler_0_round_seconds(p,m->current,&seconds);if(e)return e;
 uint32_t ticks=(uint32_t)seconds*60u;memcpy(&m->elapsed,&ticks,4);
 m->flag_d=(m->previous!=2);m->current=m->first_phase;
 if(m->current==0||m->current==1){
  m->current=1;m->first_phase=1;m->second_phase=1;m->first_limit=5;m->second_limit=5;
  m->second_marker=-1;m->flag_a=1;m->flag_c=0;m->rank_dirty_8a=0;m->flag_e=0;m->active=0;
  p->h0->score[0][0]=p->h0->score[1][0]=p->h0->score[2][0]=0;
  if(m->enabled==1){
   memset(p->h0->score,0,sizeof p->h0->score);p->handler0_scores_ready=1;handler_0_reset_shared(p);
   e=handler_0_participants(p,services,characters,data);if(e)return e;
   e=handler_0_initial_scores(p,services,characters);if(e)return e;
  }
  p->results[0]=0;
  for(int i=1;i<=m->first_limit;i++)memcpy(&p->results[i],&p->h0->score[2][i],4);
  e=ssx3_gameplay_ordering_sort(p,(unsigned)m->first_limit+1,1);if(e)return e;
  if(p->slots[0]<0||p->slots[0]>=10||p->slots[1]<0||p->slots[1]>=10)return ERANGE;
  players->source_20=m->first_entries[p->slots[0]];players->source_24=m->first_entries[p->slots[1]];
  for(int i=1;i<=m->first_limit;i++)memcpy(&p->results[i],&p->h0->score[0][i],4);
  e=ssx3_gameplay_ordering_sort(p,(unsigned)m->first_limit+1,1);if(e)return e;
  m->enabled=0;return 0;
 }
 if(m->current==2){
  m->first_phase=1;m->second_phase=1;m->rank_dirty_8a=0;m->flag_e=0;p->results[0]=0;
  if(m->first_limit<0||m->first_limit>=10)return ERANGE;
  for(int i=1;i<=m->first_limit;i++){uint32_t v=p->h0->score[0][i]+p->h0->score[1][i];memcpy(&p->results[i],&v,4);}
  return ssx3_gameplay_ordering_sort(p,(unsigned)m->first_limit+1,1);
 }
 if(m->current==3){
  m->first_phase=3;m->second_phase=3;m->rank_dirty_8a=0;m->flag_e=1;m->flag_a=1;m->enabled=0;p->results[0]=0;
  if(m->first_limit<0||m->first_limit>=10)return ERANGE;
  for(int i=1;i<=m->first_limit;i++)memcpy(&p->results[i],&p->h0->score[2][i],4);
  return ssx3_gameplay_ordering_sort(p,(unsigned)m->first_limit+1,1);
 }
 return 0;
}

/* CD310 wraps the selected handler +04 method and clears the shared words
 * only after the real method has returned. */
int ssx3_game_mode_handler0_start(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,
 const struct ssx3_game_services_data *data)
{
 if(p&&p->selected_start.caller)return EBUSY;
 int e=handler_0_start_inner(p,players,services,characters,data);if(e)return e;
 p->counter_a=0;p->small_a=0;return 0;
}
/* CF2E0 and CE690: construct the real Race competitor rows using the
 * same snapshot and mode RNG as the competition handler. */
static int handler_1_participants(struct ssx3_game_mode_process *p,const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data)
{
 int32_t selected;int e=ssx3_gameplay_ordering_first_selected(characters,data,&selected);if(e)return e;
 if(selected<0||selected>=6||characters->active_selections[selected]>=6)return ERANGE;
 const struct ssx3_character_selection *snap=&data->current_selections[characters->active_selections[selected]];
 int first=snap->character,course=p->selection.course;if(first<0||first>=10||course<0||course>=23)return ERANGE;
 int peak=p->map_catalog.course_peak[course];int rival=peak==0?(first==3?5:3):peak==1?(first==7?4:7):peak==2?(first==8?6:8):3;
 int32_t pool[10];pool[0]=10+(int32_t)(ssx3_game_random_next(&p->mode_random)%7u);
 pool[1]=10+(int32_t)(ssx3_game_random_next(&p->mode_random)%6u);if(pool[0]<=pool[1])++pool[1];
 unsigned n=2;for(int i=0;i<10&&n<10;i++)if(i!=first&&i!=rival)pool[n++]=i;
 e=handler_0_shuffle(p,pool,10);if(e)return e;
 p->h1->participants[0][0]=first;for(unsigned i=1;i<6;i++)p->h1->participants[0][i]=pool[i-1];
 p->h1->participants[1][3]=pool[5];p->h1->participants[1][4]=pool[6];p->h1->participants[1][5]=pool[7];
 p->h1->participants[2][4]=pool[8];p->h1->participants[2][5]=pool[9];
 /* CE690 reads row zero after D0EF0 temporarily selects state1. */
 for(unsigned i=0;i<6;i++){int v=p->h1->participants[0][i];p->manager->first_entries[i]=v>=10?first:v;
  p->manager->second_entries[i]=v>=10?v:0;if((int32_t)i==selected)p->manager->second_entries[i]=snap->variant;}
 return 0;
}
/* CE690 materializes the selected round's actual participant row. */
static int handler_1_assign(struct ssx3_game_mode_process *p,const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,int row)
{
 int32_t selected;int e=ssx3_gameplay_ordering_first_selected(c,d,&selected);if(e)return e;
 if(selected<0||selected>=6||c->active_selections[selected]>=6||row<0||row>2)return ERANGE;
 const struct ssx3_character_selection *snap=&d->current_selections[c->active_selections[selected]];
 for(int i=0;i<6;i++){int v=p->h1->participants[row][i];p->manager->first_entries[i]=v>=10?snap->character:v;
  p->manager->second_entries[i]=i==selected?snap->variant:(v>=10?v:0);}
 return 0;
}
/* D0EF0 + CD310: source reentry uses first_phase, not a new handler. */
static int handler1_start_inner(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data)
{
 if(!p||!p->manager||p->manager->selected!=1||!p->h1||!players||!services||!characters||!data)return EINVAL;
 if(p->selection.session!=0&&p->selection.session!=1)return ENOTSUP;
 struct ssx3_game_mode_manager *m=p->manager;struct ssx3_game_mode_handler_1 *h=p->h1;
 if(p->selected_start.executing)p->selected_start.touched=1;m->current=m->first_phase;m->rank_dirty_8a=0;
 int present,e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 if(p->selection.session!=0&&m->current!=3){m->current=3;h->round3=0;}
 m->round_value=0;m->flag_b=0;
 if(m->current==0||m->current==1){
  m->flag_e=0;m->current=1;m->first_limit=5;m->second_limit=0;
  if(m->enabled==1){e=handler_1_participants(p,characters,data);if(e)return e;}
  for(int r=0;r<3;r++)for(int i=0;i<10;i++)h->times[r][i]=0x09090909u;
  for(int i=0;i<10;i++){p->slots[i]=0;p->ranks[i]=p->results[i]=0x09090909;}
  memset(p->player_status,0,sizeof p->player_status);
  m->second_marker=-1;m->first_phase=m->second_phase=1;m->elapsed=0;m->active=0;
  m->enabled=0;m->flag_a=0;m->flag_c=1;m->flag_d=0;h->round2=h->round3=0;
 }else if(m->current==2){
  m->flag_e=0;m->first_limit=5;m->second_limit=0;
  if(!h->round2){
   int32_t selected;e=ssx3_gameplay_ordering_first_selected(characters,data,&selected);if(e)return e;
   if(selected<0||selected>=6||characters->active_selections[selected]>=6)return ERANGE;
   h->participants[1][0]=data->current_selections[characters->active_selections[selected]].character;
   int out=1;for(int i=0;i<3;i++){int k=p->slots[i];if(k<0||k>=6)return ERANGE;if(k!=selected){if(out>=6)return ERANGE;h->participants[1][out++]=m->second_entries[k]?m->second_entries[k]:m->first_entries[k];}}
   e=handler_1_assign(p,characters,data,1);if(e)return e;
  }
  m->second_marker=-1;m->first_phase=m->second_phase=2;
  for(int i=0;i<10;i++)p->ranks[i]=0;
  for(int i=0;i<10;i++){p->results[i]=0x09090909;h->times[1][i]=0x09090909u;}
  m->elapsed=0;m->active=0;m->enabled=m->flag_a=m->flag_c=m->flag_d=0;h->round3=0;h->round2=1;
 }else if(m->current==3){
  m->first_limit=5;m->second_limit=0;m->flag_e=1;
  if(!h->round3){
   if(p->selection.session!=0){e=handler_1_participants(p,characters,data);if(e)return e;
    for(int r=0;r<3;r++)for(int i=0;i<10;i++)h->times[r][i]=0x09090909u;
    for(int i=0;i<10;i++){p->slots[i]=0;p->ranks[i]=p->results[i]=0x09090909;}
    memset(p->player_status,0,sizeof p->player_status);
   }else{
    int32_t selected;e=ssx3_gameplay_ordering_first_selected(characters,data,&selected);if(e)return e;
    if(selected<0||selected>=6||characters->active_selections[selected]>=6)return ERANGE;
    int first=data->current_selections[characters->active_selections[selected]].character,course=p->selection.course;
    if(first<0||first>=10||course<0||course>=23)return ERANGE;
    int peak=p->map_catalog.course_peak[course];h->participants[2][0]=first;
    h->participants[2][1]=peak==0?(first==3?5:3):peak==1?(first==7?4:7):peak==2?(first==8?6:8):3;
    int out=2;for(int i=0;i<3;i++){int k=p->slots[i];if(k<0||k>=6)return ERANGE;if(k!=selected){if(out>=6)return ERANGE;h->participants[2][out++]=m->second_entries[k]?m->second_entries[k]:m->first_entries[k];}}
    e=handler_1_assign(p,characters,data,2);if(e)return e;
   }
  }
  m->second_marker=-1;m->first_phase=m->second_phase=3;
  for(int i=0;i<10;i++){p->ranks[i]=p->results[i]=0x09090909;h->times[2][i]=0x09090909u;}
  m->elapsed=0;m->active=0;m->enabled=m->flag_a=m->flag_c=m->flag_d=0;h->round3=1;h->round2=0;
 }
 p->counter_a=0;p->small_a=0;return 0;
}
int ssx3_game_mode_handler1_start(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data)
{if(p&&p->selected_start.caller)return EBUSY;return handler1_start_inner(p,players,services,characters,data);}
int ssx3_game_mode_select_handler1(struct ssx3_game_mode_process *p,int32_t category,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data)
{
 if(!p||!p->manager||!players||!services||!characters||!data)return EINVAL;
 if(category!=0||(p->selection.session!=0&&p->selection.session!=1))return ENOTSUP;
 int present,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 e=reset_handler(p,p->manager->selected);if(e)return e;p->manager->previous=category;p->manager->source_mode=p->selection.session;
 p->manager->selected=1;p->manager->enabled=1;return ssx3_game_mode_handler1_start(p,players,services,characters,data);
}
/* 22DC0: retained PC24 subtraction, source F32 rate store, conditional
 * maximum and conversion. Human Player vtable 27D310+18 and Computer
 * Player vtable 27D140+18 both target 11890 (load Player+83C), the live
 * selection index. Source literal 27D4B8 is little-endian 41F00000 (30). */
static uint32_t handler_1_project_time(const struct ssx3_player *p,int32_t ticks)
{
 float time=ssx3_native_original_i32_f32(ticks);
 double distance=ssx3_native_pc24_sub_extended(p->course_start_baseline_538,p->track.course_remaining);
 float rate=ssx3_native_pc24_div_store(distance,time);
 float limit=ssx3_native_original_sub_f32(30.0f,ssx3_native_original_i32_f32(p->selection_index));
 if(ssx3_native_original_compare_f32(limit,rate)==SSX3_NUM_GREATER)rate=limit;
 return (uint32_t)ticks+ssx3_native_pc24_integer_low_word(ssx3_native_pc24_divide_reverse_memory(ssx3_native_pc24_load_extended(rate),p->track.course_remaining));
}
/* CF3E0: actual career rounds and single-event Race result path. */
int ssx3_game_mode_handler1_result(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,struct ssx3_character_process *characters,const struct ssx3_game_services_data *data,unsigned index)
{
 if(!p||!p->manager||!p->h1||!players||!services||!characters||!data)return EINVAL;
 if((p->selection.session!=0&&p->selection.session!=1)||p->manager->current<1||p->manager->current>3)return ENOTSUP;
 if(players->player_count<0||players->player_count>6||index>=(unsigned)players->player_count||!players->players[index])return ERANGE;
 int present,e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 int32_t selected;e=ssx3_gameplay_ordering_first_selected(characters,data,&selected);if(e)return e;
 if(selected<0||selected>=10)return ERANGE;
 int ready;e=ssx3_gameplay_ordering_competitors_ready(players,&ready);if(e)return e;
 struct ssx3_player *player=players->players[index];
 if(ready&&(!player->player_class||!player->player_class->track_class))return ENODATA;
 if(!ready||!player->player_class->track_class(player)){
  p->h1->times[p->manager->current-1][index]=player->score_disqualified_4e0?0x57e40u:player->reset.value_4d8;
  p->player_status[index]=player->score_disqualified_4e0?1:0;
 }
 if(!ready||!player->view_icon_class)return 0;
 if(players->player_count<6||!players->humans[0])return ENODATA;
 for(unsigned i=0;i<6;i++){
  struct ssx3_player *q=players->players[i];if(!q)return ENODATA;
  enum ssx3_numeric_order o=ssx3_native_original_compare_f32(q->contact_elapsed_4d0,0.0f);
  if(o==SSX3_NUM_LESS||o==SSX3_NUM_UNORDERED)p->h1->times[p->manager->current-1][i]=handler_1_project_time(q,players->state_ticks);
  memcpy(&p->results[i],&p->h1->times[p->manager->current-1][i],4);
 }
 e=ssx3_gameplay_ordering_sort(p,10,0);if(e)return e;
 struct ssx3_game_mode_manager *m=p->manager;m->second_phase=m->first_phase;
 int qualified=p->ranks[selected]<=2;player->score_winner_178=(uint8_t)qualified;
 if(qualified){m->first_phase=m->current+1;if(m->current==3){m->enabled=1;m->first_phase=3;}}
 else {m->first_phase=m->current;p->h1->round2=1;p->h1->round3=1;}
 if(p->selection.session==0){
  int rank=p->ranks[selected];
  if(qualified){
   uint32_t gap=(uint32_t)p->results[1]-(uint32_t)p->results[0];
   if(rank==0&&((m->current<=1&&gap>600u)||(m->current==2&&gap>300u)||(m->current==3&&gap>180u))){e=handler_0_adjust_profile(characters,1);if(e)return e;}
   if(m->current==3)m->first_phase=m->second_phase=0;
  }else if(m->current<=1||(m->current==2&&rank>3)||(m->current==3&&rank==5)){
   e=handler_0_adjust_profile(characters,0);if(e)return e;
  }
 }
 if(m->current==3)m->rank_dirty_8a=1;
 players->humans[0]->effect_scalar_364=p->ranks[selected]==0?0.7f:p->ranks[selected]==1?0.35f:0.0f;return 0;
}
/* D1450/CF850: the multiplayer Race owner holds one ten-entry time row.
 * First two assignments are the real kind-1 selection snapshot; the other
 * eight come from the original ten-character shuffle, excluding those two. */
static int handler_8_start(struct ssx3_game_mode_process *p,struct ssx3_game_services_owner *services,const struct ssx3_game_services_data *data)
{
 if(!p||!p->manager||!p->h8||!services||!data||p->manager->selected!=8)return EINVAL;
 int present,e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 struct ssx3_game_mode_manager *m=p->manager;
 if(p->selected_start.executing)p->selected_start.touched=1;m->flag_d=0;m->flag_c=0;m->rank_dirty_8a=0;m->flag_e=1;m->flag_a=0;
 m->previous=0;m->source_mode=2;m->current=3;m->first_phase=m->second_phase=3;
 m->second_marker=-1;m->first_limit=4;m->second_limit=0;m->active=0;m->elapsed=0;m->round_value=0;m->flag_b=0;
 for(unsigned i=0;i<10;i++){p->h8->times[i]=0x09090909u;p->slots[i]=0;p->ranks[i]=p->results[i]=0x09090909;}
 p->counter_a=0;p->small_a=0;memset(p->player_status,0,sizeof p->player_status);
 for(unsigned i=0;i<2;i++){m->first_entries[i]=data->current_selections[i].character;m->second_entries[i]=data->current_selections[i].variant;}
 if(m->enabled==1){int32_t pool[10];for(int i=0;i<10;i++)pool[i]=i;
  e=handler_0_shuffle(p,pool,10);if(e)return e;
  unsigned out=2;for(unsigned i=0;i<10&&out<10;i++)if(pool[i]!=m->first_entries[0]&&pool[i]!=m->first_entries[1]){m->first_entries[out]=pool[i];m->second_entries[out++]=0;}
 }
 m->enabled=0;p->counter_a=0;p->small_a=0;return 0;
}
int ssx3_game_mode_select_race(struct ssx3_game_mode_process *p,int32_t category,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data)
{
 if(!p||!p->manager||!players||!services||!characters||!data)return EINVAL;
 if(p->selection.session<0||p->selection.session>2)return ENOTSUP;
 if(category!=0&&!(p->selection.session==2&&category>=6&&category<=13))return ENOTSUP;
 int present,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 /* CD870 resets the live previously selected owner before choosing the new one. */
 e=reset_handler(p,p->manager->selected);if(e)return e;
 p->manager->previous=category;p->manager->source_mode=p->selection.session;
 p->manager->selected=p->selection.session==2?8:1;p->manager->enabled=1;
 if(p->manager->selected==8)return handler_8_start(p,services,data);
 return ssx3_game_mode_handler1_start(p,players,services,characters,data);
}
/* CF720: capture this finisher before projecting other unfinished riders. */
int ssx3_game_mode_multiplayer_race_result(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,unsigned index)
{
 if(!p||!p->manager||!p->h8||!players)return EINVAL;
 if(p->manager->selected!=8||p->selection.session!=2)return ENOTSUP;
 if(players->player_count<0||players->player_count>6||index>=(unsigned)players->player_count||!players->players[index])return ERANGE;
 int ready,e=ssx3_gameplay_ordering_competitors_ready(players,&ready);if(e)return e;
 struct ssx3_player *player=players->players[index];
 if(ready&&(!player->player_class||!player->player_class->track_class))return ENODATA;
 if(!ready||!player->player_class->track_class(player)){
  uint32_t value=player->score_disqualified_4e0?0x57e40u:player->reset.value_4d8;
  p->h8->times[index]=value;p->player_status[index]=player->score_disqualified_4e0?1:0;memcpy(&p->results[index],&value,4);
 }
 if(!ready)return 0;
 int count=p->manager->first_limit+2;if(count<0||count>players->player_count||count>10)return ERANGE;
 for(int i=0;i<count;i++){
  struct ssx3_player *q=players->players[i];if(!q)return ENODATA;
  enum ssx3_numeric_order o=ssx3_native_original_compare_f32(q->contact_elapsed_4d0,0.0f);
  if((o==SSX3_NUM_LESS||o==SSX3_NUM_UNORDERED)&&(unsigned)i!=index)p->h8->times[i]=handler_1_project_time(q,players->state_ticks);
  memcpy(&p->results[i],&p->h8->times[i],4);
 }
 e=ssx3_gameplay_ordering_sort(p,10,0);if(e)return e;
 if(p->ranks[index]>2)player->score_winner_178=0;
 p->manager->rank_dirty_8a=1;return 0;
}
/* CD870, CFD90/D0180 and CF9D0/D0570. The previously selected owner is
 * reset before this dispatch and all accesses use the live service owners. */
static int challenge_selected(const struct ssx3_character_process *c,const struct ssx3_game_services_data *d,int ordinal,int32_t *out)
{
 int seen=0;*out=-1;
 for(int i=0;i<6;i++){unsigned k=c->active_selections[i];if(k>=6)return ERANGE;
  if(d->current_selections[k].identity>=0&&seen++==ordinal){*out=i;return 0;}}
 return ENODATA;
}
static int challenge_assign(struct ssx3_game_mode_manager *m,const struct ssx3_character_process *c,
 const struct ssx3_game_services_data *d,int32_t i,int variant)
{
 if(i<0||i>=6||c->active_selections[i]>=6)return ERANGE;
 unsigned k=c->active_selections[i];m->first_entries[i]=d->current_selections[k].character;
 if(variant)m->second_entries[i]=d->current_selections[k].variant;return 0;
}
/* 559E0 -> 4AB40/4AB00 reads the authoritative selections; the
 * distinct 51D60 participant assignments use the kind-1 snapshot. */
static int challenge_rank(const struct ssx3_character_process *c,int course,int event,int *rank)
{
 *rank=-1;if((c->active_selections[18]>>8)&255u)return 0;
 int32_t profile;if(!ssx3_character_selected_category(c,0,&profile))return ERANGE;
 if(profile<0||profile>=3)return 0;unsigned k=c->active_selections[0];if(k>=6)return ERANGE;
 int character=c->selections[k].character;if(character<0||character>=10)return ERANGE;
 struct ssx3_character_score *s=ssx3_character_score_for_event((struct ssx3_character_settings *)&c->profiles[profile][character],course,event);
 if(s)*rank=s->selection;return 0;
}
static int challenge_value(const struct ssx3_game_mode_process *p,int event,int difficulty,int word,uint16_t *out)
{
 if(event<6||event>11||difficulty<0||difficulty>2||word<0||word>=10)return ERANGE;
 *out=p->map_catalog.competition_events[3*(event-6)+difficulty][word];return 0;
}
static int handler_challenge_start(struct ssx3_game_mode_process *p,struct ssx3_game_services_owner *services,
 const struct ssx3_character_process *c,const struct ssx3_game_services_data *d)
{
 if(!p||!p->manager||!services||!c||!d)return EINVAL;
 int event=p->selection.event,session=p->selection.session,which=p->manager->selected,present=0,e=0;
 struct ssx3_game_mode_manager *m=p->manager;
 if((which==4&&!p->h4)||(which==5&&!p->h5)||(which==6&&!p->h6)||(which==7&&!p->h7))return ENODATA;
 if(which==5||which==6){
  e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
  e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
  if(p->selected_start.executing)p->selected_start.touched=1;m->current=1;m->first_limit=1;m->second_limit=0;m->first_marker=m->second_marker=-1;
  m->first_phase=m->second_phase=1;m->elapsed=0;m->round_value=0;m->active=0;
  m->enabled=0;m->flag_a=which==6;m->flag_b=m->flag_c=m->flag_d=0;m->flag_e=1;m->rank_dirty_8a=0;
  if(which==6){int32_t seconds;e=handler_0_round_seconds(p,1,&seconds);if(e)return e;uint32_t ticks=(uint32_t)seconds*60u;memcpy(&m->elapsed,&ticks,4);handler_0_reset_shared(p);}
  else {for(unsigned i=0;i<10;i++){p->slots[i]=0;p->ranks[i]=p->results[i]=0x09090909;}p->counter_a=0;p->small_a=0;memset(p->player_status,0,sizeof p->player_status);}
  int32_t first;e=challenge_selected(c,d,0,&first);if(e)return e;
  if(session==2){int32_t second;e=challenge_selected(c,d,1,&second);if(e)return e;m->first_limit=0;
   e=challenge_assign(m,c,d,first,1);if(e)return e;return challenge_assign(m,c,d,second,1);}
  for(unsigned i=0;i<10;i++)m->first_entries[i]=-1;
  e=challenge_assign(m,c,d,first,0);if(e)return e;
  if(first>=9||p->selection.course<0||p->selection.course>=23)return ERANGE;
  int character=m->first_entries[first],peak=p->map_catalog.course_peak[(unsigned)p->selection.course];
  m->first_entries[first+1]=peak==0?(character==3?5:3):peak==1?(character==7?4:7):peak==2?(character==8?6:8):3;
  m->second_entries[first+1]=0;return 0;
 }
 e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 e=ssx3_game_services_kind_access(services,8,&present);if(e)return e;
 if(p->selected_start.executing)p->selected_start.touched=1;m->current=1;m->previous=event;m->first_limit=m->second_limit=0;
 if(which==4){m->first_marker=event+8;m->second_marker=event==6?0:event==7?3:4;m->flag_b=0;}
 else {m->first_marker=event+5;m->second_marker=event==9?5:event==10?6:4;}
 int rank;e=challenge_rank(c,m->first_marker,event,&rank);if(e)return e;
 int difficulty=rank==3?1:((rank==1||rank==2||(which==7&&rank==0))?2:0);
 uint16_t target,timer;e=challenge_value(p,event,difficulty,2,&target);if(e)return e;
 uint32_t value=(uint32_t)target*(which==4?60u:100u);int32_t signed_value;memcpy(&signed_value,&value,4);
 if(which==4){p->h4->target=signed_value;p->h4->difficulty=(int16_t)difficulty;p->h4->count=0;m->elapsed=m->round_value=signed_value;}
 else {p->h7->target=signed_value;p->h7->difficulty=(int16_t)difficulty;p->h7->count=0;m->round_value=signed_value;
  e=challenge_value(p,event,difficulty,3,&timer);if(e)return e;value=(uint32_t)timer*60u;memcpy(&m->elapsed,&value,4);}
 m->first_phase=m->second_phase=2;
 if(which==4){for(unsigned i=0;i<10;i++){p->slots[i]=0;p->ranks[i]=p->results[i]=0x09090909;}p->counter_a=0;p->small_a=0;memset(p->player_status,0,sizeof p->player_status);}
 else handler_0_reset_shared(p);
 for(unsigned i=0;i<10;i++)m->first_entries[i]=-1;
 int32_t first;e=challenge_selected(c,d,0,&first);if(e)return e;e=challenge_assign(m,c,d,first,0);if(e)return e;
 m->active=0;m->enabled=0;m->flag_a=1;m->flag_b=which==7;m->flag_c=m->flag_d=m->flag_e=m->rank_dirty_8a=0;
 p->counter_a=0;p->small_a=0;return 0;
}
int ssx3_game_mode_select_challenge(struct ssx3_game_mode_process *p,struct ssx3_game_services_owner *services,
 const struct ssx3_character_process *c,const struct ssx3_game_services_data *d)
{
 if(!p||!p->manager||!services||!c||!d)return EINVAL;
 int event=p->selection.event,session=p->selection.session,which;
 if(session<0||session>2)return ENOTSUP;
 if(event==4)which=5;else if(event==5)which=6;
 else if(session!=2&&event>=6&&event<=8)which=4;
 else if(session!=2&&event>=9&&event<=11)which=7;else return ENOTSUP;
 int present=0,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 e=reset_handler(p,p->manager->selected);if(e)return e;
 p->manager->previous=event;p->manager->source_mode=session;p->manager->selected=which;p->manager->enabled=1;
 return handler_challenge_start(p,services,c,d);
}
/* CFBD0 / CFF70 / D0370 / D0780: result virtuals use the Player's
 * retained elapsed time and genuine Rider Metrics snapshot. */
int ssx3_game_mode_challenge_result(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,struct ssx3_character_process *c,const struct ssx3_game_services_data *d,unsigned index)
{
 if(!p||!p->manager||!players||!services)return EINVAL;
 if((p->manager->selected==5||p->manager->selected==6)&&(!c||!d))return EINVAL;
 if(players->player_count<0||players->player_count>6||index>=(unsigned)players->player_count||!players->players[index])return ERANGE;
 struct ssx3_game_mode_manager *m=p->manager;struct ssx3_player *q=players->players[index];int e,present;
 if(m->selected==6)return ssx3_game_mode_update_total_ranking(p,players,services,d,index);
 if(m->selected==4||m->selected==7){
  int which=m->selected;if((which==4&&!p->h4)||(which==7&&!p->h7)||!q->metrics)return ENODATA;
  e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
  if(which==4){
   uint32_t v=q->reset.value_4d8;memcpy(&p->results[index],&v,4);m->rank_dirty_8a=1;
   if(q->score_disqualified_4e0){p->results[index]=360000;q->score_winner_178=0;m->first_phase=1;p->player_status[index]=1;return 0;}
   if((uint32_t)p->h4->target<v){q->score_winner_178=0;m->first_phase=1;p->player_status[index]=0;return 0;}
   q->score_winner_178=1;m->enabled=1;uint16_t gold,silver;
   e=challenge_value(p,p->selection.event,2,2,&gold);if(e)return e;
   e=challenge_value(p,p->selection.event,1,2,&silver);if(e)return e;
   p->ranks[index]=v<=(uint32_t)gold*60u?0:((uint32_t)silver*60u<v)+1;return 0;
  }
  int32_t score=q->metrics->statistics.total_score;
  if(q->score_disqualified_4e0){p->results[index]=0;m->first_phase=1;q->score_winner_178=0;p->player_status[index]=1;m->rank_dirty_8a=1;return 0;}
  p->results[index]=score;
  if(score<m->round_value){q->score_winner_178=0;m->first_phase=1;p->player_status[index]=0;m->rank_dirty_8a=1;return 0;}
  uint16_t gold,silver;e=challenge_value(p,p->selection.event,2,2,&gold);if(e)return e;
  e=challenge_value(p,p->selection.event,1,2,&silver);if(e)return e;
  q->score_winner_178=1;m->enabled=1;p->ranks[index]=score>=(int32_t)gold*100?0:(score<(int32_t)silver*100)+1;m->rank_dirty_8a=1;return 0;
 }
 if(m->selected!=5||!p->h5)return ENOTSUP;
 int ready;e=ssx3_gameplay_ordering_competitors_ready(players,&ready);if(e)return e;
 if(ready&&(!q->player_class||!q->player_class->track_class))return ENODATA;
 if(!ready||!q->player_class->track_class(q)){
  uint32_t v=q->score_disqualified_4e0?360000u:q->reset.value_4d8;memcpy(&p->results[index],&v,4);p->player_status[index]=q->score_disqualified_4e0?1:0;
 }
 if(!ready||!q->view_icon_class)return 0;
 e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 if(p->selection.session==2){e=ssx3_gameplay_ordering_sort(p,10,0);if(e)return e;m->rank_dirty_8a=1;
  unsigned winner=(uint32_t)p->results[1]<=(uint32_t)p->results[0];if(index!=winner)q->score_winner_178=0;return 0;}
 if(m->first_limit>=players->player_count||m->first_limit>=6)return ERANGE;
 for(int i=0;i<=m->first_limit;i++){struct ssx3_player *other=players->players[i];if(!other)return ENODATA;
  enum ssx3_numeric_order o=ssx3_native_original_compare_f32(other->contact_elapsed_4d0,0.0f);
  if(o==SSX3_NUM_LESS||o==SSX3_NUM_UNORDERED){uint32_t v=handler_1_project_time(other,players->state_ticks);memcpy(&p->results[i],&v,4);}}
 e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 int32_t first;e=challenge_selected(c,d,0,&first);if(e)return e;
 m->rank_dirty_8a=1;e=ssx3_gameplay_ordering_sort(p,10,0);if(e)return e;
 if(p->ranks[first]==0&&!q->score_disqualified_4e0){q->score_winner_178=1;m->second_phase=m->first_phase;m->first_phase=0;m->enabled=1;}
 else q->score_winner_178=0;return 0;
}
int ssx3_game_mode_challenge_count(const struct ssx3_game_mode_process *p,uint16_t *count)
{
 if(!p||!p->manager||!count)return EINVAL;
 if(p->manager->selected==4&&p->h4)*count=p->h4->count;
 else if(p->manager->selected==7&&p->h7)*count=p->h7->count;else return ENOTSUP;
 return 0;
}
/* CFD00 / D0920: the penalty counter is unsigned at the table access and
 * increments with 16-bit wrap after a reached course17..21 threshold. */
static int challenge_threshold(struct ssx3_game_mode_process *p,const struct ssx3_player_manager *players,int *accepted)
{
 struct ssx3_game_mode_manager *m=p->manager;int which=m->selected;
 if(!players->gameplay||!players->gameplay->process||!players->gameplay->process->frontend||!players->gameplay->process->frontend->services)return ENODATA;
 struct ssx3_game_services_owner *s=players->gameplay->process->frontend->services;int present,e=ssx3_game_services_kind_access(s,0,&present);if(e)return e;
 *accepted=1;if(p->selection.course<17||p->selection.course>=22)return 0;
 if((which==4&&!p->h4)||(which==7&&!p->h7))return ENODATA;
 int difficulty=which==4?p->h4->difficulty:p->h7->difficulty;
 uint16_t count=which==4?p->h4->count:p->h7->count;
 if(p->selection.event<6||p->selection.event>11||difficulty<0||difficulty>2)return ERANGE;
 unsigned word=(unsigned)(3*(p->selection.event-6)+difficulty)*10u+4u+count;
 /* The next data belong to other native globals. Retain the refusal until
  * their live producers are admitted; do not substitute serialized bytes. */
 if(word>=220)return ENOTSUP;
 uint32_t penalty;
 if(word<180)penalty=p->map_catalog.competition_events[word/10][word%10];
 else if((word-180)&1u){int16_t v=p->map_catalog.lodge_targets[(word-180)/2];uint16_t bits;memcpy(&bits,&v,2);penalty=bits;}
 else penalty=p->map_catalog.lodge_interleaved[(word-180)/2];
 if(penalty){if(players->player_count<1||!players->players[0]||!players->players[0]->metrics)return ENODATA;
  uint32_t payload;
  if(which==4){uint32_t time=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(players->state_ticks),-0x1.111112p-6f));payload=0u-penalty-time;}
  else payload=(uint32_t)players->players[0]->metrics->live_score-penalty*100u;
  int32_t number,slot;memcpy(&number,&payload,4);
  e=ssx3_rider_metrics_hud_number(players->players[0]->metrics,which==4?42:43,number,5.0f,0,&slot);if(e)return e;
 }
 if(which==4)p->h4->count++;else p->h7->count++;return 0;
}

/* CE510: two-human competition, virtual setup of handler 9. */
static int handler_9_start(struct ssx3_game_mode_process *p,struct ssx3_game_services_owner *services,const struct ssx3_game_services_data *data)
{
 if(!p||!p->manager||!p->h9||!services||!data||p->manager->selected!=9)return EINVAL;
 int present,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 struct ssx3_game_mode_manager *m=p->manager;
 if(p->selected_start.executing)p->selected_start.touched=1;m->enabled=0;m->flag_d=0;m->flag_c=0;m->rank_dirty_8a=0;m->flag_e=1;m->flag_a=1;
 m->current=3;m->first_marker=-1;m->first_phase=m->second_phase=3;m->second_marker=-1;
 m->first_limit=0;m->second_limit=0;m->active=0;
 int32_t seconds;e=handler_0_round_seconds(p,3,&seconds);if(e)return e;
 uint32_t ticks=(uint32_t)seconds*60u;memcpy(&m->elapsed,&ticks,4);m->round_value=0;m->flag_b=0;
 for(unsigned i=0;i<10;i++)m->first_entries[i]=-1;
 handler_0_reset_shared(p);
 for(unsigned i=0;i<2;i++){m->first_entries[i]=data->current_selections[i].character;m->second_entries[i]=data->current_selections[i].variant;}
 p->h9->counts[0]=p->h9->counts[1]=0;p->counter_a=0;p->small_a=0;return 0;
}
/* CF1B0: record this Player; only the last ready finish sorts both scores. */
int ssx3_game_mode_multiplayer_competition_result(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,unsigned index)
{
 if(!p||!p->manager||!p->h9||!players)return EINVAL;
 if(p->manager->selected!=9||p->selection.session!=2)return ENOTSUP;
 if(index>=2||index>=(unsigned)players->player_count||!players->players[index])return ERANGE;
 struct ssx3_player *player=players->players[index];
 int e=ssx3_gameplay_ordering_record_total(p,index,player);if(e)return e;
 int ready;e=ssx3_gameplay_ordering_competitors_ready(players,&ready);if(e||!ready)return e;
 p->manager->enabled=1;p->manager->rank_dirty_8a=1;
 e=ssx3_gameplay_ordering_sort(p,2,1);if(e)return e;
 if(p->ranks[index]>0)player->score_winner_178=0;return 0;
}
/* CD870 event12 -> CE890. The selection lookup is performed twice by
 * Source; no service getter occurs between the two lookups. */
static int handler2_start(struct ssx3_game_mode_process *p,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,
 const struct ssx3_game_services_data *data)
{
 if(!p||!p->manager||!services||!characters||!data)return EINVAL;
 int present=0,e=0;struct ssx3_game_mode_manager *m=p->manager;
 if(!p->h2)return ENODATA;
 e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
 if(p->selected_start.executing)p->selected_start.touched=1;m->current=1;m->flag_e=1;m->first_limit=m->second_limit=0;
 for(unsigned i=0;i<10;i++)m->first_entries[i]=-1;
 int32_t selected;e=ssx3_gameplay_ordering_first_selected(characters,data,&selected);if(e)return e;
 if(selected<0||selected>=6)return ERANGE;
 uint32_t mapped=characters->active_selections[selected];if(mapped>=6)return ERANGE;
 int32_t character=data->current_selections[mapped].character;
 e=ssx3_gameplay_ordering_first_selected(characters,data,&selected);if(e)return e;
 if(selected<0||selected>=10)return ERANGE;
 m->first_entries[selected]=character;handler_0_reset_shared(p);
 m->second_marker=-1;m->first_phase=m->second_phase=1;
 m->elapsed=m->round_value=0;m->active=0;
 m->enabled=m->flag_a=m->flag_b=m->flag_c=m->flag_d=0;m->rank_dirty_8a=1;
 p->counter_a=0;p->small_a=0;return 0;
}
int ssx3_game_mode_select_event12(struct ssx3_game_mode_process *p,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,
 const struct ssx3_game_services_data *data)
{
 if(!p||!p->manager||!services||!characters||!data)return EINVAL;
 if(p->selection.session<0||p->selection.session>2)return ENOTSUP;
 int present=0,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 e=reset_handler(p,p->manager->selected);if(e)return e;
 p->manager->previous=12;p->manager->source_mode=p->selection.session;p->manager->selected=p->selection.session==2?8:2;p->manager->enabled=1;
 return p->manager->selected==8?handler_8_start(p,services,data):handler2_start(p,services,characters,data);
}
int ssx3_game_mode_select_handler2(struct ssx3_game_mode_process *p,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,
 const struct ssx3_game_services_data *data)
{
 if(!p||!p->manager||!services||!characters||!data)return EINVAL;
 if(p->selection.event!=12||p->selection.session<0||p->selection.session>2)return ENOTSUP;
 return ssx3_game_mode_select_event12(p,services,characters,data);
}
/* CD870: competition events1..3 select handler0 or multiplayer handler9.
 * Other branches remain with their own native method owners. */
int ssx3_game_mode_select_handler0(struct ssx3_game_mode_process *p,int32_t category,
 struct ssx3_player_manager *players,struct ssx3_game_services_owner *services,
 const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data)
{
 if(!p||!p->manager||!players||!services||!characters||!data)return EINVAL;
 if(category<1||category>3)return ERANGE;
 int present,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 e=reset_handler(p,p->manager->selected);if(e)return e;
 p->manager->previous=category;p->manager->source_mode=p->selection.session;
 p->manager->selected=p->selection.session==2?9:0;p->manager->enabled=1;
 if(p->manager->selected==9)return handler_9_start(p,services,data);
 return ssx3_game_mode_handler0_start(p,players,services,characters,data);
}

#include "services/modes/mode_result_service.h"
#include "services/modes/mode_rank_award.h"
#include "gameplay/awards/apply.h"
#include "gameplay/awards/complete.h"
#include "replay/replay_owner.h"
int ssx3_rider_award_grant_other(struct ssx3_rider_award_services *,int32_t,int32_t,unsigned);
int ssx3_game_services_scores_borrow_marshaled(struct ssx3_game_services_owner *,struct ssx3_game_score_entry (**)[5]);
static int start_selected_dispatch(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data)
{
 if(!p||!p->published||p->partial||p->published!=p->manager||!players||!services||!characters||!data)return ENODATA;
 ssx3_diagnostic("mode session=%d category=%d event=%d course=%d handler=%d",
  p->selection.session,p->selection.category,p->selection.event,p->selection.course,p->manager->selected);
 int e=0;switch(p->manager->selected){
 case 0:e=handler_0_start_inner(p,players,services,characters,data);break;
 case 1:e=handler1_start_inner(p,players,services,characters,data);break;
 case 2:e=handler2_start(p,services,characters,data);break;
 case 4:case 5:case 6:case 7:e=handler_challenge_start(p,services,characters,data);break;
 case 8:e=handler_8_start(p,services,data);break;
 case 9:e=handler_9_start(p,services,data);break;
 default:return ENOTSUP;}
 if(e){ssx3_diagnostic("mode start error=%d",e);return e;}
 const int32_t *r=p->manager->first_entries;
 ssx3_diagnostic("mode roster=%d,%d,%d,%d,%d,%d limits=%d/%d",r[0],r[1],r[2],r[3],r[4],r[5],p->manager->first_limit,p->manager->second_limit);
 p->counter_a=0;p->small_a=0;return 0;
}
int ssx3_game_mode_start_selected_owned_continue(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data,
 const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!retained||!out)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||!caller)return EINVAL;
 *retained=p->selected_start.caller==caller;
 if(p->selected_start.caller){if(!*retained)return EBUSY;out->operation_error=p->selected_start.error;return p->selected_start.error?p->selected_start.error:EBUSY;}
 if(!p->published||p->partial||p->published!=p->manager||!players||!services||!characters||!data)return ENODATA;
 switch(p->manager->selected){case 0:case 1:case 2:case 4:case 5:case 6:case 7:case 8:case 9:break;default:return ENOTSUP;}
 p->selected_start.caller=caller;p->selected_start.selected=p->manager->selected;p->selected_start.executing=1;
 int e=start_selected_dispatch(p,players,services,characters,data);p->selected_start.executing=0;
 if(e){if(p->selected_start.touched){p->selected_start.error=e;*retained=1;out->operation_error=e;}else memset(&p->selected_start,0,sizeof p->selected_start);return e;}
 memset(&p->selected_start,0,sizeof p->selected_start);out->completed=1;return 0;
}
int ssx3_game_mode_start_selected_owned_abort_continue(struct ssx3_game_mode_process *p,const void *caller,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||!caller)return EINVAL;
 if(p->selected_start.caller!=caller){out->completed=1;return 0;}
 out->operation_error=p->selected_start.error;if(p->selected_start.executing)return EBUSY;
 memset(&p->selected_start,0,sizeof p->selected_start);out->completed=1;return 0;
}
int ssx3_game_mode_start_selected(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};return ssx3_game_mode_start_selected_owned_continue(p,players,services,characters,data,p,&retained,&out);}
int ssx3_game_mode_select_event_owned_continue(struct ssx3_game_mode_process *p,int32_t event,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data,
 const void *caller,int *retained,struct ssx3_sound_cancel_outcome *out)
{
 if(!retained||!out)return EINVAL;*retained=0;*out=(struct ssx3_sound_cancel_outcome){0};if(!p||!caller)return EINVAL;
 if(p->selected_start.caller){if(p->selected_start.caller!=caller)return EBUSY;*retained=1;out->operation_error=p->selected_start.error;return p->selected_start.error?p->selected_start.error:EBUSY;}
 if(!p->manager||p->published!=p->manager||!players||!services||!characters||!data)return EINVAL;
 if(p->selection.session<0||p->selection.session>2)return ENOTSUP;
 int32_t selected;
 if(p->selection.session==2)selected=event>=1&&event<=3?9:event==4?5:event==5?6:8;
 else {static const int8_t targets[13]={1,0,0,0,5,6,4,4,4,7,7,7,2};
  if(event<0||event>=13)return ENOTSUP;selected=targets[event];}
 int present=0,e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
 e=reset_handler(p,p->manager->selected);if(e)return e;
 p->manager->previous=event;p->manager->source_mode=p->selection.session;p->manager->selected=selected;p->manager->enabled=1;
 e=ssx3_game_mode_start_selected_owned_continue(p,players,services,characters,data,caller,retained,out);
 if(e&&!*retained){p->selected_start.caller=caller;p->selected_start.selected=selected;p->selected_start.touched=1;p->selected_start.error=e;*retained=1;out->operation_error=e;}
 return e;
}
int ssx3_game_mode_select_event(struct ssx3_game_mode_process *p,int32_t event,struct ssx3_player_manager *players,
 struct ssx3_game_services_owner *services,const struct ssx3_character_process *characters,const struct ssx3_game_services_data *data)
{int retained=0;struct ssx3_sound_cancel_outcome out={0};return ssx3_game_mode_select_event_owned_continue(p,event,players,services,characters,data,p,&retained,&out);}
int ssx3_game_mode_selected_handler(const struct ssx3_game_mode_process *p,int32_t *out)
{if(!p||!out)return EINVAL;if(!p->published||p->partial||p->published!=p->manager)return ENODATA;*out=p->published->selected;return 0;}
/* CD9F0's handler-0 path. scores and words borrow the actual kind-8 and
 * kind-13 singletons; callers obtain them from their real service owner. */
int ssx3_game_mode_handler0_submit_result(struct ssx3_game_mode_process *p,struct ssx3_player_manager *players,
 struct ssx3_rider_award_services *awards,struct ssx3_game_services_data *data,
 const struct ssx3_frontend_rules *rules,struct ssx3_ui_locale *locale,const struct ssx3_native_replay *replay,
 unsigned player,const struct ssx3_game_result *stats)
{
 if(!p||!p->manager||!players||!awards||!awards->services||!awards->characters||!data||!rules||!replay||!stats||player>=10)return EINVAL;
 int e=ssx3_game_mode_handler0_result(p,players,awards->services,awards->characters,data,player);if(e)return e;
 int present;e=ssx3_game_services_kind_access(awards->services,0,&present);if(e)return e;
 int course=p->selection.course;if(course<0||course>=23)return ERANGE;
 if(p->map_catalog.course_id[course]>=17)return 0;
 if(replay->state!=0&&replay->state<10)return 0;
 e=ssx3_game_services_kind_access(awards->services,8,&present);if(e)return e;
 struct ssx3_game_score_entry (*scores)[5]=NULL;e=ssx3_game_services_scores_borrow_marshaled(awards->services,&scores);if(e)return e;if(!scores)return ENODATA;
 int32_t score=p->results[player];
 e=ssx3_mode_result_submit(awards->services,data,awards->characters,scores,&p->selection,&p->map_catalog,rules,locale,player,stats,(uint32_t)score);if(e)return e;
 if(player==0){
  int32_t profile;if(!ssx3_character_selected_category(awards->characters,0,&profile)||profile<0||profile>=3||awards->characters->active_selections[0]>=6)return ERANGE;
  int character=awards->characters->selections[awards->characters->active_selections[0]].character;if(character<0||character>=10)return ERANGE;
  e=ssx3_game_services_kind_access(awards->services,13,&present);if(e)return e;
  int complete;
  e=ssx3_game_services_finish_all_perfect(awards->services,awards->catalog,awards->characters,profile,character,&complete);if(e)return e;
  if(complete&&!(awards->characters->profiles[profile][character].summary&1)){
   e=ssx3_rider_award_grant_other(awards,profile,character,0);if(e)return e;
  }
 }
 if(p->manager->rank_dirty_8a)return ssx3_mode_result_publish_rank(awards,data,&p->selection,replay,player,p->ranks[player],score);
 return 0;
}

int ssx3_game_mode_transition_delta(const struct ssx3_game_mode_process *p,int32_t *delta)
{
 if(!p||!delta||!p->manager||p->partial||p->published!=p->manager)return ENODATA;
 uint32_t bits=(uint32_t)p->manager->first_limit-(uint32_t)p->manager->second_limit;
 memcpy(delta,&bits,sizeof bits);return 0;
}
int ssx3_game_mode_transition_assignment(const struct ssx3_game_mode_process *p,unsigned index,int32_t *character,int32_t *variant)
{
 if(!p||!character||!variant||!p->manager||p->partial||p->published!=p->manager)return ENODATA;
 if(index>=10)return ERANGE;
 *character=p->manager->first_entries[index];*variant=p->manager->second_entries[index];return 0;
}
/* Source manager +70/+74: next and previous round, retained by the owner. */
int ssx3_game_mode_restore_round(struct ssx3_game_mode_process *p)
{
 if(!p||!p->published||p->partial||p->published!=p->manager)return ENODATA;
 if(p->selected_start.caller)return EBUSY;
 p->published->first_phase=p->published->second_phase;return 0;
}
int ssx3_game_mode_round_phases(const struct ssx3_game_mode_process *p,int32_t *next,int32_t *previous)
{
 if(!p||!next||!previous)return EINVAL;
 if(!p->published||p->partial||p->published!=p->manager)return ENODATA;
 *next=p->published->first_phase;*previous=p->published->second_phase;return 0;
}
