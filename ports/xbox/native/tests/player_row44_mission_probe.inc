struct row44_mission_snapshot {
 struct ssx3_wscript_mission_node **nodes;
 unsigned char *removed;
 size_t count;
};
struct row44_mission_probe {
 struct row44_mission_snapshot lists[3];
 struct ssx3_wscript_mission_program_ref loan;
 struct ssx3_grid_metadata *metadata;
 unsigned category;
 unsigned char first_byte;
};
static void row44_mission_probe_close(struct row44_mission_probe *probe)
{
 if(!probe)return;
 for(unsigned i=0;i<3;i++){free(probe->lists[i].nodes);free(probe->lists[i].removed);}
 ssx3_wscript_mission_program_release(&probe->loan);memset(probe,0,sizeof *probe);
}
static int row44_mission_snapshot_open(struct row44_mission_snapshot *s,struct ssx3_wscript_mission_node *head,unsigned category)
{
 size_t n=0;for(struct ssx3_wscript_mission_node *p=head;p;p=p->next){if(n==SIZE_MAX)return EOVERFLOW;++n;}
 if(!n)return 0;
 if(n>SIZE_MAX/sizeof *s->nodes)return EOVERFLOW;
 s->nodes=calloc(n,sizeof *s->nodes);s->removed=calloc(n,sizeof *s->removed);
 if(!s->nodes||!s->removed)return ENOMEM;
 s->count=n;size_t i=0;for(struct ssx3_wscript_mission_node *p=head;p;p=p->next)s->nodes[i++]=p;
 i=0;while(i<n&&(uint32_t)s->nodes[i]->section==category)s->removed[i++]=1;
 if(i<n)++i;
 while(i<n&&(uint32_t)s->nodes[i]->section==category)s->removed[i++]=1;
 return 0;
}
static int row44_mission_snapshot_equal(const struct row44_mission_snapshot *s,struct ssx3_wscript_mission_node *head,int retired)
{
 for(size_t i=0;i<s->count;i++){
  if(retired&&s->removed[i])continue;
  if(head!=s->nodes[i])return EIO;
  head=head->next;
 }
 return head?EIO:0;
}
static const struct ssx3_wscript_mission_program_ref *row44_mission_program(const struct ssx3_wscript_mission_node *n,const struct ssx3_grid_metadata *owner)
{
 for(unsigned i=0;i<13;i++)if(n->definition.handlers[i].owner==owner&&n->definition.handlers[i].data&&n->definition.handlers[i].available)return &n->definition.handlers[i];
 for(unsigned i=0;i<4;i++)if(n->definition.challenge_handlers[i].owner==owner&&n->definition.challenge_handlers[i].data&&n->definition.challenge_handlers[i].available)return &n->definition.challenge_handlers[i];
 for(size_t i=0;i<n->definition.child_count;i++)for(unsigned j=0;j<13;j++)
  if(n->definition.children[i].handlers[j].owner==owner&&n->definition.children[i].handlers[j].data&&n->definition.children[i].handlers[j].available)return &n->definition.children[i].handlers[j];
 return NULL;
}
static int row44_mission_probe_open(struct row44_mission_probe *probe,struct ssx3_wscript_process *p,unsigned category)
{
 if(!probe||!p||!p->map_process||!p->map_process->parent||category>=50)return EINVAL;
 struct ssx3_grid_metadata_parent *parent=&p->map_process->parent->metadata;
 if(!parent->slots||category>=parent->count||!parent->slots[category].value||!p->map_process->sections.slots[category])return ENODATA;
 if(probe->metadata)return EBUSY;
 probe->category=category;probe->metadata=parent->slots[category].value;
 struct ssx3_wscript_mission_node *heads[3]={p->mission_standby,p->mission_active,p->mission_pending};
 int e=0,found_shape=0;
 for(unsigned k=0;k<3;k++){
  e=row44_mission_snapshot_open(&probe->lists[k],heads[k],category);if(e)goto fail;
  struct row44_mission_snapshot *s=&probe->lists[k];int passed_nonmatch=0,removed_run=0,passed_second=0;
  for(size_t i=0;i<s->count;i++){
   if(!passed_nonmatch){if(!s->removed[i])passed_nonmatch=1;continue;}
   if(!passed_second&&s->removed[i]){removed_run=1;continue;}
   if(removed_run&&!s->removed[i])passed_second=1;
   if(passed_second&&(uint32_t)s->nodes[i]->section==category){
    found_shape=1;
    if(!probe->loan.owner){const struct ssx3_wscript_mission_program_ref *ref=row44_mission_program(s->nodes[i],probe->metadata);
     if(ref){probe->loan=*ref;e=ssx3_wscript_mission_program_retain(&probe->loan);if(e){probe->loan.owner=NULL;goto fail;}probe->first_byte=*probe->loan.data;}}
   }
  }
 }
 if(!found_shape||!probe->loan.owner){e=ENODATA;goto fail;}
 return 0;
fail:row44_mission_probe_close(probe);return e;
}
static int row44_mission_probe_borrowed(struct row44_mission_probe *probe,struct ssx3_wscript_process *p)
{
 if(!probe||!probe->metadata||!p||!p->paired_section_borrowers[probe->category])return ENODATA;
 int e=ssx3_wscript_retire_category(p,probe->category);if(e!=EBUSY)return e?e:EIO;
 struct ssx3_wscript_mission_node *heads[3]={p->mission_standby,p->mission_active,p->mission_pending};
 for(unsigned i=0;i<3;i++){e=row44_mission_snapshot_equal(&probe->lists[i],heads[i],0);if(e)return e;}
 struct ssx3_grid_metadata_slot *slot=&p->map_process->parent->metadata.slots[probe->category];
 return slot->value==probe->metadata&&p->map_process->sections.slots[probe->category]?0:EIO;
}
static int row44_mission_probe_retire(struct row44_mission_probe *probe,struct ssx3_wscript_process *p)
{
 if(!probe||!probe->metadata||!p)return EINVAL;
 if(p->paired_section_borrowers[probe->category])return EBUSY;
 int e=ssx3_wscript_retire_category(p,probe->category);if(e)return e;
 struct ssx3_wscript_mission_node *heads[3]={p->mission_standby,p->mission_active,p->mission_pending};
 for(unsigned i=0;i<3;i++){e=row44_mission_snapshot_equal(&probe->lists[i],heads[i],1);if(e)return e;}
 struct ssx3_grid_metadata_slot *slot=&p->map_process->parent->metadata.slots[probe->category];
 if(slot->value||slot->state||p->map_process->sections.slots[probe->category])return EIO;
 if(probe->loan.owner!=probe->metadata||!probe->loan.data||*probe->loan.data!=probe->first_byte)return EIO;
 const struct ssx3_wscript_program *program=NULL;e=ssx3_wscript_program_catalog_get(&p->programs,&probe->loan,&program);
 return e?e:program?0:ENODATA;
}
static int row44_mission_probe_reload(struct row44_mission_probe *probe,struct player_speech_fixture *f,int32_t course)
{
 if(!probe||!probe->metadata||!f)return EINVAL;
 unsigned section=0;int e=career_awards28_world(f,course,&section);if(e)return e;
 if(section!=probe->category)return EIO;
 struct ssx3_grid_metadata_slot *slot=&f->world.parent.metadata.slots[section];
 if(!slot->value||slot->value==probe->metadata||slot->state!=3||!f->world.maps.sections.slots[section])return EIO;
 return probe->loan.owner==probe->metadata&&*probe->loan.data==probe->first_byte?0:EIO;
}
static int row44_definition_owns_program(const struct ssx3_wscript_mission_definition *d,const struct ssx3_grid_metadata *owner)
{
 for(unsigned i=0;i<13;i++)if(d->handlers[i].owner==owner&&d->handlers[i].data&&d->handlers[i].available)return 1;
 for(unsigned i=0;i<4;i++)if(d->challenge_handlers[i].owner==owner&&d->challenge_handlers[i].data&&d->challenge_handlers[i].available)return 1;
 for(size_t i=0;i<d->child_count;i++)for(unsigned j=0;j<13;j++)
  if(d->children[i].handlers[j].owner==owner&&d->children[i].handlers[j].data&&d->children[i].handlers[j].available)return 1;
 return 0;
}
static int row44_mission_definition_open(struct ssx3_wscript_mission_asset *asset,struct ssx3_game_world_parent *world,unsigned section,int need_owner,size_t *index)
{
 for(unsigned challenge=0;challenge<2;challenge++){
  int e=challenge?ssx3_wscript_challenge_asset_open(asset,world,section):ssx3_wscript_mission_asset_open(asset,world,section);
  if(e){ssx3_wscript_mission_asset_close(asset);return e;}
  for(size_t i=0;i<asset->count;i++)if(!need_owner||row44_definition_owns_program(&asset->records[i],world->metadata.slots[section].value)){*index=i;return 0;}
  ssx3_wscript_mission_asset_close(asset);
 }
 return ENODATA;
}
struct row44_mission_cleanup {
 struct ssx3_wscript_mission_asset assets[2];
 struct row44_mission_probe probe;
 unsigned sections[2];
 struct player_speech_fixture *f;
 unsigned cleanup_pass;
 int loaded[2],constructed,retired;
};
static int row44_mission_cleanup_resume(void *payload)
{
 struct row44_mission_cleanup *c=payload;if(!c||!c->f)return EINVAL;
 struct ssx3_wscript_process *p=&c->f->world_scripts;int e=0;
 for(unsigned i=0;i<2;i++)ssx3_wscript_mission_asset_close(&c->assets[i]);
 if(c->probe.metadata){e=ssx3_wscript_program_catalog_evict_metadata(&p->programs,c->probe.metadata);if(e)return e;row44_mission_probe_close(&c->probe);}
 while(c->cleanup_pass<6){unsigned i=1u-(c->cleanup_pass&1u);
  if(!c->loaded[i]&&!c->constructed){++c->cleanup_pass;continue;}
  e=ssx3_wscript_retire_category(p,c->sections[i]);if(e)return e;c->loaded[i]=0;++c->cleanup_pass;
  if(!p->mission_standby&&!p->mission_active&&!p->mission_pending){c->constructed=0;if(!c->loaded[0]&&!c->loaded[1])break;}
 }
 if(p->mission_standby||p->mission_active||p->mission_pending||c->loaded[0]||c->loaded[1])return EBUSY;
 free(c);return 0;
}
static int row44_mission_method_cycle(struct shared_fixture *shared,int32_t course_a,int32_t course_b)
{
 struct player_speech_fixture *f=shared->f;
 if(!f||shared->body_retire||shared->body_payload||course_a<0||course_a>=22||course_b<0||course_b>=22||course_a==course_b)return EINVAL;
 struct ssx3_wscript_process *p=&f->world_scripts;struct ssx3_game_world_parent *world=&f->world.parent;
 unsigned sections[2]={0};
 if(p->map_process!=&f->world.maps||p->mission_standby||p->mission_active||p->mission_pending||p->course_reset_stage||p->course_exit_stage||p->challenge_enter_stage||p->paired_scope_borrowers)return EBUSY;
 const struct ssx3_grid_descriptor *descriptor=&world->grid.descriptor;
 int32_t courses[2]={course_a,course_b};
 for(unsigned i=0;i<2;i++){const char *name=f->game.process->game_mode.map_catalog.course_section[courses[i]];
  if(!name)return ENODATA;size_t j=0;while(j<descriptor->section_count&&strcmp(descriptor->sections[j].name,name))++j;
  if(j>=descriptor->section_count||j>=world->metadata.count||j>=50)return ENODATA;
  if(world->metadata.slots[j].state||world->metadata.slots[j].value||world->metadata.slots[j].failure||p->map_process->sections.slots[j])return EBUSY;
  sections[i]=(unsigned)j;
 }
 if(sections[0]==sections[1])return ENODATA;
 struct row44_mission_cleanup *c=calloc(1,sizeof *c);if(!c)return ENOMEM;c->f=f;shared->body_payload=c;shared->body_retire=row44_mission_cleanup_resume;
 memcpy(c->sections,sections,sizeof sections);
 struct ssx3_wscript_mission_asset *assets=c->assets;struct row44_mission_probe *probe=&c->probe;
 size_t records[2]={0};int e=0;
 c->loaded[0]=1;e=career_awards28_world(f,course_a,&sections[0]);if(e)goto done;
 c->loaded[1]=1;e=career_awards28_world(f,course_b,&sections[1]);if(e)goto done;
 if(sections[0]==sections[1]){e=ENODATA;goto done;}
 for(unsigned i=0;i<2;i++){
  e=row44_mission_definition_open(&assets[i],world,sections[i],i==0,&records[i]);if(e)goto done;
 }
 for(unsigned i=0;i<5;i++){
  unsigned k=i&1u;struct ssx3_wscript_mission_node *node=NULL;
  struct ssx3_wscript_mission_definition *d=&assets[k].records[records[k]];
  e=ssx3_wscript_mission_construct(p,d,(int32_t)sections[k],assets[k].challenge_records?d->source_kind:-1,assets[k].challenge_records,0,&node);
  if(e)goto done;c->constructed=1;
 }
 for(unsigned i=0;i<2;i++)ssx3_wscript_mission_asset_close(&assets[i]);
 e=row44_mission_probe_open(probe,p,sections[0]);if(e)goto done;
 e=row44_mission_probe_retire(probe,p);if(e)goto done;c->retired=1;c->loaded[0]=0;
 c->loaded[0]=1;e=row44_mission_probe_reload(probe,f,course_a);if(e)goto done;
 fprintf(stderr,"ROW44_MISSION_METHOD_PASS real_decoded_definitions constructor_standby selected_run_later_survivor metadata_loan_reload\n");
done:
 memcpy(c->sections,sections,sizeof sections);
 int cleanup=shared->body_retire(shared->body_payload);
 if(!cleanup){shared->body_retire=NULL;shared->body_payload=NULL;}
 if(!e)e=cleanup;
 if(e)fprintf(stderr,"ROW44_MISSION_METHOD_STOP error=%d cleanup=%d section_a=%u section_b=%u\n",e,cleanup,sections[0],sections[1]);
 return e;
}
static int row44_mission_method_probe(struct shared_fixture *s,int32_t course_a,int32_t course_b)
{
 int e=row44_mission_method_cycle(s,course_a,course_b);
 if(!e)e=row44_mission_method_cycle(s,course_a,course_b);
 if(!e)fprintf(stderr,"ROW44_MISSION_METHOD_REUSE_PASS cycles=2\n");
 return e;
}
