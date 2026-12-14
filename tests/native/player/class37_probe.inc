#include "grid/actors/actor_snapshot.h"
#include "grid/objects/class9_owner.h"
#include "replay/replay_frames.h"
#include "grid/actors/disabled_actor.h"
#include "rendering/startup/graphics_owner.h"
#include "services/numeric/renderer_numeric.h"
static uint32_t class37_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int class37_drain(struct ssx3_renderer *r)
{
 struct ssx3_command_banks *banks=&r->owner->commands;
 for(unsigned bank=0;bank<2;bank++)if(banks->bank[bank].used){
  ssx3_command_bank_select(banks,bank);ssx3_command_bank_sort(r,banks);
  ssx3_command_bank_execute_before(banks,r,64);
  if(banks->cursor||ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,bank))return EIO;
 }
 return 0;
}
static int player_class37_stream_probe(struct player_speech_fixture *f,const struct ssx3_grid_script_actor_services *s,
 struct ssx3_grid_object *debris)
{
 struct ssx3_grid_actor_snapshot_restore restore={0};
 struct ssx3_replay_frame frame={0},small={0},view={0};
 struct ssx3_grid_class9_actor *fence=NULL;
 struct ssx3_grid_actor_process *actors=s->actors;
 struct ssx3_renderer *r=s->render->renderer;
 struct ssx3_world_resource_collection *c=s->world->categories[8];
 struct ssx3_grid_object *object=c&&c->slots[3]&&c->count[3]>126?c->slots[3][126].object:NULL;
 int e=0,done=0;const char *stage="authored Class11 admission";
 uint32_t written=0;
 #define C37_REQUIRE(x) do{if(!(x)){fprintf(stderr,"CLASS37_ASSERT line=%d\n",__LINE__);e=EIO;goto cleanup;}}while(0)
 C37_REQUIRE(object&&object!=debris&&!object->actor&&debris->actor&&debris->actor->source_class==11);
 C37_REQUIRE(debris->actor->disabled&&debris->actor->disabled->debris_remaining>0&&debris->actor->disabled->debris_count==17);
 stage="Class9 real constructor";
 const uint32_t words[4]={0,1,UINT32_C(0x3f800000),0};
 struct ssx3_player_impact impact={.axis={1,0,0,0},.strength=250.0f};
 ssx3_native_project_vector(impact.origin,s->render->unit_axes[0],object->draw.lighting_subject.transform);
 e=ssx3_grid_class9_open_impact(&fence,s,object,words,&impact);if(e)goto cleanup;
 e=ssx3_grid_actor_process_flush(actors,1);if(e)goto cleanup;
 size_t count=0;for(struct ssx3_grid_actor *a=actors->buckets[1].active.first;a;a=a->next){
  C37_REQUIRE(a==object->actor||a==debris->actor);++count;}
 C37_REQUIRE(count==2&&!actors->buckets[1].pending.first);
 uint32_t next=actors->source_counters?actors->source_counters->next_id:actors->next_id;
 e=ssx3_replay_frame_allocate(&frame,256);if(e)goto cleanup;
 stage="actual bucket writer";
 e=ssx3_grid_actor_snapshot_write(actors,1,&frame,&written);if(e)goto cleanup;
 C37_REQUIRE(written==2&&frame.bytes==88&&class37_word(frame.payload)==2&&class37_word(frame.payload+4)==0);
 unsigned first=(unsigned)(class37_word(frame.payload+8)&0xffffu);
 size_t first_size=first==9?52:28;
 const unsigned char *nine=frame.payload+8+(first==9?0:first_size);
 const unsigned char *eleven=frame.payload+8+(first==11?0:first_size);
 C37_REQUIRE((class37_word(nine)&0xffffu)==9&&(class37_word(eleven)&0xffffu)==11);
 stage="real output capacity failure";
 e=ssx3_replay_frame_allocate(&small,8);if(e)goto cleanup;
 e=ssx3_grid_actor_snapshot_write(actors,1,&small,&written);
 C37_REQUIRE(e==ENOSPC&&!written&&small.bytes==8);e=0;
 stage="truncated header";
 e=ssx3_replay_frame_bind(&view,frame.payload,7);if(e)goto cleanup;
 e=ssx3_grid_actor_snapshot_restore(&restore,s,1,&view,&done);
 C37_REQUIRE(e==ENODATA&&!done&&view.read_cursor==view.payload);
 e=ssx3_grid_actor_snapshot_abort(&restore);C37_REQUIRE(e==ENODATA&&!restore.stage);e=0;
 stage="live object conflict and cached error";
 ssx3_replay_frame_rewind_read(&frame);
 e=ssx3_grid_actor_snapshot_restore(&restore,s,1,&frame,&done);
 C37_REQUIRE(e==EBUSY&&!done&&restore.restored==0);
 unsigned char *stopped=frame.read_cursor;
 e=ssx3_grid_actor_snapshot_restore(&restore,s,1,&frame,&done);
 C37_REQUIRE(e==EBUSY&&!done&&frame.read_cursor==stopped);
 e=ssx3_grid_actor_snapshot_abort(&restore);C37_REQUIRE(e==EBUSY&&!restore.stage);e=0;
 stage="committed prefix before second object conflict";
 struct ssx3_grid_object *first_object=first==9?object:debris;
 e=ssx3_grid_actor_retire(first_object->actor);if(e)goto cleanup;
 if(first==9)fence=NULL;
 ssx3_replay_frame_rewind_read(&frame);
 e=ssx3_grid_actor_snapshot_restore(&restore,s,1,&frame,&done);
 C37_REQUIRE(e==EBUSY&&!done&&restore.restored==1&&first_object->actor&&frame.read_cursor==frame.payload+frame.bytes);
 stopped=frame.read_cursor;struct ssx3_grid_actor *prefix=first_object->actor;
 e=ssx3_grid_actor_snapshot_restore(&restore,s,1,&frame,&done);
 C37_REQUIRE(e==EBUSY&&restore.restored==1&&first_object->actor==prefix&&frame.read_cursor==stopped);
 e=ssx3_grid_actor_snapshot_abort(&restore);C37_REQUIRE(e==EBUSY&&!restore.stage&&first_object->actor==prefix);e=0;
 e=ssx3_grid_actor_retire(object->actor);fence=NULL;if(e)goto cleanup;
 e=ssx3_grid_actor_retire(debris->actor);if(e)goto cleanup;
 e=class37_drain(r);if(e)goto cleanup;
 C37_REQUIRE(ssx3_deferred_close(&s->render->deferred));
 for(unsigned pass=0;pass<2;pass++){
  stage="real bucket restore and Source merge";
  ssx3_replay_frame_rewind_read(&frame);done=0;
  e=ssx3_grid_actor_snapshot_restore(&restore,s,1,&frame,&done);if(e)goto cleanup;
  C37_REQUIRE(done&&!restore.stage&&frame.read_cursor==frame.payload+frame.bytes);
  C37_REQUIRE(object->actor&&object->actor->source_class==9&&object->actor->class9&&
   debris->actor&&debris->actor->source_class==11&&debris->actor->disabled&&!actors->buckets[1].pending.first);
  fence=object->actor->class9;struct ssx3_grid_disabled_actor *d=debris->actor->disabled;
  unsigned char again[52];size_t bytes=0;
  e=ssx3_grid_class9_write_stream(fence,again,sizeof again,&bytes);if(e)goto cleanup;
  C37_REQUIRE(bytes==52&&!memcmp(again,nine,12)&&!memcmp(again+16,nine+16,36));
  e=ssx3_grid_debris_actor_write_stream(d,again,sizeof again,&bytes);if(e)goto cleanup;
  C37_REQUIRE(bytes==28&&!memcmp(again,eleven,12)&&class37_word(again+16)==UINT32_C(0xbf800000)&&
   !memcmp(again+20,eleven+20,8)&&!d->debris_parts&&!d->debris_count);
  C37_REQUIRE((actors->source_counters?actors->source_counters->next_id:actors->next_id)==next);
  stage="restored frame and inactive debris draw";
  float before[48];memcpy(before,fence->positions,sizeof before);float displacement=fence->displacement;
  e=ssx3_grid_actor_process_update(actors,1,s->world,s->scene,NULL,s->render,0);if(e)goto cleanup;
  C37_REQUIRE(object->actor&&object->actor->class9==fence&&fence->displacement!=displacement&&memcmp(before,fence->positions,sizeof before));
  C37_REQUIRE(d->debris_remaining==-1.0f&&!d->debris_parts&&!d->debris_count);
  struct ssx3_patch_source_world patch={.light_cache=&f->world.light_cache,.light_regions=&f->world.light_regions,
   .setting_world=f->world.light_settings,.setting_query=&f->world.light_query,.frame=r->frame_number};
  struct ssx3_patch_command *cursor=r->patch_cursor;
  e=ssx3_grid_debris_actor_draw(d,r,&patch);if(e)goto cleanup;C37_REQUIRE(r->patch_cursor==cursor);
  stage="ordinary retirement and deferred release";
  e=ssx3_grid_actor_process_retire_all(actors,1);fence=NULL;if(e)goto cleanup;
  e=class37_drain(r);if(e)goto cleanup;C37_REQUIRE(ssx3_deferred_close(&s->render->deferred));
  C37_REQUIRE(!object->actor&&!debris->actor&&!actors->class_count[9]&&!actors->class_count[11]);
 }
 stage="empty bucket writer and restore reuse";
 ssx3_replay_frame_rewind_write(&frame);written=99;
 e=ssx3_grid_actor_snapshot_write(actors,1,&frame,&written);if(e)goto cleanup;
 C37_REQUIRE(!written&&frame.bytes==8&&!class37_word(frame.payload));
 ssx3_replay_frame_rewind_read(&frame);done=0;
 e=ssx3_grid_actor_snapshot_restore(&restore,s,1,&frame,&done);if(e)goto cleanup;
 C37_REQUIRE(done&&!restore.stage&&frame.read_cursor==frame.payload+8);
 fprintf(stderr,"CLASS37_STREAM_PASS actual_EC570_EC700_ECF30 authored_0F08_native13 Class9_declared_ctor writer_fields countdown_minus1 real_mesh_frame retained_prefix capacity_error cached_abort reuse2 retired\n");
cleanup:
 if(e)fprintf(stderr,"CLASS37_FAILURE stage=%s error=%d restore_stage=%u restored=%d\n",stage,e,restore.stage,restore.restored);
 if(restore.stage){int x=ssx3_grid_actor_snapshot_abort(&restore);if(restore.stage)return x?x:EBUSY;}
 if(object&&object->actor){int x=ssx3_grid_actor_retire(object->actor);if(!e)e=x;}
 if(debris&&debris->actor){int x=ssx3_grid_actor_retire(debris->actor);if(!e)e=x;}
 {int x=class37_drain(r);if(!e)e=x;}
 if(!ssx3_deferred_close(&s->render->deferred)&&!e)e=EBUSY;
 ssx3_replay_frame_close(&small);ssx3_replay_frame_close(&frame);
 #undef C37_REQUIRE
 return e;
}
