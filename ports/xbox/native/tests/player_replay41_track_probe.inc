#include "native_player_replay_track.h"
#include "native_player_focus.h"

struct replay41_track_cleanup {
 struct ssx3_player *player;
 struct ssx3_replay_frame prefix,baseline,after,short_frame,view;
 int baseline_valid;
};
static int replay41_track_retire(struct replay41_track_cleanup *c)
{
 int e=ssx3_replay_frame_close(&c->view);if(e)return e;
 if(c->baseline_valid){
  ssx3_replay_frame_rewind_read(&c->prefix);e=ssx3_player_replay_prefix_restore(c->player,&c->prefix);if(e)return e;
  ssx3_replay_frame_rewind_read(&c->baseline);e=ssx3_player_replay_track_restore(c->player,&c->baseline);if(e)return e;c->baseline_valid=0;
 }
 e=ssx3_replay_frame_close(&c->short_frame);if(e)return e;
 e=ssx3_replay_frame_close(&c->after);if(e)return e;
 e=ssx3_replay_frame_close(&c->baseline);if(e)return e;
 return ssx3_replay_frame_close(&c->prefix);
}
static int player_replay41_track_probe(struct shared_fixture *scope,struct replay41_track_cleanup *c)
{
 struct player_speech_fixture *f=scope->f;int e=0;
 c->player=f->game.players->players[0];struct ssx3_player *p=c->player;
 const struct ssx3_player_track_data *d=&f->game.process->ai_paths.data;
 #define RT41(x) do{if(!(x)){e=EIO;fprintf(stderr,"REPLAY41_TRACK_STOP line=%d stage=%s bytes=%u short=%u\n",__LINE__,scope->stage,c->baseline.bytes,c->short_frame.bytes);goto out;}}while(0)
 scope->stage="Replay41 actual AIPaths cursor snapshot";
 e=ssx3_replay_frame_allocate(&c->prefix,0x690);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->baseline,72);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->after,72);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->short_frame,63);if(e)goto out;
 e=ssx3_player_replay_prefix_write(p,&c->prefix);if(e)goto out;
 e=ssx3_player_replay_track_write(p,&c->baseline);if(e)goto out;c->baseline_valid=1;
 RT41(c->baseline.bytes==72&&p->track.other_path&&p->track.course_path);
 const struct ssx3_player_track_path *path=p->track.other_path;RT41(path->segment_count>1);
 size_t target=p->track.other_cursor.segment?0:1;
 float position[4]={path->origin[0],path->origin[1],path->origin[2],1.0f};
 for(size_t i=0;i<target;i++)for(unsigned axis=0;axis<3;axis++)position[axis]+=path->segments[i].direction[axis]*path->segments[i].length;
 for(unsigned axis=0;axis<3;axis++)position[axis]+=path->segments[target].direction[axis]*path->segments[target].length*0.5f;
 for(unsigned cycle=0;cycle<2;cycle++){
  e=ssx3_player_track_attach(&p->track,d,p->selection_index,position,f->game.process->player.recovery_track_ahead);if(e)goto out;
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;e=ssx3_player_replay_track_write(p,&c->after);if(e)goto out;
  RT41(c->after.bytes==72&&memcmp(c->after.payload,c->baseline.payload,64));
  e=ssx3_replay_frame_rewind_write(&c->short_frame);if(e)goto out;
  RT41(ssx3_player_replay_track_write(p,&c->short_frame)==ENOSPC&&c->short_frame.bytes==32);
  e=ssx3_replay_frame_bind_native(&c->view,&c->baseline,c->baseline.payload,63);if(e)goto out;
  RT41(ssx3_player_replay_track_restore(p,&c->view)==ENODATA&&c->view.read_cursor==c->view.payload+32);
  RT41(ssx3_replay_frame_rewind_write(&c->baseline)==EBUSY);
  e=ssx3_replay_frame_close(&c->view);if(e)goto out;
  ssx3_replay_frame_rewind_read(&c->prefix);e=ssx3_player_replay_prefix_restore(p,&c->prefix);if(e)goto out;
  ssx3_replay_frame_rewind_read(&c->baseline);e=ssx3_player_replay_track_restore(p,&c->baseline);if(e)goto out;
  e=ssx3_replay_frame_rewind_write(&c->after);if(e)goto out;e=ssx3_player_replay_track_write(p,&c->after);if(e)goto out;
  RT41(!memcmp(c->after.payload,c->baseline.payload,72));
 }
 scope->stage="Replay41 actual restore pose refresh";
 RT41(p->motion.rider&&p->motion.rider->poses&&p->motion.rider->root_bone>=0&&(size_t)p->motion.rider->root_bone<p->motion.rider->pose_count);
 e=ssx3_player_replay_finish_restore(p);if(e)goto out;
 RT41(p->motion.rider->configured&&!memcmp(p->motion.rider->poses[p->motion.rider->root_bone],p->motion.rider->root.center,16));
 if(p->focus_box)RT41(!memcmp(p->focus_box->position,p->motion.position,16));
 fprintf(stderr,"REPLAY41_TRACK_PASS actual_AIPaths_attach_cursor_ids_partial_restore_views_recovery_reuse=2 bytes=72\n");
 fprintf(stderr,"REPLAY41_FINISH_PASS actual_Focus_animation_evaluate_pose_matrices_Rider_collision_refresh_no_clock_advance\n");
out:
 if(e){fprintf(stderr,"REPLAY41_TRACK_ERROR error=%d stage=%s\n",e,scope->stage);shared_fixture_fail(scope,e);}
 {int cleanup=replay41_track_retire(c);if(!e)e=cleanup;}
 #undef RT41
 return e;
}
