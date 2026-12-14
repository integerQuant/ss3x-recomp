#include "grid/objects/object_set_query.h"
#include "rendering/scene/grid_crowd2d.h"
/* Both positions are declared Focus component inputs. The original World,
 * metadata, scripts, actual query and full Manager frame perform all effects. */
static int focus28_metadata_members(struct player_speech_fixture *f,const float position[4],
 const unsigned *indices,size_t count)
{
 struct ssx3_scene_spatial_box box;const float *reach=f->game.process->player.focus_reach;
 for(unsigned k=0;k<4;k++){box.minimum[k]=position[k]-reach[k];box.maximum[k]=position[k]+reach[k];}
 struct ssx3_grid_object *found[512];size_t n=0;
 int e=ssx3_grid_object_set_query(f->world.spatial.roots,&box,1,&f->world.parent.metadata,found,512,&n);if(e)return e;
 if(n!=count){fprintf(stderr,"FOCUS28_METADATA_QUERY expected=%zu actual=%zu\n",count,n);return EIO;}
 for(size_t i=0;i<count;i++){
  struct ssx3_grid_object *o=f->world.parent.grid.world.categories[8]->slots[3][indices[i]].object;
  size_t j=0;while(j<n&&found[j]!=o)++j;if(j==n)return EIO;
 }
 return 0;
}
static int player_focus28_metadata_probe(struct player_speech_fixture *f)
{
 struct ssx3_player_manager *m=f->game.players;struct ssx3_gameplay_actor_registry *r=f->game.actor_registry;
 struct ssx3_world_resource_collection *c=f->world.parent.grid.world.categories[8];
 const unsigned right[4]={897,1384,1978,2054},left[1]={2951};
 const float enter[4]={-92500,17444,-205000,1},leave[4]={1000000,1000000,1000000,1};
 const float material[4]={-301659.5f,108997.03125f,-402258.59375f,1};
 uint32_t flags=f->game.process->camera.frame_flags;int e=0;
 if(!r||!c||!f->game.crowd2d||f->world.parent.metadata.slots[8].state!=3)return ENODATA;
#define FM28_CALL(v) do{e=(v);if(e)goto out;}while(0)
#define FM28_CHECK(v) do{if(!(v)){e=EIO;goto out;}}while(0)
 f->stage="focus28 full metadata query and authored LUN6/7 enter";
 FM28_CALL(focus28_metadata_members(f,enter,right,4));
 for(unsigned i=0;i<4;i++)FM28_CHECK(c->slots[3][right[i]].object&&!((struct ssx3_grid_object *)c->slots[3][right[i]].object)->actor);
 /* Current live category3 makes the original category5/6 predicates false.
  * The scripts therefore execute native2, retaining real class6 actors. */
 FM28_CHECK(f->game.process->game_mode.selection.category==3);
 f->game.process->camera.frame_flags=flags|1u;focus28_positions(m,enter);
 FM28_CALL(focus28_pause_frame(f));FM28_CHECK(m->focus->state==4);
 for(unsigned i=0;i<4;i++){
  struct ssx3_grid_object *o=c->slots[3][right[i]].object;
  FM28_CHECK(o->actor&&o->actor->source_class==6&&(o->spatial.kind&0x100u));
 }
 f->stage="focus28 source class6 leave and reentry";
 focus28_positions(m,leave);FM28_CALL(focus28_pause_frame(f));FM28_CHECK(!m->focus->state);
 for(unsigned i=0;i<4;i++){struct ssx3_grid_object *o=c->slots[3][right[i]].object;FM28_CHECK(o->actor&&o->actor->source_class==6&&!(o->spatial.kind&0x100u));}
 focus28_positions(m,enter);FM28_CALL(focus28_pause_frame(f));FM28_CHECK(m->focus->state==4);
 focus28_positions(m,leave);FM28_CALL(focus28_pause_frame(f));FM28_CHECK(!m->focus->state);
 f->stage="focus28 actual LUN35 material binding and LUN36 leave";
 FM28_CALL(focus28_metadata_members(f,material,left,1));
 struct ssx3_grid_object *o=c->slots[3][2951].object;
 FM28_CHECK(o&&o->model&&o->model->model.part_count>1&&o->model->model.groups[1]);
 const struct ssx3_patch_source_group *part=o->model->model.groups[1];
 FM28_CHECK(part->draw.count>=3&&part->draw.admitted_count>=3);
 for(unsigned i=0;i<3;i++){
  int32_t binding=part->draw.strips[i]->binding;
  FM28_CHECK(binding>=0&&(size_t)binding<o->model->binding_count&&o->model->bindings[binding]!=&f->game.crowd2d->renderer->owner->crowd2d_material.binding);
 }
 focus28_positions(m,material);FM28_CALL(focus28_pause_frame(f));FM28_CHECK(m->focus->state==1);
 for(unsigned i=0;i<3;i++)FM28_CHECK(o->model->bindings[part->draw.strips[i]->binding]==&f->game.crowd2d->renderer->owner->crowd2d_material.binding);
 FM28_CHECK(f->game.crowd2d->renderer->owner->crowd2d_model_borrowers==1);
 focus28_positions(m,leave);FM28_CALL(focus28_pause_frame(f));FM28_CHECK(!m->focus->state);
 for(unsigned i=0;i<3;i++)FM28_CHECK(o->model->bindings[part->draw.strips[i]->binding]==&f->game.crowd2d->renderer->owner->crowd2d_material.binding);
 FM28_CHECK(f->game.crowd2d->renderer->owner->crowd2d_model_borrowers==1);
 focus28_positions(m,material);FM28_CALL(focus28_pause_frame(f));FM28_CHECK(m->focus->state==1);
 focus28_positions(m,leave);FM28_CALL(focus28_pause_frame(f));FM28_CHECK(!m->focus->state&&!f->world_scripts.current_object&&!f->world_scripts.vm_depth);
 fprintf(stderr,"FOCUS28_METADATA_PASS unmodified_World_query LUN6_7_category_native43 class6_enter_leave_reentry LUN35_real_material_binding LUN36_source_noop actual_Manager_ticks no_metadata_filtering\n");
 out:
 f->game.process->camera.frame_flags=flags;
 if(m->frame.active){int a=ssx3_player_manager_frame_abort(m);if(m->frame.active)return a?a:EBUSY;}
 ssx3_grid_actor_change_reset(&r->changes);
 for(unsigned i=0;i<2;i++)ssx3_player_publish_focus(m->humans[i]);
 if(e)fprintf(stderr,"FOCUS28_METADATA_FAILURE stage=%s error=%d\n",f->stage,e);
#undef FM28_CALL
#undef FM28_CHECK
 return e;
}
