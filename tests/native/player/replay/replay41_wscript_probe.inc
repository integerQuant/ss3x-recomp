#include "scripts/wscript_replay.h"
#include "scripts/wscript_program.h"
#include "gameplay/world/world_section_map.h"
#include "gameplay/session/replay_recording.h"
#include "gameplay/course/course_input.h"

struct replay41_map_pair {struct ssx3_world_map_value key,value;};
struct replay41_map_capture {struct ssx3_world_section_map *map;struct replay41_map_pair *pairs;size_t count;};
struct replay41_wscript_cleanup {
 struct row44_mission_cleanup mission;
 struct shared_fixture *scope;
 struct ssx3_replay_frame frame,after,short_frame;
 struct replay41_map_capture maps[50];
 struct ssx3_wscript_mission_node *nodes[2];
 struct ssx3_world_section_map *prepared_map,*identity_map;
 struct ssx3_wscript_program_catalog identity_catalog;
 int input_owned;
};
static size_t replay41_map_count(const struct ssx3_world_section_map *m)
{
 size_t count=0;for(uint32_t i=0;i<=m->mask;i++)for(const struct ssx3_world_map_bucket *b=&m->buckets[i];b;b=b->next)if(b->value.type)++count;return count;
}
static int replay41_map_capture(struct replay41_map_capture *out,struct ssx3_world_section_map *m)
{
 out->map=m;size_t count=replay41_map_count(m);if(count>SIZE_MAX/sizeof *out->pairs)return EOVERFLOW;
 out->pairs=count?calloc(count,sizeof *out->pairs):NULL;if(count&&!out->pairs)return ENOMEM;
 for(uint32_t i=0;i<=m->mask;i++)for(struct ssx3_world_map_bucket *b=&m->buckets[i];b;b=b->next)if(b->value.type){struct replay41_map_pair *pair=&out->pairs[out->count++];ssx3_world_map_value_assign(&pair->key,&b->key);ssx3_world_map_value_assign(&pair->value,&b->value);}
 return 0;
}
static int replay41_value_equal(const struct ssx3_world_map_value *,const struct ssx3_world_map_value *,unsigned);
static int replay41_map_equal(const struct ssx3_world_section_map *a,const struct ssx3_world_section_map *b,unsigned depth)
{
 if(depth>64||!a||!b||replay41_map_count(a)!=replay41_map_count(b))return 0;
 for(uint32_t i=0;i<=a->mask;i++)for(const struct ssx3_world_map_bucket *x=&a->buckets[i];x;x=x->next)if(x->value.type){
  int found=0;for(uint32_t j=0;j<=b->mask&&!found;j++)for(const struct ssx3_world_map_bucket *y=&b->buckets[j];y;y=y->next)if(y->value.type&&replay41_value_equal(&x->key,&y->key,depth+1)&&replay41_value_equal(&x->value,&y->value,depth+1)){found=1;break;}
  if(!found)return 0;
 }
 return 1;
}
static int replay41_value_equal(const struct ssx3_world_map_value *a,const struct ssx3_world_map_value *b,unsigned depth)
{
 if(a->type!=b->type)return 0;
 if(a->type==4)return replay41_map_equal(a->value.map,b->value.map,depth+1);
 if(a->type==5)return a->value.program==b->value.program&&a->auxiliary==b->auxiliary;
 return a->value.bits==b->value.bits;
}
static int replay41_map_check(const struct replay41_map_capture *capture)
{
 struct ssx3_world_section_map *m=capture->map;if(!m||replay41_map_count(m)!=capture->count)return EIO;
 for(size_t i=0;i<capture->count;i++){
  const struct replay41_map_pair *pair=&capture->pairs[i];int found=0;
  for(uint32_t j=0;j<=m->mask&&!found;j++)for(struct ssx3_world_map_bucket *b=&m->buckets[j];b;b=b->next)if(b->value.type&&replay41_value_equal(&pair->key,&b->key,0)&&replay41_value_equal(&pair->value,&b->value,0)){found=1;break;}
  if(!found)return EIO;
 }
 return 0;
}
static void replay41_capture_release(struct replay41_wscript_cleanup *c)
{
 for(unsigned i=0;i<50;i++){
  struct replay41_map_capture *m=&c->maps[i];struct ssx3_world_map_value empty={0};
  for(size_t j=0;j<m->count;j++){ssx3_world_map_value_assign(&m->pairs[j].key,&empty);ssx3_world_map_value_assign(&m->pairs[j].value,&empty);}
  free(m->pairs);m->pairs=NULL;m->count=0;m->map=NULL;
 }
}
static int replay41_wscript_retire(void *payload)
{
 struct replay41_wscript_cleanup *c=payload;
 replay41_capture_release(c);ssx3_world_section_map_release(&c->prepared_map);ssx3_world_section_map_release(&c->identity_map);ssx3_wscript_program_catalog_close(&c->identity_catalog);
 int e=ssx3_replay_frame_close(&c->frame);if(e)return e;e=ssx3_replay_frame_close(&c->after);if(e)return e;e=ssx3_replay_frame_close(&c->short_frame);if(e)return e;
 if(c->input_owned&&c->mission.f->game.course_input){e=ssx3_native_gameplay_close_course_input(&c->mission.f->game);if(e)return e;}
 return row44_mission_cleanup_resume(&c->mission);
}
static const struct ssx3_wscript_mission_program_ref *replay41_definition_program(const struct ssx3_wscript_mission_definition *d,const struct ssx3_grid_metadata *owner)
{
 for(unsigned i=0;i<13;i++)if(d->handlers[i].owner==owner&&d->handlers[i].data&&d->handlers[i].available)return &d->handlers[i];
 for(unsigned i=0;i<4;i++)if(d->challenge_handlers[i].owner==owner&&d->challenge_handlers[i].data&&d->challenge_handlers[i].available)return &d->challenge_handlers[i];
 for(size_t i=0;i<d->child_count;i++)for(unsigned j=0;j<13;j++)if(d->children[i].handlers[j].owner==owner&&d->children[i].handlers[j].data&&d->children[i].handlers[j].available)return &d->children[i].handlers[j];
 return NULL;
}
static int replay41_no_start(const struct ssx3_wscript_mission_definition *d)
{
 if(d->handlers[0].data&&d->handlers[0].available)return 0;
 return !d->child_count||!d->children[0].handlers[0].data||!d->children[0].handlers[0].available;
}
static int replay41_node_present(struct ssx3_wscript_mission_node *head,const struct ssx3_wscript_mission_node *node)
{for(;head;head=head->next)if(head==node)return 1;return 0;}
static int player_replay41_wscript_probe(struct shared_fixture *s)
{
 if(!s||!s->f||s->body_payload||s->body_retire)return EINVAL;
 struct player_speech_fixture *f=s->f;struct ssx3_wscript_process *p=&f->world_scripts;
 if(p->mission_standby||p->mission_active||p->mission_pending||p->map_process!=&f->world.maps||ssx3_wscript_continuation_busy(p))return EBUSY;
 struct replay41_wscript_cleanup *c=calloc(1,sizeof *c);if(!c)return ENOMEM;c->mission.f=f;c->scope=s;s->body_payload=c;s->body_retire=replay41_wscript_retire;
 int e=0;size_t records[2]={0};unsigned source[2]={0,1};int start=0;size_t maps=0,values=0;uint32_t encoded_bytes=0;
 const struct ssx3_wscript_program *program=NULL;struct ssx3_wscript_mission_program_ref program_source={0};uint32_t instruction=0;
 struct ssx3_game_services_owner *services=f->sound->process->services;
 #define RW41(x) do{if(!(x)){e=EIO;fprintf(stderr,"REPLAY41_WSCRIPT_STOP line=%d stage=%s bytes=%u short=%u error=%d\n",__LINE__,s->stage,c->frame.bytes,c->short_frame.bytes,e);goto out;}}while(0)
 s->stage="Replay41 original mission metadata";
 for(unsigned i=0;i<2;i++){c->mission.loaded[i]=1;e=career_awards28_world(f,i?5:0,&c->mission.sections[i]);if(e)goto out;
  e=row44_mission_definition_open(&c->mission.assets[i],&f->world.parent,c->mission.sections[i],i==0,&records[i]);if(e)goto out;}
 for(unsigned i=0;i<2&&!start;i++)for(size_t j=0;j<c->mission.assets[i].count;j++)if(replay41_no_start(&c->mission.assets[i].records[j])&&row44_definition_owns_program(&c->mission.assets[i].records[j],f->world.parent.metadata.slots[c->mission.sections[i]].value)){source[0]=i;records[0]=j;start=1;break;}
 int32_t first_id=c->mission.assets[source[0]].records[records[0]].source_kind;
 int distinct=0;for(unsigned i=0;i<2&&!distinct;i++)for(size_t j=0;j<c->mission.assets[i].count;j++)if(c->mission.assets[i].records[j].source_kind!=first_id){source[1]=i;records[1]=j;distinct=1;break;}
 RW41(distinct);
 for(unsigned i=0;i<2;i++){
  struct ssx3_wscript_mission_asset *a=&c->mission.assets[source[i]];struct ssx3_wscript_mission_definition *d=&a->records[records[i]];
  e=ssx3_wscript_mission_construct(p,d,(int32_t)c->mission.sections[source[i]],a->challenge_records?d->source_kind:-1,a->challenge_records,i==1,&c->nodes[i]);if(e)goto out;c->mission.constructed=1;
 }
 if(start){e=ssx3_wscript_mission_activate(p,c->nodes[0]);if(e)goto out;RW41(c->nodes[0]->runtime_values&&c->nodes[0]->state==1&&!c->nodes[0]->activation_stage);}
 else ssx3_wscript_mission_move_active(p,c->nodes[0]);
 s->stage="Replay41 real program references through map API";
 struct ssx3_grid_metadata *origin=f->world.parent.metadata.slots[c->mission.sections[0]].value;
 for(size_t i=0;i<c->mission.assets[0].count&&!program;i++){
  const struct ssx3_wscript_mission_program_ref *ref=replay41_definition_program(&c->mission.assets[0].records[i],origin);if(!ref)continue;
  const struct ssx3_wscript_program *candidate=NULL;e=ssx3_wscript_program_catalog_get(&p->programs,ref,&candidate);if(e)goto out;
  if(candidate->function_count&&candidate->instruction_count){program=candidate;program_source=*ref;}
 }
 RW41(program);instruction=program->instructions[0];
 e=ssx3_world_section_map_open(&c->prepared_map,32);if(e)goto out;
 struct ssx3_world_map_value key_a={.type=1},key_b={.type=1},function={.type=5},nested={.type=4};
 key_a.value.bits=(uint32_t)c->nodes[0]->definition.source_kind;key_b.value.bits=(uint32_t)c->nodes[1]->definition.source_kind;
 function.value.program=program;function.auxiliary=0;nested.value.map=c->prepared_map;
 e=ssx3_world_section_map_assign(c->prepared_map,&key_a,&function);if(e)goto out;
 struct ssx3_world_section_map *destination=p->map_process->sections.slots[c->mission.sections[1]]->map;
 e=ssx3_world_section_map_assign(destination,&key_a,&nested);if(e)goto out;
 e=ssx3_world_section_map_assign(destination,&key_b,&function);if(e)goto out;
 {const struct ssx3_wscript_program *other=NULL;e=ssx3_wscript_program_catalog_get(&c->identity_catalog,&program_source,&other);if(e)goto out;
  struct ssx3_world_map_value same=function,empty={0};same.value.program=other;if(other->function_count>1)same.auxiliary=1;
  RW41(other!=program&&ssx3_world_map_value_equal(&function,&same));
  e=ssx3_world_section_map_open(&c->identity_map,8);if(e)goto out;e=ssx3_world_section_map_assign(c->identity_map,&function,&key_a);if(e)goto out;
  struct ssx3_world_map_value *found=ssx3_world_section_map_lookup(c->identity_map,&same,&empty);RW41(found&&found->type==1&&found->value.bits==key_a.value.bits);
  ssx3_world_section_map_release(&c->identity_map);ssx3_wscript_program_catalog_close(&c->identity_catalog);}
 ssx3_world_section_map_release(&c->prepared_map);
 for(unsigned i=0;i<2;i++)ssx3_wscript_mission_asset_close(&c->mission.assets[i]);
 RW41(p->mission_active==c->nodes[0]&&p->mission_pending==c->nodes[1]&&!p->mission_standby);
 for(unsigned i=0;i<50;i++)if(p->map_process->sections.slots[i]){e=replay41_map_capture(&c->maps[i],p->map_process->sections.slots[i]->map);if(e)goto out;++maps;values+=c->maps[i].count;}
 RW41(maps>=2);
 e=ssx3_replay_frame_allocate(&c->frame,0x14000);if(e)goto out;e=ssx3_replay_frame_allocate(&c->after,0x14000);if(e)goto out;e=ssx3_replay_frame_allocate(&c->short_frame,928);if(e)goto out;
 s->stage="Replay41 native WScript encoding";
 e=ssx3_game_services_wscript_replay_write(services,p,&c->frame);if(e)goto out;
 {struct ssx3_replay_frame original;ssx3_replay_frame_initialize(&original);e=ssx3_replay_frame_bind(&original,c->frame.payload,c->frame.bytes);if(e)goto out;
  RW41(ssx3_game_services_wscript_replay_restore(services,p,&original)==ENOTSUP&&original.read_cursor==original.payload);e=ssx3_replay_frame_close(&original);if(e)goto out;}
 RW41(c->frame.program_count==1);encoded_bytes=c->frame.bytes;
 {const struct ssx3_wscript_program *held=NULL;e=ssx3_replay_frame_program_get(&c->frame,1,&held);if(e)goto out;RW41(held==program);}
 s->stage="Replay41 native view loan";
 {struct ssx3_replay_frame view;ssx3_replay_frame_initialize(&view);e=ssx3_replay_frame_bind_native(&view,&c->frame,c->frame.payload,c->frame.bytes);if(e)goto out;
  int reset_error=ssx3_replay_frame_reset_metadata(&c->frame),write_error=ssx3_replay_frame_rewind_write(&c->frame),close_error=ssx3_replay_frame_close(&c->frame);
  e=ssx3_game_services_wscript_replay_restore(services,p,&view);int view_error=ssx3_replay_frame_close(&view);if(e)goto out;if(view_error){e=view_error;goto out;}
  RW41(reset_error==EBUSY&&write_error==EBUSY&&close_error==EBUSY&&!c->frame.reference_borrowers&&c->frame.program_count==1);}
 s->stage="Replay41 real recording owner view preflight";
 if(!f->game.course_input){e=ssx3_native_gameplay_open_course_input(&f->game);c->input_owned=f->game.course_input!=NULL;if(e)goto out;}
 e=ssx3_native_gameplay_initialize_replay_recording(&f->game);if(e)goto out;
 {struct ssx3_native_replay *r=f->game.replay;struct ssx3_replay_frame view;ssx3_replay_frame_initialize(&view);
  e=ssx3_replay_frame_bind_native(&view,&r->frames.frame[0],r->frames.frame[0].payload,0);if(e)goto out;
  unsigned char before[sizeof *r];memcpy(before,r,sizeof before);int reset_error=ssx3_native_replay_reset_recording(r,f->game.players->human_count),close_error=ssx3_replay_frames_close(&r->frames);int unchanged=!memcmp(before,r,sizeof before);
  e=ssx3_replay_frame_close(&view);if(e)goto out;RW41(reset_error==EBUSY&&close_error==EBUSY&&unchanged);
  e=ssx3_native_replay_reset_recording(r,f->game.players->human_count);if(e)goto out;RW41(r->frames.available.count==10);}
 for(unsigned cycle=0;cycle<2;cycle++){
  s->stage="Replay41 WScript partial list restore";ssx3_replay_frame_rewind_write(&c->short_frame);
  RW41(ssx3_game_services_wscript_replay_write(services,p,&c->short_frame)==ENOSPC&&c->short_frame.bytes==928);
  ssx3_replay_frame_rewind_read(&c->short_frame);
  RW41(ssx3_game_services_wscript_replay_restore(services,p,&c->short_frame)==ENODATA&&c->short_frame.read_cursor==c->short_frame.payload+928);
  RW41(!p->mission_active&&!p->mission_pending&&replay41_node_present(p->mission_standby,c->nodes[0])&&replay41_node_present(p->mission_standby,c->nodes[1]));
  s->stage="Replay41 WScript full restore";ssx3_replay_frame_rewind_read(&c->frame);
  e=ssx3_game_services_wscript_replay_restore(services,p,&c->frame);if(e)goto out;
  RW41(p->mission_active==c->nodes[0]&&p->mission_pending==c->nodes[1]&&!p->mission_standby&&c->frame.read_cursor==c->frame.payload+c->frame.bytes);
  for(unsigned i=0;i<50;i++)if(c->maps[i].map){RW41(p->map_process->sections.slots[i]&&p->map_process->sections.slots[i]->map==c->maps[i].map);e=replay41_map_check(&c->maps[i]);if(e)goto out;}
  ssx3_replay_frame_rewind_write(&c->after);e=ssx3_game_services_wscript_replay_write(services,p,&c->after);if(e)goto out;
  RW41(c->after.bytes==c->frame.bytes&&!memcmp(c->after.payload,c->frame.payload,920));
 }
 s->stage="Replay41 frame program lifetime after metadata retirement";
 replay41_capture_release(c);
 e=ssx3_replay_frame_close(&c->after);if(e)goto out;e=ssx3_replay_frame_close(&c->short_frame);if(e)goto out;
 for(unsigned i=0;i<2;i++){e=ssx3_wscript_retire_category(p,c->mission.sections[i]);if(e)goto out;c->mission.loaded[i]=0;}
 RW41(!p->mission_active&&!p->mission_pending&&!p->mission_standby);c->mission.constructed=0;
 for(unsigned i=0;i<2;i++)RW41(!f->world.parent.metadata.slots[c->mission.sections[i]].value&&!p->map_process->sections.slots[c->mission.sections[i]]);
 {const struct ssx3_wscript_program *held=NULL;e=ssx3_replay_frame_program_get(&c->frame,1,&held);if(e)goto out;
  RW41(held==program&&held->references==1&&held->instruction_count&&held->instructions[0]==instruction);}
 e=ssx3_replay_frame_close(&c->frame);if(e)goto out;
 fprintf(stderr,"REPLAY41_WSCRIPT_IDENTITY_PASS actual_same_LUN_two_catalogs map_key_lookup function_index_key_quirk_preserved cross_section_and_nested_reference_alias\n");
 fprintf(stderr,"REPLAY41_WSCRIPT_LOANS_PASS real_catalog_and_metadata_eviction_frame_keeps_program native_view_blocks_mutation recording_reset_preflight_and_reuse\n");
 fprintf(stderr,"REPLAY41_WSCRIPT_RESTORE_PASS actual_original_definitions nodes=2 maps=%zu values=%zu runtime_map=%d byte_count=%u native_Source_operation identity_and_program_loans\n",maps,values,start,encoded_bytes);
 fprintf(stderr,"REPLAY41_WSCRIPT_PARTIAL_PASS committed_prefix_and_list_drain real_node_retained full_restore_reuse=2 original_encoding_refused\n");
out:
 if(e)shared_fixture_fail(s,e);
 {int cleanup=s->body_retire(s->body_payload);if(!cleanup){s->body_retire=NULL;s->body_payload=NULL;}if(!e)e=cleanup;}
 if(!e)fprintf(stderr,"REPLAY41_WSCRIPT_COMPONENT_PASS metadata_and_program_retirement no_full_Replay_frame_claim\n");
 #undef RW41
 return e;
}
