#include "scene/spatial/patch.h"
#include "rendering/commands/command_banks.h"

/* 1CF695–1CF718. The separately selected matrix is part of the chain key;
 * record reservation performs the source's second selection on a miss. */
int ssx3_renderer_queue_patch(struct ssx3_renderer *r,
 struct ssx3_command_banks *banks,struct ssx3_patch_command *command)
{
 if(!r || !banks || !command || !r->current_draw_state)return 0;
 unsigned selected=ssx3_renderer_select_state_snapshot(r);
 if(ssx3_renderer_has_error(r))return 0;
 const struct ssx3_render_state *s=r->current_draw_state;
 const struct ssx3_render_state *old=&r->previous_patch_state;
 int equal=s->flags==old->flags && s->raster==old->raster &&
           s->sort_mode==old->sort_mode;
 for(unsigned i=0;i<4 && equal;i++)equal=s->texture_id[i]==old->texture_id[i];
 if(equal && selected==r->previous_patch_snapshot) {
  if(!r->previous_patch_command||!r->previous_patch_record||
     !ssx3_command_record_append_patch(r->previous_patch_record,command,r->previous_patch_command,r->previous_patch_sequence))return 0;
  r->previous_patch_command->next=command;
 } else {
  struct ssx3_command_record *record=ssx3_command_bank_reserve(r,banks,s);
  if(!record||!ssx3_command_record_attach_patch(record,command,&r->previous_patch_sequence))return 0;
  r->previous_patch_record=record;
 }
 command->next=NULL;
 r->previous_patch_command=command;
 /* Source reloads the live current state after the second snapshot call. */
 r->previous_patch_state=*r->current_draw_state;
 r->previous_patch_snapshot=selected;
 return 1;
}
