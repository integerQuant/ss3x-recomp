#include "player/presentation/menu_physics_pose.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_pose.h"
#include <errno.h>
#include <math.h>
#include "platform/common/frame_profile.h"
#include <string.h>
static int valid_stamp(const struct ssx3_native_physics_stamp *time)
{return time&&!ssx3_native_physics_stamp_validate(time);}
static int consecutive(const struct ssx3_menu_physics_pose *a,const struct ssx3_menu_physics_pose *b)
{
 if(!a||!b||!a->pose||!b->pose||a->pose->kind!=SSX3_MENU_POSE_MATRICES||b->pose->kind!=SSX3_MENU_POSE_MATRICES||!valid_stamp(&a->time)||!valid_stamp(&b->time))return 0;
 return a->time.owner==b->time.owner&&a->time.epoch==b->time.epoch&&a->time.rate==b->time.rate&&
  a->time.step!=UINT64_MAX&&a->time.step+1==b->time.step&&a->cut==b->cut&&
  a->rider.valid==b->rider.valid&&
  a->pose->origin==b->pose->origin&&a->pose->count==b->pose->count&&a->pose->weight_count==b->pose->weight_count&&
  !memcmp(a->scale,b->scale,sizeof a->scale)&&!memcmp(a->pose->scale,a->scale,sizeof a->scale)&&
  !memcmp(b->pose->scale,b->scale,sizeof b->scale);
}
static int adjacent(const struct ssx3_menu_physics_pose *a,const struct ssx3_menu_physics_pose *b)
{
 return consecutive(a,b)&&(!a->rider.valid||a->rider.override==b->rider.override);
}
void ssx3_menu_physics_chase_position(const struct ssx3_menu_physics_pose *base,const struct ssx3_menu_physics_pose *a,
 const struct ssx3_menu_physics_pose *b,float alpha,const float shown[4],float out[4])
{
 for(unsigned i=0;i<3;i++){
  double position=shown[i];
  if(base!=a&&a->anchor.rotation_exit)position+=(double)a->anchor.position[i]-a->rider.position[i];
  if(b->anchor.rotation_exit)position+=alpha*((double)b->anchor.position[i]-b->rider.position[i]);
  out[i]=(float)position;
 }
 out[3]=shown[3];
}
static float hip_turn(const struct ssx3_menu_pose_snapshot *a,const struct ssx3_menu_pose_snapshot *b,unsigned index)
{
 if(!index||index>a->count||index>b->count||!a->bones||!b->bones)return 0;
 const float *q=a->bones[index-1]+4,*r=b->bones[index-1]+4;
 double dot=0,qq=0,rr=0;
 for(unsigned i=0;i<4;i++){dot+=q[i]*r[i];qq+=q[i]*q[i];rr+=r[i]*r[i];}
 if(!(qq>0&&rr>0))return 0;
 return (float)(2*acos(fmin(1,fabs(dot)/sqrt(qq*rr))));
}
int ssx3_menu_physics_pose_settle(const struct ssx3_menu_physics_pose *previous,struct ssx3_menu_physics_pose *next)
{
 if(!previous||!next||next->display||next->settle)return EINVAL;
 if(!adjacent(previous,next)||!next->rider.valid||next->rider.override)return 0;
 unsigned span=next->time.rate==90?6:4;
 const struct ssx3_menu_pose_anchor *a=&previous->anchor,*b=&next->anchor;
 if(!a->valid||!b->valid||(b->submode>5&&b->submode!=7))return 0;
 int landing=a->submode==5&&b->submode!=5;
 int release=a->trick_phase!=5&&b->trick_phase==5;
 int recovery=a->clip!=b->clip&&(b->clip==0x11fu||b->clip==0x120u||(b->clip>=0x131u&&b->clip<=0x139u));
 int returning=a->submode==5&&b->submode==5&&
  (a->stance!=b->stance||(!b->trick_motion&&(release||recovery)));
 int start=landing||(returning&&!previous->settle);
 unsigned hips=a->hips_index_plus_one==b->hips_index_plus_one?b->hips_index_plus_one:0;
 if(hips&&(a->submode==5||previous->settle)){
  float delta=hip_turn(previous->pose,next->pose,hips);
  if(delta>0.5235988f)start=1;
  if(start){
   float gap=hip_turn(previous->display?previous->display:previous->pose,next->pose,hips);
   unsigned frames=(unsigned)ceilf(gap*(float)next->time.rate/12.0f);
   if(frames>span)span=frames;
  }
 }
 if(!start&&previous->settle)span=previous->settle_span;
 unsigned step=start?1:previous->settle?previous->settle+1:0;
 if(!step||step>=span)return 0;
 float t=(float)step/span,u=(float)(step-1)/span;
 float before=(1-u)*(1-u)*(1+2*u),after=(1-t)*(1-t)*(1+2*t);
 int e=ssx3_menu_pose_return_create(previous,next,1-after/before,&next->display);
 if(e==ENOMEM||e==EDOM){
  ssx3_frame_profile_log("NATIVE_AIR_BLEND_SKIP step=%llu error=%d\n",(unsigned long long)next->time.step,e);
  return 0;
 }
 if(!e){next->settle=step;next->settle_span=span;}
 return e;
}
void ssx3_menu_physics_pose_release(struct ssx3_menu_physics_pose *record)
{
 if(!record)return;
 ssx3_menu_scene_pose_release(&record->display);
 ssx3_menu_scene_pose_release(&record->pose);
 memset(record,0,sizeof *record);
}
int ssx3_menu_scene_physics_prepare(struct ssx3_menu_mesh_scene *scene,const struct ssx3_native_physics_stamp *time,struct ssx3_menu_physics_pose *out)
{
 if(!scene||!time||!out||out->pose||out->display||out==&scene->physics_history.current||out==&scene->physics_history.older||out==&scene->physics_history.previous||!valid_stamp(time))return EINVAL;
 if(!scene->ready||scene->pose_pending||!scene->pose_snapshot)return EBUSY;
 if(scene->pose_snapshot->kind!=SSX3_MENU_POSE_MATRICES)return ENODATA;
 if(memcmp(scene->pose_snapshot->scale,scene->scale,sizeof scene->scale))return ESTALE;
 struct ssx3_menu_pose_snapshot *pose=ssx3_menu_scene_pose_borrow(scene);if(!pose)return EOVERFLOW;
 *out=(struct ssx3_menu_physics_pose){.time=*time,.cut=scene->physics_history.cut,.pose=pose};memcpy(out->scale,scene->scale,sizeof out->scale);return 0;
}
int ssx3_menu_scene_physics_admit(struct ssx3_menu_mesh_scene *scene,const struct ssx3_menu_physics_pose *record)
{
 if(!scene||!record||record==&scene->physics_history.current||record==&scene->physics_history.older||record==&scene->physics_history.previous||!record->pose||!valid_stamp(&record->time))return EINVAL;
 if(!scene->ready||scene->pose_pending)return EBUSY;
 if(record->cut!=scene->physics_history.cut||record->pose!=scene->pose_snapshot||record->pose->origin!=scene->pose_origin||
    record->pose->kind!=SSX3_MENU_POSE_MATRICES||memcmp(record->scale,scene->scale,sizeof record->scale)||
    memcmp(record->pose->scale,record->scale,sizeof record->scale))return ESTALE;
 const struct ssx3_menu_physics_pose *current=&scene->physics_history.current;
 if(current->pose&&current->time.owner==record->time.owner&&
    (record->time.epoch<current->time.epoch||
     (record->time.epoch==current->time.epoch&&record->time.step<=current->time.step)))return ESTALE;
 return 0;
}
void ssx3_menu_scene_physics_commit(struct ssx3_menu_mesh_scene *scene,struct ssx3_menu_physics_pose *record)
{
 if(ssx3_menu_scene_physics_admit(scene,record))return;
 struct ssx3_menu_physics_history *history=&scene->physics_history;
 ssx3_menu_physics_pose_release(&history->older);
 if(adjacent(&history->current,record)){
  if(record->time.rate==90)history->older=history->previous;
  else ssx3_menu_physics_pose_release(&history->previous);
  history->previous=history->current;
 }else{
  if(history->current.pose){
   history->recovery_step=consecutive(&history->current,record)?record->time.step:0;
   if(history->recovery_step&&ssx3_frame_profile_enabled())
    ssx3_frame_profile_log("NATIVE_BOARD_CHANGE step=%llu override=%u\n",
     (unsigned long long)record->time.step,record->rider.override);
  }
  ssx3_menu_physics_pose_release(&history->previous);
  ssx3_menu_physics_pose_release(&history->current);
 }
 history->current=*record;memset(record,0,sizeof *record);
}
const struct ssx3_menu_physics_pose *ssx3_menu_physics_recovery_pose(const struct ssx3_menu_physics_history *history,uint64_t step)
{
 if(!history||step>=history->recovery_step||!history->current.pose)return NULL;
 const struct ssx3_menu_physics_pose *record=&history->current;
 if(record->time.step<=step||record->time.step-step>(record->time.rate==90?2u:1u))return NULL;
 if(record->time.step!=history->recovery_step){
  if(!adjacent(&history->previous,record))return NULL;
  record=&history->previous;
 }
 if(record->time.step!=history->recovery_step||record->cut!=history->cut||!record->rider.valid)return NULL;
 return record;
}
int ssx3_menu_scene_physics_cut(struct ssx3_menu_mesh_scene *scene)
{
 if(!scene)return EINVAL;if(scene->physics_history.cut==UINT64_MAX)return EOVERFLOW;
 ssx3_menu_physics_pose_release(&scene->physics_history.older);
 ssx3_menu_physics_pose_release(&scene->physics_history.previous);ssx3_menu_physics_pose_release(&scene->physics_history.current);
 scene->physics_history.recovery_step=0;
 ++scene->physics_history.cut;return 0;
}
int ssx3_menu_scene_physics_pair(struct ssx3_menu_mesh_scene *scene,struct ssx3_menu_physics_pose *previous,struct ssx3_menu_physics_pose *current)
{
 if(!scene||!previous||!current||previous==current||previous==&scene->physics_history.older||previous==&scene->physics_history.previous||previous==&scene->physics_history.current||
    current==&scene->physics_history.older||current==&scene->physics_history.previous||current==&scene->physics_history.current||previous->pose||current->pose||previous->display||current->display)return EINVAL;
 struct ssx3_menu_physics_history *h=&scene->physics_history;if(!adjacent(&h->previous,&h->current))return EAGAIN;
 struct ssx3_menu_pose_snapshot *refs[]={h->previous.pose,h->current.pose,h->previous.display,h->current.display};
 for(unsigned i=0;i<4;i++)if(refs[i]&&!ssx3_menu_scene_pose_retain(refs[i])){
  while(i)ssx3_menu_scene_pose_release(&refs[--i]);
  return EOVERFLOW;
 }
 *previous=h->previous;*current=h->current;return 0;
}
int ssx3_menu_physics_sample(const struct ssx3_menu_physics_pose *previous,const struct ssx3_menu_physics_pose *current,float alpha,struct ssx3_menu_pose_snapshot **out)
{
 if(!adjacent(previous,current))return EINVAL;
 return ssx3_menu_pose_sample_create(previous,current,alpha,out);
}

static int same_stamp(const struct ssx3_native_physics_stamp *a,const struct ssx3_native_physics_stamp *b)
{return a->owner==b->owner&&a->epoch==b->epoch&&a->step==b->step&&a->rate==b->rate&&a->legacy_tick==b->legacy_tick;}
int ssx3_menu_scene_physics_sample_acquire(struct ssx3_menu_mesh_scene *scene,const struct ssx3_native_physics_stamp *previous,const struct ssx3_native_physics_stamp *current,uint64_t cut,float alpha,struct ssx3_menu_pose_snapshot **out)
{
 if(!scene||!previous||!current||!out||*out||!valid_stamp(previous)||!valid_stamp(current))return EINVAL;
 const struct ssx3_menu_physics_history *h=&scene->physics_history;
 const struct ssx3_menu_physics_pose *a=&h->previous,*b=&h->current;
 if(h->previous.pose&&same_stamp(&h->previous.time,current)){a=&h->older;b=&h->previous;}
 if(!adjacent(a,b))return EAGAIN;
 if(a->cut!=cut||b->cut!=cut||!same_stamp(&a->time,previous)||!same_stamp(&b->time,current))return ESTALE;
 return ssx3_menu_physics_sample(a,b,alpha,out);
}
