static uint32_t crowd_read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void crowd_write32(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
int ssx3_grid_crowd3d_snapshot_write(struct ssx3_grid_crowd3d *c,struct ssx3_replay_frame *f)
{
 if(!c||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;if(c->snapshot_stage)return EBUSY;if(c->failure)return c->failure;
 for(unsigned i=0;i<5;i++){
  struct crowd_group *g=&c->group[i];unsigned char id[4];crowd_write32(id,g->key);
  int e=ssx3_replay_frame_write(f,id,4);if(e)return e;if(g->key==UINT32_MAX)continue;
  if(g->count>32||!g->anchor_loan||resolve(c,g->anchor)!=g->anchor_loan)return ENODATA;
  unsigned char b[0x10c];crowd_write32(b,(uint32_t)g->count);crowd_write32(b+4,g->anchor);crowd_write32(b+8,g->key);
  for(unsigned j=0;j<32;j++){crowd_write32(b+12+8*j,g->entries[j].handle);crowd_write32(b+16+8*j,g->entries[j].frame);}
  e=ssx3_replay_frame_write(f,b,sizeof b);if(e)return e;
 }return 0;
}
int ssx3_grid_crowd3d_snapshot_prepare(struct ssx3_grid_crowd3d *c,struct ssx3_replay_frame *f)
{
 if(!c||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(c->snapshot_stage)return EBUSY;if(c->failure)return c->failure;
 for(unsigned i=0;i<5;i++)release_group(&c->group[i]);
 c->snapshot_stage=1;
 for(unsigned i=0;i<5;i++){
  unsigned char id[4];int e=ssx3_replay_frame_read(f,id,4);if(e)return c->failure=e;
  uint32_t key=crowd_read32(id);c->snapshot_keys[i]=key;if(key==UINT32_MAX)continue;
  unsigned char *b=c->snapshot_groups[i];e=ssx3_replay_frame_read(f,b,0x10c);if(e)return c->failure=e;
  if(crowd_read32(b)>32||crowd_read32(b+8)!=key)return c->failure=EINVAL;
 }
 c->snapshot_stage=2;return 0;
}
int ssx3_grid_crowd3d_snapshot_finish(struct ssx3_grid_crowd3d *c)
{
 if(!c)return EINVAL;if(c->failure)return c->failure;if(c->snapshot_stage!=2)return EINVAL;
 c->snapshot_stage=3;
 for(unsigned i=0;i<5;i++){
  uint32_t key=c->snapshot_keys[i];if(key==UINT32_MAX)continue;
  const unsigned char *b=c->snapshot_groups[i];uint32_t count=crowd_read32(b),anchor=crowd_read32(b+4);
  struct ssx3_grid_object *o=resolve(c,anchor);if(!o||!o->model||o->model->source_key>>8!=key)return c->failure=ENODATA;
  struct crowd_group *g=&c->group[i];g->key=key;int e=initialize(c,g,o);if(e)return c->failure=e;
  for(unsigned j=0;j<32;j++){
   uint32_t handle=crowd_read32(b+12+8*j),frame=crowd_read32(b+16+8*j);g->entries[j].handle=handle;g->entries[j].frame=frame;
   if(handle==UINT32_MAX)continue;
   o=resolve(c,handle);if(!o||!o->model||o->model->source_key>>8!=key)return c->failure=ENODATA;
   if(g->frame_count&&frame>=g->frame_count)return c->failure=ERANGE;
   if((uint8_t)handle==0x80){if(!ssx3_grid_object_query_retain(o))return c->failure=EBUSY;g->entries[j].loan=o;}
   ++g->count;
  }
  if(g->count!=count)return c->failure=EINVAL;
 }
 memset(c->snapshot_keys,0,sizeof c->snapshot_keys);memset(c->snapshot_groups,0,sizeof c->snapshot_groups);c->snapshot_stage=0;return 0;
}
int ssx3_grid_crowd3d_snapshot_restore(struct ssx3_grid_crowd3d *c,struct ssx3_replay_frame *f)
{int e=ssx3_grid_crowd3d_snapshot_prepare(c,f);return e?e:ssx3_grid_crowd3d_snapshot_finish(c);}

int ssx3_grid_crowd3d_snapshot_abort_continue(struct ssx3_grid_crowd3d *c,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!c)return EINVAL;out->operation_error=c->failure;
 for(unsigned i=0;i<5;i++)release_group(&c->group[i]);c->failure=0;c->snapshot_stage=0;
 memset(c->snapshot_keys,0,sizeof c->snapshot_keys);memset(c->snapshot_groups,0,sizeof c->snapshot_groups);out->completed=1;return 0;
}
int ssx3_grid_crowd3d_snapshot_abort(struct ssx3_grid_crowd3d *c)
{struct ssx3_sound_cancel_outcome out={0};int error=ssx3_grid_crowd3d_snapshot_abort_continue(c,&out);return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;}

int ssx3_grid_crowd3d_snapshot_inventory(const struct ssx3_grid_crowd3d *c,size_t *groups,size_t *objects)
{
 if(!c||!groups||!objects)return EINVAL;if(c->snapshot_stage)return EBUSY;if(c->failure)return c->failure;
 *groups=*objects=0;for(unsigned i=0;i<5;i++)if(c->group[i].key!=UINT32_MAX){++*groups;*objects+=c->group[i].count;}return 0;
}

int ssx3_grid_crowd3d_snapshot_active(const struct ssx3_grid_crowd3d *o)
{return o&&o->snapshot_stage;}
