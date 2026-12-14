#include "physics/control/input.h"
#include "physics/control/human.h"
#include "player/state/lifecycle.h"
#include "gameplay/session/owner.h"
#include "replay/replay_owner.h"
#include "frontend/ui/input.h"
#include "services/numeric/renderer_numeric.h"
#include "input/process_input.h"
#include "player/physics/step.h"
#include "player/manager/manager.h"
#include "replay/player_causal_input.h"
#include <string.h>
#include <errno.h>

enum field_kind {TEST,AXIS,FIRST_FOUR,FIRST_FIFTEEN,DIRECTION};
float ssx3_player_input_axis6(uint32_t word,unsigned shift)
{
 uint32_t bits=(word>>shift)&63u;int32_t value=bits&32u?(int32_t)bits-64:(int32_t)bits;
 return ssx3_native_original_div_f32(ssx3_native_original_i32_f32(value),31.0f);
}
struct input_field {uint8_t kind,action,word,shift,width;};
#define B(action,shift) {TEST,action,0,shift,1}
#define A(action,word,shift) {AXIS,action,word,shift,6}
/* Each row retains the source's evaluation order, including first-match
 * action scans. No expression is evaluated for an unused submode field. */
static const struct input_field mode0[]={
 B(0x2e,12),B(0x19,13),B(0x11,14),B(0x12,15),B(0x13,16),B(0x14,17),B(5,18),B(6,19),
 A(0,0,20),A(1,0,26),A(2,1,0),A(3,1,6)};
static const struct input_field mode1[]={
 B(0x2e,12),B(0x13,13),B(0x14,14),B(0x11,16),B(0x12,15),B(0x16,17),
 A(0x17,0,24),A(0,0,18),A(3,1,0),A(4,1,6)};
static const struct input_field mode2[]={
 B(0x2e,12),B(0x12,13),B(0x14,14),A(8,0,15),A(9,0,21),A(7,1,0),A(0x17,1,6)};
static const struct input_field mode3[]={B(0x2e,12),B(0x13,13),B(0x14,14),A(0,0,15),A(0x17,0,21)};
static const struct input_field mode4[]={
 B(0x2e,12),B(0x19,13),B(5,14),B(6,15),{FIRST_FIFTEEN,0,0,16,8},A(0,0,24),A(1,1,0)};
static const struct input_field mode5[]={
 B(0x2e,12),B(0x19,13),B(0x15,14),B(0xc,15),{FIRST_FIFTEEN,0,0,16,8},
 A(0xe,0,24),A(0xf,1,0),A(0xb,1,12),A(0xa,1,6),{DIRECTION,3,1,18,2}};
static const struct input_field mode6[]={A(0x1a,0,12)};
static const struct input_field mode7[]={
 B(0x2e,12),B(0x11,13),B(0x12,14),B(0x13,15),B(0x14,16),{FIRST_FOUR,0,0,17,8},
 A(0x17,0,25),A(0xd,1,0),A(3,1,6)};
static const struct input_field mode8[]={B(0x2e,12),B(0x10,13)};
static const struct input_field mode10[]={A(0,0,12)};
static const struct input_field mode11[]={B(0x2e,12),B(0x19,13),A(0x18,0,14)};
static const struct input_field mode12[]={
 B(0x2e,12),B(0x13,13),B(0x14,14),{FIRST_FOUR,0,0,15,8},A(0x17,0,23)};
#undef A
#undef B
struct input_fields {const struct input_field *fields;unsigned count;};
#define ROW(n) {mode##n,sizeof mode##n/sizeof *mode##n}
static const struct input_fields modes[]={ROW(0),ROW(1),ROW(2),ROW(3),ROW(4),ROW(5),ROW(6),ROW(7),ROW(8),{0},ROW(10),ROW(11),ROW(12)};
#undef ROW

static int field_value(const struct ssx3_native_ui_controller *input,const struct input_field *f,uint32_t *out)
{
 if(!input||!input->actions||!input->controls)return ENODATA;
 if(f->kind==TEST){
  int value;if(!ssx3_native_action_test(input->actions,input->controls,f->action,&value))return EIO;
  *out=(uint32_t)value;return 0;
 }
 if(f->kind==FIRST_FOUR||f->kind==FIRST_FIFTEEN){
  unsigned start=f->kind==FIRST_FOUR?0x1b:0x1f,count=f->kind==FIRST_FOUR?4:15;
  *out=UINT32_MAX;
  for(unsigned i=0;i<count;i++){
   int value;if(!ssx3_native_action_test(input->actions,input->controls,start+i,&value))return EIO;
   if(value){*out=i;break;}
  }
  return 0;
 }
 float value;if(!ssx3_native_action_value(input->actions,input->controls,f->action,&value))return EIO;
 if(f->kind==DIRECTION){
  if(ssx3_native_original_compare_f32(value,-0.5f)==SSX3_NUM_LESS)*out=UINT32_MAX;
  else *out=ssx3_native_original_compare_f32(value,0.5f)==SSX3_NUM_GREATER?1u:0u;
 }else{
  /*15740/16FE0/.../1C110 multiply by31 with retained PC24 range, then
   * 212958 truncates. The actual six-bit store wraps; it does not clamp. */
  *out=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(value,31.0f));
 }
 return 0;
}
int ssx3_player_input_encode(const struct ssx3_native_ui_controller *input,int32_t submode,
 struct ssx3_replay_input_record *packet)
{
 if(!packet)return EINVAL;*packet=(struct ssx3_replay_input_record){0};
 if((uint32_t)submode>=sizeof modes/sizeof *modes)return 0;
 const struct input_fields *row=&modes[submode];
 struct ssx3_native_ui_controller view;struct ssx3_native_game_controls controls={0};
 if(row->count){
  if(!input||!input->actions||!input->controls)return ENODATA;
  int32_t count=input->controls->count;if(count<0||count>24)return EINVAL;
  controls.count=count;if(count)memcpy(controls.controls,input->controls->controls,(size_t)count*sizeof *controls.controls);
  view=*input;view.controls=&controls;input=&view;
 }
 for(unsigned i=0;i<row->count;i++){
  const struct input_field *f=&row->fields[i];uint32_t value;
  int e=field_value(input,f,&value);if(e)return e;
  uint32_t mask=((1u<<f->width)-1u)<<f->shift;
  uint32_t *word=f->word?&packet->second:&packet->first;
  *word=(*word&~mask)|((value<<f->shift)&mask);
 }
 return 0;
}
int ssx3_player_human_read_input(struct ssx3_player_human *human,struct ssx3_replay_input_record *packet)
{
 if(!human||!packet)return EINVAL;
 int admission=ssx3_player_human_input_read_admit(human);if(admission)return admission;
 struct ssx3_native_gameplay_state *game=ssx3_player_human_gameplay(human);if(!game)return EBUSY;
 struct ssx3_native_ui_controller view;const struct ssx3_native_ui_controller *input=human->player.input;
 struct ssx3_native_control_snapshot *snapshot=NULL;unsigned rate=0;
 int e=ssx3_player_step_input_view_snapshot(human->player.manager_owner,&human->player,&view,&snapshot,&rate);
 if(!e){
  if(rate==90){
   if(human->replay_input){if(!game->replay||human->replay_input_owner!=&game->replay->input)return EINVAL;
    e=ssx3_player_domain_channel(human->player.manager_owner,human->replay_input,1);if(e)return e;}
   uint64_t cutoff=0;e=ssx3_player_step_input_cutoff(human->player.manager_owner,&human->player,&cutoff);if(e)return e;
   e=ssx3_player_causal_input_view(human->player.manager_owner,&human->player,cutoff,&view);if(e)return e;
  }
  input=&view;
 }else if(e!=ENOENT)return e;else if(human->player.manager_owner&&human->player.manager_owner->domain_timing.inputs)return EBUSY;
 const struct ssx3_native_game_controls *newer=NULL;
 if(human->input_delivery.backlog.first){
  if(!snapshot||!input||!input->source)return ESTALE;
  newer=input->controls;
  e=ssx3_native_input_backlog_view(&human->input_delivery.backlog,&view);if(e)return e;
 }
 e=ssx3_player_input_encode(input,human->player.physics.submode,packet);
 int source_selected=1;
 if(!e&&human->replay_input&&rate!=90){
  if(!game->replay||human->replay_input_owner!=&game->replay->input)e=EINVAL;
  else{struct ssx3_native_replay_input_outcome outcome={0};e=ssx3_native_replay_input_typed(game->replay,human->replay_input,packet,&outcome);source_selected=outcome.source_selected;}
 }

 if(e||!source_selected)return e;
 e=ssx3_player_causal_input_read(human->player.manager_owner,&human->player);if(e)return e;
 if(newer&&rate==60)ssx3_native_input_backlog_read(&human->input_delivery.backlog,newer);
 return 0;
}
int ssx3_player_human_encode_decoded(struct ssx3_player_human *human,const struct ssx3_native_decoded_input *reader,
 const struct ssx3_native_decoded_loan *loan,struct ssx3_replay_input_record *packet)
{
 if(!human||!reader||!loan||!packet)return EINVAL;
 *packet=(struct ssx3_replay_input_record){0};
 int e=ssx3_player_human_input_read_admit(human);if(e)return e;
 const struct ssx3_native_ui_controller *input=human->player.input;
 if(!input||!input->source||input->source_port>=4)return ENOTSUP;
 if(input->device!=ssx3_native_process_input_controller(input->source,input->source_port)||
    input->controls!=ssx3_native_process_input_controls(input->source,input->source_port))return EINVAL;
 const struct ssx3_native_decoded_snapshot *snapshot=NULL;
 e=ssx3_native_process_input_decoded_view(input->source,reader,loan,&snapshot);if(e)return e;
 if(!snapshot->known[input->source_port])return ENODATA;
 struct ssx3_native_ui_controller view=*input;view.controls=&snapshot->channels[input->source_port];
 return ssx3_player_input_encode(&view,human->player.physics.submode,packet);
}
int ssx3_player_read_input(struct ssx3_player *player,struct ssx3_replay_input_record *packet)
{
 if(!player||!packet)return EINVAL;
 if(!player->player_class||!player->player_class->read_input)return ENOTSUP;
 return player->player_class->read_input(player,packet);
}
