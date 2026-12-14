#include "frontend/scenes/mesh_scene.h"
#include "frontend/equipment/bolt_equipment.h"
#include <errno.h>

/* 209A70/209AE0: resolve the actual authored group once per operation.
 * A missing group is an original no-op. The matrix mask reflects whether
 * any of that group's four real draw channels remains enabled. */
int ssx3_player_script_scene_group(struct ssx3_menu_mesh_scene *scene,
 int32_t key,int channel,int enabled)
{
 if(!scene||channel < -1||channel > 3)return EINVAL;
 for(size_t i=0;i<scene->group_count;i++){
  struct ssx3_menu_mesh_scene_group *g=&scene->groups[i];
  if(g->sort_key!=key)continue;
  if(enabled){
   scene->matrix_mask|=g->matrix_mask;
   if(channel<0)for(unsigned j=0;j<4;j++)g->draw_enabled[j]=1;
   else g->draw_enabled[channel]=1;
  }else{
   scene->matrix_mask&=~g->matrix_mask;
   if(channel<0)for(unsigned j=0;j<4;j++)g->draw_enabled[j]=0;
   else {
    g->draw_enabled[channel]=0;
    for(unsigned j=0;j<4;j++)if(g->draw_enabled[j]){scene->matrix_mask|=g->matrix_mask;break;}
   }
  }
  break;
 }
 return 0;
}

/* Unconditional scene operations in 22F70 and 26720, before the real
 * equipment-dependent per-group work. */
int ssx3_player_script_scene_base(struct ssx3_menu_mesh_scene *scene,int entering)
{
 static const int32_t groups[]={5,6,8,9,11,4,7};
 for(unsigned i=0;i<7;i++){
  int enabled=entering ? i<4 : i>=5;
  /* Entry does not touch group 11. */
  if(entering&&i==4)continue;
  int error=ssx3_player_script_scene_group(scene,groups[i],0,enabled);
  if(error)return error;
 }
 return 0;
}

/* 2335B..23448 / 267D2..268BB: use the actual character's authored BOLT
 * mode and its live mapped equipment owner. The caller supplies those real
 * owners after 4CD20 and 1F760; no profile or character is inferred here. */
int ssx3_player_script_scene_equipment(struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_bolt_catalog *catalog,const struct ssx3_bolt_equipment *equipment,
 unsigned mode,int entering)
{
 if(!scene||!catalog||!equipment||!catalog->loaded||!equipment->admitted||mode>=SSX3_BOLT_MODES)return EINVAL;
 size_t first=catalog->primary[mode].first,count=catalog->primary[mode].count;
 if(first>catalog->record_count||count>catalog->record_count-first)return ERANGE;
 /* Original asset/selection admission provides every traversed reverse entry.
  * Check the entire operation before its first visible effect. */
 for(size_t i=first;i<first+count;i++){
  const struct ssx3_bolt_detail *d=&catalog->details[i];
  if(d->scene_group<0||!(d->flags&0x40u))continue;
  int id=catalog->records[i].equipment_id;
  if(id<0||(size_t)id>=equipment->reverse_count||!equipment->reverse)return ERANGE;
  int entry=equipment->reverse[id];
  if(entry<0||(size_t)entry>=equipment->count)return ENODATA;
 }
 for(size_t i=first;i<first+count;i++){
  const struct ssx3_bolt_detail *d=&catalog->details[i];
  if(d->scene_group<0||!(d->flags&0x40u))continue;
  int entry=equipment->reverse[catalog->records[i].equipment_id];
  if(!(equipment->entries[entry].attributes&0x10u))continue;
  for(int channel=0;channel<4;channel++){
   int error=ssx3_player_script_scene_group(scene,d->scene_group,channel,!entering);
   if(error)return error;
  }
 }
 return 0;
}
