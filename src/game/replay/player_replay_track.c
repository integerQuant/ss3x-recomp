#include "replay/player_replay_track.h"
#include "player/state/owner.h"
#include "player/physics/step.h"
#include "player/state/lifecycle.h"
#include "player/manager/manager.h"
#include "gameplay/session/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/animation/evaluate.h"
#include "frontend/scenes/scene_pose.h"
#include "frontend/scenes/scene_lifetime.h"
#include "replay/replay_frames.h"
#include <errno.h>
#include <limits.h>
#include <string.h>

static int owner(struct ssx3_player *p,const struct ssx3_player_track_data **data)
{
 struct ssx3_player_script *script=NULL;int e=ssx3_player_script_owned(p,&script);if(e)return e;
 struct ssx3_player_manager *m=p->manager_owner;
 if(!m||!m->gameplay||m->gameplay->players!=m||!m->gameplay->process)return ENODATA;
 struct ssx3_ai_paths *paths=&m->gameplay->process->ai_paths;
 if(!paths->initialized||(paths->manager&&paths->manager!=m))return ENODATA;
 if(paths->replacing||paths->retiring)return EBUSY;
 if(paths->data.primary_count>INT32_MAX||paths->data.secondary_count>INT32_MAX)return EOVERFLOW;
 if((paths->data.primary_count&&!paths->data.primary)||(paths->data.secondary_count&&!paths->data.secondary))return ENODATA;
 *data=&paths->data;return 0;
}
static int32_t index_of(const struct ssx3_player_track_path *paths,size_t count,const struct ssx3_player_track_path *path)
{
 if(path)for(size_t i=0;i<count;i++)if(&paths[i]==path)return (int32_t)i;
 return -1;
}
static int cursor(struct ssx3_player_track_cursor *c,struct ssx3_replay_frame *f,int restore)
{
 unsigned char bytes[32]={0};int e;
 if(restore){e=ssx3_replay_frame_read(f,bytes,sizeof bytes);if(e)return e;}
 if(restore){memcpy(c->segment_start,bytes,16);memcpy(&c->travelled,bytes+16,4);memcpy(&c->segment,bytes+20,4);return 0;}
 memcpy(bytes,c->segment_start,16);memcpy(bytes+16,&c->travelled,4);memcpy(bytes+20,&c->segment,4);
 return ssx3_replay_frame_write(f,bytes,sizeof bytes);
}
int ssx3_player_replay_track_write(struct ssx3_player *p,struct ssx3_replay_frame *f)
{
 if(!p||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 const struct ssx3_player_track_data *d=NULL;int e=owner(p,&d);if(e)return e;
 int32_t ids[2]={index_of(d->secondary,d->secondary_count,p->track.course_path),index_of(d->primary,d->primary_count,p->track.other_path)};
 if((p->track.course_path&&ids[0]<0)||(p->track.other_path&&ids[1]<0))return ENODATA;
 e=cursor(&p->track.other_cursor,f,0);if(e)return e;e=cursor(&p->track.course_cursor,f,0);if(e)return e;
 return ssx3_replay_frame_write(f,ids,sizeof ids);
}
int ssx3_player_replay_track_restore(struct ssx3_player *p,struct ssx3_replay_frame *f)
{
 if(!p||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 const struct ssx3_player_track_data *d=NULL;int e=owner(p,&d);if(e)return e;
 e=cursor(&p->track.other_cursor,f,1);if(e)return e;e=cursor(&p->track.course_cursor,f,1);if(e)return e;
 int32_t ids[2];e=ssx3_replay_frame_read(f,ids,sizeof ids);if(e)return e;
 if(ids[0]<-1||ids[1]<-1)return EBADMSG;
 if((ids[0]>=0&&(size_t)ids[0]>=d->secondary_count)||(ids[1]>=0&&(size_t)ids[1]>=d->primary_count))return ERANGE;
 p->track.course_path=ids[0]<0?NULL:&d->secondary[ids[0]];p->track.other_path=ids[1]<0?NULL:&d->primary[ids[1]];return 0;
}
int ssx3_player_replay_finish_restore(struct ssx3_player *p)
{
 if(!p)return EINVAL;struct ssx3_player_script *script=NULL;int e=ssx3_player_script_owned(p,&script);if(e)return e;
 struct ssx3_player_initial_animation *r=&p->load_prefix.animation;
 if(r->player!=p||!r->animation||!r->animation->scene||!r->animation->registry)return ENODATA;
 if(!p->scene_lifetime||r->animation->scene!=ssx3_menu_scene_lifetime_scene(p->scene_lifetime))return ENODATA;
 e=ssx3_player_physics_discontinuity(p);if(e)return e;
 ssx3_player_publish_focus(p);
 enum ssx3_menu_animation_eval_result result=ssx3_menu_animation_evaluate_filtered(r->animation,0);
 if(result!=SSX3_MENU_ANIMATION_EVAL_OK)return ssx3_menu_animation_eval_error(r->animation,result,EIO,ENOTSUP);
 if(!ssx3_menu_scene_update_pose_matrices(r->animation->scene))return r->animation->scene->pose_error?r->animation->scene->pose_error:EIO;
 return ssx3_player_rider_collision_refresh(&p->motion);
}
