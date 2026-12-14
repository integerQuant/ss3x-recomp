#include "grid/actors/actor_binding.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/objects/class5_owner.h"
#include "grid/objects/class9_owner.h"
#include "grid/class4/owner.h"
#include "grid/objects/basic_owner.h"
#include "grid/class4/controller.h"
#include "grid/motion/roller_controller.h"
#include "player/state/owner.h"
#include "grid/class4/attachments.h"
#include "scripts/world/process.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "player/manager/manager.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
/* 1E6CA0 reads the live PlayerManager entry selected by Player virtual +18.
 * The first qualifying Human stores its index but still declines the event. */
static int custom_notify(struct ssx3_grid_class4_controller *c,struct ssx3_player *player,int *allowed)
{
 if(!c||!player||!allowed)return EINVAL;*allowed=0;int32_t index=player->selection_index;
 if(c->custom_player>=0){if(c->custom_player==index)*allowed=c->custom_arrived!=0;return 0;}
 if(!c->process||!c->process->gameplay||!c->process->gameplay->players)return ENODATA;
 struct ssx3_player_manager *m=c->process->gameplay->players;
 if(!m->constructed||index<0||index>=6||!m->players[index])return ENODATA;
 struct ssx3_player *selected=m->players[index];if(selected->manager_owner!=m)return EINVAL;
 if(selected->view_icon_class)c->custom_player=index;return 0;
}
/* 1DC4C0 uses the real process frequency and Source conversion. */
int ssx3_grid_actor_collision_delay(struct ssx3_grid_actor *actor,float seconds)
{
 if(!actor||!actor->bound)return EINVAL;
 if(actor->kind==SSX3_GRID_ACTOR_DISABLED&&actor->disabled)return 0; /* 1D6970 */
 if(actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&actor->hidden_paths)return 0;
 if(actor->kind==SSX3_GRID_ACTOR_CLASS5&&actor->class5)return actor->class5->retiring?EBUSY:actor->class5->failure;
 if(actor->kind==SSX3_GRID_ACTOR_CLASS9&&actor->class9)return actor->class9->retiring?EBUSY:actor->class9->failure;
 if(actor->kind==SSX3_GRID_ACTOR_CLASS15&&actor->class15)return 0; /* 1D6970 */
 if(actor->kind==SSX3_GRID_ACTOR_CLASS0&&actor->class0){struct ssx3_grid_class0_actor *a=actor->class0;
  if(a->retiring)return EBUSY;if(a->init_failure)return a->init_failure;if(a->controller_error)return a->controller_error;if(a->update_failure)return a->update_failure;int32_t frequency;
  int e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)return e;
  double ticks=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(frequency),seconds);
  uint32_t bits=ssx3_native_pc24_integer_low_word(ticks);memcpy(&a->countdown,&bits,4);return 0;}
 if(actor->kind==SSX3_GRID_ACTOR_CLASS14&&actor->class14){if(actor->class14->retiring)return EBUSY;int32_t frequency;
  int e=ssx3_native_game_process_frequency(actor->class14->process,&frequency);if(e)return e;
  double ticks=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(frequency),seconds);
  uint32_t bits=ssx3_native_pc24_integer_low_word(ticks);memcpy(&actor->class14->countdown,&bits,4);return 0;}
 /* Rail vtable +A0 is 1D6970: RET 4. */
 if(actor->rail&&(actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL))return 0;
 struct ssx3_grid_class4_actor *a=actor->kind==SSX3_GRID_ACTOR_CLASS4?actor->class4:
  actor->kind==SSX3_GRID_ACTOR_BASIC&&actor->basic?&actor->basic->base:NULL;
 if(!a)return ENOTSUP;int32_t frequency;
 int e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)return e;
 double ticks=ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(frequency),seconds);
 uint32_t bits=ssx3_native_pc24_integer_low_word(ticks);memcpy(&a->countdown_1c,&bits,4);return 0;
}

/* 1DC440 with the actual type-2 controller callbacks or no controller. */
int ssx3_grid_actor_collision_notify(struct ssx3_grid_actor *actor,struct ssx3_player *player,
 const struct ssx3_world_contact *contact,const struct ssx3_player_impact *impact)
{
 if(!actor||!actor->bound||!player)return EINVAL;
 if(actor->kind==SSX3_GRID_ACTOR_DISABLED&&actor->disabled)return 0; /* 1D6960 / 1D7500 */
 if(actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&actor->hidden_paths)return 0;
 if(actor->kind==SSX3_GRID_ACTOR_CLASS5&&actor->class5)return actor->class5->retiring?EBUSY:actor->class5->failure;
 if(actor->kind==SSX3_GRID_ACTOR_CLASS9&&actor->class9)return ssx3_grid_class9_notify(actor->class9,impact);
 if(actor->kind==SSX3_GRID_ACTOR_CLASS15&&actor->class15)return 0; /* 1D6960 */
 if(actor->kind==SSX3_GRID_ACTOR_CLASS0&&actor->class0){struct ssx3_grid_class0_actor *a=actor->class0;
  if(a->retiring)return EBUSY;if(a->init_failure)return a->init_failure;if(a->controller_error)return a->controller_error;if(a->update_failure)return a->update_failure;
  if(actor->source_class==0)return 0; /* 1E3710 */
  if(actor->source_class!=17&&actor->source_class!=13)return ENOTSUP;
  if(a->attachments&&a->attachments->controller&&a->attachments->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ssx3_grid_roller_reset(a->attachments->controller,impact);
  if(a->attachments&&a->attachments->controller&&a->attachments->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM){int allowed,e=custom_notify(a->attachments->controller,player,&allowed);if(e||!allowed)return e;}
  if(a->attachments&&a->attachments->controller&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT)return ENOTSUP;
  if(a->countdown>=1)return 0;int32_t frequency;int e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)return e;
  a->countdown=frequency/2;if(!a->script||!a->process->gameplay)return ENODATA;
  return ssx3_wscript_object_collision(a->script,player,contact,impact,a->process->gameplay);} /* 1DC440 */
 if(actor->kind==SSX3_GRID_ACTOR_CLASS14&&actor->class14){struct ssx3_grid_class14_actor *a=actor->class14;
  if(a->retiring)return EBUSY;
  if(a->attachments&&a->attachments->controller&&a->attachments->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ssx3_grid_roller_reset(a->attachments->controller,impact);
  if(a->attachments&&a->attachments->controller&&a->attachments->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM){int allowed,e=custom_notify(a->attachments->controller,player,&allowed);if(e||!allowed)return e;}
  if(a->attachments&&a->attachments->controller&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT)return ENOTSUP;
  if(a->countdown>=1)return 0;int32_t frequency;int e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)return e;
  a->countdown=frequency/2;if(!a->script||!a->process->gameplay)return ENODATA;
  return ssx3_wscript_object_collision(a->script,player,contact,impact,a->process->gameplay);}
 /* Rail vtable +9C is 1D6960: RET 12. */
 if(actor->rail&&(actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL))return 0;
 struct ssx3_grid_class4_actor *a=actor->kind==SSX3_GRID_ACTOR_CLASS4?actor->class4:
  actor->kind==SSX3_GRID_ACTOR_BASIC&&actor->basic?&actor->basic->base:NULL;
 if(!a)return ENOTSUP;
 if(a->attachments&&a->attachments->controller){
  /* Type-2 +24 is 1E6E10 (no effect); +20 is 1E6E00 (true).
   * 12B600 reads Human virtual +18, the live selection index. */
  if(a->attachments->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ssx3_grid_roller_reset(a->attachments->controller,impact);
  if(a->attachments->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM){int allowed,e=custom_notify(a->attachments->controller,player,&allowed);if(e||!allowed)return e;}
  else if(a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT)return ENOTSUP;
  (void)player->selection_index;
 }
 if(a->countdown_1c>=1)return 0;
 int32_t frequency;int e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)return e;
 a->countdown_1c=frequency/2;
 if(!a->script||!a->process->gameplay)return ENODATA;
 return ssx3_wscript_object_collision(a->script,player,contact,impact,a->process->gameplay);
}
