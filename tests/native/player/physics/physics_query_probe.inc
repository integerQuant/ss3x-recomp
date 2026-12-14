#include "grid/world/sections.h"
#include "physics/world/world_surface_cache.h"
#include "player/state/intersect_hint.h"
#include "physics/triggers/placement_shape.h"
#include "physics/world/world_patch_contact.h"
/* Explicit 1A49F0/1F41A0 component operations on the real loaded category.
 * The enclosing 1A2F40 section scheduler has not been completed by this probe. */
static int player_physics_query_probe(struct player_speech_fixture *f,struct ssx3_player *p,const char *dir)
{
 unsigned nearby_active=p->nearby.functional_active;
 struct ssx3_grid_world *w=&f->world.parent.grid.world;
 const struct ssx3_grid_descriptor *d=&f->world.parent.grid.descriptor;
 struct ssx3_player_world_owner *owner=f->reset.world;
 struct ssx3_scene_spatial_owner *scene_owner=p->nearby.scene;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 struct ssx3_grid_world_load load={0};
 struct ssx3_player *second=f->game.players->owned_humans[1]?&f->game.players->owned_humans[1]->player:NULL;
 struct ssx3_scene_spatial_owner *second_scene=second?second->nearby.scene:NULL;
 int e=0,closed=0,second_closed=0,group_retired=0;const char *stage="admission";
 if(!dir||!owner||!scene_owner||!scene||!p->motion.rider||!p->intersect_hints.wall||
    d->section_count<=1||d->group_count<=2||d->sections[1].resource_counts[1]!=291)return EINVAL;
 /* The preceding real Course transition and section retirement consumed the
  * startup component's category1 patches. This independent collision component
  * admits fresh original patch records, not a completed scheduler group. */
 if(!w->categories[1]){
  if(w->groups[2].entries)return EBUSY;
  stage="fresh terrain component after real Course retirement";
  if(!ssx3_grid_world_open_category(w,1,d->sections[1].resource_counts)||
     !ssx3_grid_world_open_group(w,2,d->groups[2].records))return ENOMEM;
  for(unsigned i=0;i<291&&!e;i++)e=player_bam40_load_file(w,&load,2,1,(i<<8)|1,dir,1);
  if(e)goto done;
 }
 if(w->categories[1]->count[1]!=291)return EINVAL;
 stage="real category activation";
 for(size_t i=0;i<291;i++)if(!w->categories[1]->slots[1][i].object)return ENODATA;
 e=ssx3_grid_world_activate_category(w,d,1);if(e)goto done;
 stage="real Rider placement and retained fine/coarse query";
 struct ssx3_world_contact contact;int found=0;struct ssx3_scene_spatial_box box;
 e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
 /* Find physical placement using actual patch geometry and the already-loaded
  * Rider sphere; normal selection and every retained contact remain active. */
 for(size_t index=0;index<291&&!found;index++){
  struct ssx3_renderer_grid_patch *patch=w->categories[1]->slots[1][index].object;
  if(((patch->spatial.kind>>16)&0x41u)!=0x41u)continue;
  struct ssx3_world_surface_entry *surface=NULL;e=ssx3_world_surface_cache_get(&owner->surfaces,patch,&surface);if(e)goto done;
  const float *a=surface->vertices[6][6],*b=surface->vertices[6][3],*c=surface->vertices[3][6];
  float normal[4]={1.0e10f,0,0,0};ssx3_world_surface_cell_plane(normal,a,b,c);
  if(!isfinite(normal[0])||fabsf(normal[0])>2.0f||!isfinite(normal[1])||!isfinite(normal[2]))continue;
  float delta[4];for(unsigned j=0;j<3;j++)delta[j]=(a[j]+b[j]+c[j])/3.0f+normal[j]*10.0f-p->motion.rider->root.center[j];delta[3]=0;
  e=ssx3_player_motion_displace(&p->motion,delta);if(e)goto done;
  e=ssx3_player_frame_pose(p,&f->reset);if(e)goto done;
  memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
  e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
  e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
  e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,owner,
   f->game.process->player.impact_zero_direction,0,NULL,p->intersect_hints.wall,&contact,&found);if(e)goto done;
  if(found&&(!contact.patch||!isfinite(contact.distance)))found=0;
 }
 if(!found||!p->intersect_hints.wall->patch||p->intersect_hints.wall->detail!=1){e=EIO;goto done;}
 found=0;e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,owner,
  f->game.process->player.impact_zero_direction,1,NULL,p->intersect_hints.wall,&contact,&found);if(e)goto done;
 if(!found||!contact.patch||!isfinite(contact.distance)||!p->intersect_hints.wall->patch||p->intersect_hints.wall->detail!=0){e=EIO;goto done;}
 /* Re-establish the real fine-grid cache, then retire actual patch owners.
  * No synthetic state 5 or synthetic scheduler completion is used. */
 found=0;e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,owner,
  f->game.process->player.impact_zero_direction,0,NULL,p->intersect_hints.wall,&contact,&found);if(e)goto done;
 if(!found||!p->intersect_hints.wall->patch){e=EIO;goto done;}
 stage="actual line hint and directional patch gate";
 /* 490C0's actual swept-query shape and separate Player+834 hint. */
 float start[4],end[4];
 for(unsigned i=0;i<3;i++){start[i]=contact.point[i]-200.0f*contact.normal[i];end[i]=contact.point[i]+200.0f*contact.normal[i];}
 start[3]=end[3]=1.0f;
 struct ssx3_player_placement_shape line;
 e=ssx3_player_placement_shape_init(&line,start,end,0x1.266666p-1f,2);if(e)goto done;
 struct ssx3_world_contact line_hit;int line_found=0;
 e=ssx3_player_nearby_select_placement(&p->nearby,&line,owner,p->intersect_hints.line,&line_hit,&line_found);if(e)goto done;
 if(!line_found||!line_hit.patch||!isfinite(line_hit.distance)||!p->intersect_hints.line->patch){e=EIO;goto done;}
 /* The query gate takes an explicit source plane vector. The loaded patch's
  * already selected fine-cell plane supplies both opposite real inputs. */
 struct ssx3_player_intersect_hint *h=p->intersect_hints.wall;
 struct ssx3_renderer_grid_patch *gate_patch=h->patch;struct ssx3_world_surface_entry *gate_surface=NULL;
 e=ssx3_world_surface_cache_get(&owner->surfaces,gate_patch,&gate_surface);if(e)goto done;
 if(h->row>=9||h->column>=9||h->valid>1){e=EIO;goto done;}
 const float *plane=gate_surface->fine[h->row][h->column].plane[h->valid];
 float toward[4]={plane[0],plane[1],plane[2],0.0f};
 float opposite[4]={-plane[0],-plane[1],-plane[2],0.0f};
 e=ssx3_player_collision_bounds(p->motion.rider,&box);if(e)goto done;
 struct ssx3_world_contact gated[64];size_t yes=0,no=0;
 e=ssx3_world_patch_collect_sphere(&owner->surfaces,gate_patch,p->motion.rider,&box,
  f->reset.render_world->zero_vector,1,opposite,NULL,gated,64,&yes);if(e)goto done;
 e=ssx3_world_patch_collect_sphere(&owner->surfaces,gate_patch,p->motion.rider,&box,
  f->reset.render_world->zero_vector,1,toward,NULL,gated,64,&no);if(e)goto done;
 if(!yes||no>=yes){fprintf(stderr,"PLAYER_PHYSICS_GATE accept=%zu decline=%zu\n",yes,no);e=EIO;goto done;}
 stage="nearby loan and category retirement";
 ssx3_player_nearby_close(&p->nearby);closed=1;
 if(second_scene){ssx3_player_nearby_close(&second->nearby);second_closed=1;}
 if(!ssx3_grid_world_retire_group(w,2)){e=EBUSY;goto done;}group_retired=1;
 if(p->intersect_hints.wall->patch||p->intersect_hints.wall->weak_previous||
    p->intersect_hints.line->patch||p->intersect_hints.line->weak_previous){e=EIO;goto done;}
 stage="authored category reload and query reuse";
 if(!ssx3_grid_world_open_group(w,2,d->groups[2].records)){e=EIO;goto done;}group_retired=0;
 for(unsigned i=0;i<291;i++){
  e=player_bam40_load_file(w,&load,2,1,(i<<8)|1,dir,1);if(e)goto done;
 }
 e=ssx3_grid_world_activate_category(w,d,1);if(e)goto done;
 e=ssx3_player_nearby_open(&p->nearby,scene_owner);if(e)goto done;closed=0;
 memcpy(box.minimum,p->motion.pose_460,16);memcpy(box.maximum,p->motion.pose_470,16);
 e=ssx3_player_nearby_refresh(&p->nearby,&box);if(e)goto done;
 e=ssx3_player_nearby_begin(&p->nearby,f->game.dynamic_objects,&box,&(int){0});if(e)goto done;
 found=0;e=ssx3_player_nearby_select_contact(&p->nearby,p->motion.rider,owner,
  f->game.process->player.impact_zero_direction,0,NULL,p->intersect_hints.wall,&contact,&found);
 if(!e&&(!found||!contact.patch||!isfinite(contact.distance)||!p->intersect_hints.wall->patch))e=EIO;
 done:
 if(!nearby_active&&p->nearby.scene&&p->nearby.functional_active){int x=ssx3_player_nearby_complete(&p->nearby,f->game.dynamic_objects);if(!e)e=x;}
 if(!ssx3_grid_world_load_close(w,&load)&&!e)e=EBUSY;
 if(closed){int reopen=ssx3_player_nearby_open(&p->nearby,scene_owner);if(!e)e=reopen;}
 if(second_closed){int reopen=ssx3_player_nearby_open(&second->nearby,second_scene);if(!e)e=reopen;}
 if(e)fprintf(stderr,"PLAYER_PHYSICS_QUERY stage=%s error=%d group_retired=%d\n",stage,e,group_retired);
 else puts("PLAYER_PHYSICS_QUERY_PASS actual_1A49F0_291_authored_patches retained_nearby_1F41A0_fine_coarse line_sweep_and_plane_gate two_Player_hints_weak_retirement actual_group_retire_reload query_reuse no_section_scheduler_completion");
 return e;
}
