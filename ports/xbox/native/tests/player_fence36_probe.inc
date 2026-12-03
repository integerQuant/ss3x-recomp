#include "native_grid_class9_owner.h"
/* Explicit component inputs exercise 1E03A0 against actual loaded owners.
 * The original caller/defaults and authored delivery are not claimed. */
static int active_draw_fence36(struct player_speech_fixture *f,struct ssx3_player *p,
 const struct ssx3_grid_script_actor_services *owners,struct ssx3_command_banks *banks)
{
 if(!owners||!owners->world||!owners->actors||!owners->render||!owners->script)return ENODATA;
 unsigned char record[52],again[52],bad[52];
 struct ssx3_grid_world *world=owners->world;
 struct ssx3_world_resource_collection *c=world->category_count>8?world->categories[8]:NULL;
 if(!c||!c->slots[3]||c->count[3]<=126||!c->slots[3][126].object)return ENODATA;
 struct ssx3_grid_object *o=c->slots[3][126].object;struct ssx3_renderer *r=owners->render->renderer;
 if(!r||o->actor||!o->model||!o->model->binding_count||!o->model->bindings||!o->model->bindings[0])return ENODATA;
 int16_t texture=o->model->bindings[0]->texture[0];
 if(texture<0||(unsigned)texture>=2048u||!r->textures.entry[texture]||!r->textures.entry[texture]->image)return ENODATA;
 struct ssx3_gameplay_world *gw=&f->world;struct ssx3_native_grid_actor *grid=&gw->parent.grid;
 unsigned section=(o->key>>8)&255u;int16_t group=(int16_t)(o->key>>16);
 if(section!=255&&(!grid->sections.sections||!grid->scheduler.descriptor||section>=grid->scheduler.descriptor->section_count||
   grid->sections.sections[section].state!=6||!grid->scheduler.groups||group<0||
   (size_t)group>=grid->scheduler.descriptor->group_count||grid->scheduler.groups[group].state!=3))return ENODATA;
 struct ssx3_patch_source_world patch={.light_cache=&gw->light_cache,.light_regions=&gw->light_regions,
  .setting_world=gw->light_settings,.setting_query=&gw->light_query,.frame=r->frame_number};
 struct ssx3_renderer_process *rp=f->game.process->startup->renderer_process;
 struct ssx3_grid_class9_actor *a=NULL;size_t consumed=99,written=0;int e;
 /* Four explicit component words: Source overwrites word0; the other cells
  * remain game values, including 1.0f's exact binary word in slot2. */
 const uint32_t words[4]={0,1,UINT32_C(0x3f800000),0};
 const struct ssx3_player_impact impact={.origin={1,0,0,0},.axis={1,0,0,0},.strength=250.0f};
 uint32_t next_id=owners->actors->source_counters?owners->actors->source_counters->next_id:owners->actors->next_id;
 e=ssx3_grid_class9_open_impact(&a,owners,o,words,&impact);
 if(!e&&(!a||a->actor.source_id!=next_id||a->source_words[0]!=UINT32_MAX||memcmp(a->source_words+1,words+1,12)))e=EIO;
 if(!e)e=ssx3_grid_class9_write_stream(a,record,sizeof record,&written);
 if(!e&&written!=sizeof record)e=EIO;
 uint32_t initial_group=a&&a->strip?a->strip->group_id:UINT32_MAX;
 if(a){int x=ssx3_grid_class9_close(&a);if(!e)e=x;}
 if(!e&&(banks->bank[0].used||banks->bank[1].used))e=EBUSY;
 if(!e&&!ssx3_deferred_close(&owners->render->deferred))e=EBUSY;
 if(!e&&(initial_group>=512||r->buffer_groups[initial_group].owned||o->actor))e=EBUSY;
 if(e)return e;
 /* Negative checks do not create backing or mutate the captured record. */
 e=ssx3_grid_class9_restore_stream(&a,world,owners->actors,1,owners->render,owners->script,record,51,&consumed);
 if(e!=EINVAL||a||consumed)return EIO;
 memcpy(bad,record,sizeof bad);bad[0]=(unsigned char)(bad[0]^1u);consumed=99;
 e=ssx3_grid_class9_restore_stream(&a,world,owners->actors,1,owners->render,owners->script,bad,sizeof bad,&consumed);
 if(e!=EINVAL||a||consumed)return EIO;
 /* A failed process attachment occurs after publication of the allocated
  * owner: close that actual partial owner and verify that it released its
  * object loan without binding or consuming a record. */
 size_t readers_before=o->query_readers;consumed=99;
 e=ssx3_grid_class9_restore_stream(&a,world,owners->actors,9,owners->render,owners->script,record,sizeof record,&consumed);
 if(e!=EINVAL||!a||consumed||o->actor||o->query_readers!=readers_before+1){
  if(a)(void)ssx3_grid_class9_close(&a);return EIO;}
 e=ssx3_grid_class9_close(&a);
 if(e||a||o->actor||o->query_readers!=readers_before)return e?e:EIO;
 float original[4],delta[4]={0};memcpy(original,p->motion.position_990,sizeof original);
 for(unsigned i=0;i<3;i++)delta[i]=o->center_radius[i]-p->motion.position[i];
 e=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=ssx3_player_frame_pose(p,&f->reset);
 if(!e)e=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));
 if(!e)e=ssx3_game_view_update(f->game.views->owned_views[0]);
 if(!e)e=ssx3_game_view_apply(f->game.views->owned_views[0],&rp->view);
 float matrix[16];if(!e){memcpy(matrix,r->first_transform,sizeof matrix);ssx3_native_matrix_multiply(matrix,r->camera_matrix);
  if(ssx3_native_box_visibility(o->box.minimum,o->box.maximum,matrix)==1)e=ENODATA;}
 unsigned bank=(unsigned)r->frame_number%2;uint32_t previous_group=UINT32_MAX;
 for(unsigned pass=0;pass<2&&!e;pass++){
  consumed=written=0;e=ssx3_grid_class9_restore_stream(&a,world,owners->actors,1,owners->render,owners->script,record,sizeof record,&consumed);
  if(!e&&(!a||consumed!=sizeof record||a->object!=o||o->actor!=&a->actor||!a->strip||a->geometry.points!=8))e=EIO;
  if(!e){struct ssx3_grid_class9_actor *duplicate=NULL;size_t refused=99;
   int x=ssx3_grid_class9_restore_stream(&duplicate,world,owners->actors,1,owners->render,owners->script,record,sizeof record,&refused);
   if(x!=EBUSY||duplicate||refused)e=EIO;
   if(duplicate){int close_error=ssx3_grid_class9_close(&duplicate);if(!e)e=close_error;}}
  if(!e){size_t short_write=99;int x=ssx3_grid_class9_write_stream(a,again,sizeof again-1,&short_write);
   if(x!=EINVAL||short_write)e=EIO;}
  if(!e)e=ssx3_grid_class9_write_stream(a,again,sizeof again,&written);
  /* Object flags are changed by the original constructor; the exact body,
   * identity and selector must survive its immediate write. */
  if(!e&&(written!=sizeof again||memcmp(record,again,12)||memcmp(record+16,again+16,36)))e=EIO;
  uint32_t group_id=!e?a->strip->group_id:UINT32_MAX;
  if(!e&&(group_id>=512||!r->buffer_groups||!r->buffer_groups[group_id].owned||
     (pass&&group_id!=previous_group)))e=EIO;
  struct ssx3_mesh_strip_command *before=r->mesh_strip_cursor;size_t count=banks->bank[bank].used;
  size_t readers=r->textures.entry[texture]->command_readers;
  struct ssx3_render_state *saved=r->current_draw_state;struct ssx3_render_state prior=*saved;
  if(!e)e=ssx3_grid_class9_draw(a,r,&patch);
  if(!e&&(r->current_draw_state!=saved||memcmp(saved,&prior,sizeof prior)||r->mesh_strip_cursor!=before+1||
      banks->bank[bank].used!=count+1||before->primary_group!=a->strip->group_id||before->index_owner!=a->strip->index_owner||
      r->textures.entry[texture]->command_readers<=readers))e=EIO;
  /* Draw the restored state before the next real frame. If that frame ends
   * the actor, route the result through its original finish operation. */
  int finished=0;if(!e)e=ssx3_grid_class9_frame(a,&finished);
  if(!e&&finished){struct ssx3_grid_actor *identity=&a->actor;e=ssx3_grid_class9_finish(a);
   if(o->actor!=identity){if(o->actor&&!e)e=EBUSY;a=NULL;}}
  if(a){int x=ssx3_grid_class9_close(&a);if(!e)e=x;}
  if(banks->bank[bank].used>count){ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
   ssx3_command_bank_execute_before(banks,r,64);
   if(!e&&(banks->cursor||ssx3_renderer_has_error(r)||!r->graphics->packet_count))e=EIO;
   if(!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank))e=EIO;}
  if(!e&&(a||o->actor))e=EIO;
  /* CC972 shutdown advances the actual deferred owner only after all queued
   * readers have retired. Never dereference the transferred drawable. */
  if(!e&&(banks->bank[0].used||banks->bank[1].used))e=EBUSY;
  if(!e&&!ssx3_deferred_close(&owners->render->deferred))e=EBUSY;
  if(!e&&(r->buffer_groups[group_id].owned||r->buffer_groups[group_id].slots[0].backing||
     r->buffer_groups[group_id].slots[1].backing||r->buffer_groups[group_id].slots[2].backing))e=EBUSY;
  if(!e)previous_group=group_id;
 }
 if(a){int x=ssx3_grid_class9_close(&a);if(!e)e=x;}
 for(unsigned i=0;i<3;i++)delta[i]=original[i]-p->motion.position_990[i];delta[3]=0;
 int x=ssx3_player_motion_displace(&p->motion,delta);if(!e)e=x;
 if(!x)x=ssx3_player_frame_pose(p,&f->reset);if(!e)e=x;
 if(!x)x=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));if(!e)e=x;
 if(!x)x=ssx3_game_view_update(f->game.views->owned_views[0]);if(!e)e=x;
 if(!x)x=ssx3_game_view_apply(f->game.views->owned_views[0],&rp->view);if(!e)e=x;
 if(!e)fprintf(stderr,"PLAYER_FENCE36 declared_ctor_writer_restore_real_draw_retire_reuse=2\n");return e;
}
