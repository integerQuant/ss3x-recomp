static uint32_t effect_read32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void effect_write32(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static void effect_retire_slots(struct ssx3_grid_effect_groups *g)
{
 for(unsigned i=0;i<4;i++)if(g->slots[i]){
  struct ssx3_grid_effect_group *v=g->slots[i];
  for(int32_t j=0;j<v->count;j++)if(v->entries[j].dynamic_loan)ssx3_grid_object_query_release(v->entries[j].dynamic_loan);
  free(v->entries);free(v);g->slots[i]=NULL;
 }
 g->failure=0;g->snapshot_stage=0;
}
int ssx3_grid_effect_groups_snapshot_abort_continue(struct ssx3_grid_effect_groups *g,struct ssx3_sound_cancel_outcome *out)
{if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->constructed)return EINVAL;out->operation_error=g->failure;effect_retire_slots(g);out->completed=1;return 0;}
int ssx3_grid_effect_groups_snapshot_abort(struct ssx3_grid_effect_groups *g)
{struct ssx3_sound_cancel_outcome out={0};int error=ssx3_grid_effect_groups_snapshot_abort_continue(g,&out);return out.completed?(out.operation_error?out.operation_error:out.cleanup_error):error;}
int ssx3_grid_effect_groups_snapshot_write(struct ssx3_grid_effect_groups *g,struct ssx3_replay_frame *f)
{
 if(!g||!g->constructed||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;if(g->snapshot_stage)return EBUSY;if(g->failure)return g->failure;
 for(unsigned i=0;i<4;i++){
  struct ssx3_grid_effect_group *v=g->slots[i];unsigned char b[12]={0};effect_write32(b,v!=NULL);
  int e=ssx3_replay_frame_write(f,b,4);if(e)return e;if(!v)continue;
  if(v->capacity<0||v->count<0||v->count>v->capacity||(v->count&&!v->entries))return EINVAL;
  effect_write32(b,(uint32_t)v->capacity);e=ssx3_replay_frame_write(f,b,4);if(e)return e;
  effect_write32(b,(uint32_t)v->count);e=ssx3_replay_frame_write(f,b,4);if(e)return e;
  e=ssx3_replay_frame_write(f,&v->descriptor,0xd8);if(e)return e;
  memcpy(b,&v->emitter.remaining,4);memcpy(b+4,&v->emitter.curve.elapsed,4);b[8]=v->emitter.enabled;b[9]=b[10]=b[11]=0;
  e=ssx3_replay_frame_write(f,b,12);if(e)return e;
  e=ssx3_replay_frame_write(f,v->initial_target,16);if(e)return e;
  e=ssx3_replay_frame_write(f,&v->initial_bounds,32);if(e)return e;
  for(int32_t j=0;j<v->count;j++){effect_write32(b,v->entries[j].handle);e=ssx3_replay_frame_write(f,b,4);if(e)return e;}
 }return 0;
}
int ssx3_grid_effect_groups_snapshot_prepare(struct ssx3_grid_effect_groups *g,struct ssx3_replay_frame *f)
{
 if(!g||!g->constructed||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(g->snapshot_stage)return EBUSY;
 effect_retire_slots(g);g->snapshot_stage=1;
 for(unsigned i=0;i<4;i++){
  unsigned char b[12];int e=ssx3_replay_frame_read(f,b,4);if(e)return g->failure=e;if(!effect_read32(b))continue;
  e=ssx3_replay_frame_read(f,b,4);if(e)return g->failure=e;uint32_t capacity=effect_read32(b);
  e=ssx3_replay_frame_read(f,b,4);if(e)return g->failure=e;uint32_t count=effect_read32(b);
  if(capacity>INT32_MAX||count>capacity)return g->failure=EINVAL;
  struct ssx3_grid_effect_descriptor d;e=ssx3_replay_frame_read(f,&d,0xd8);if(e)return g->failure=e;
  e=open_slot(g,i,&d,(int32_t)capacity);if(e)return g->failure=e;
  struct ssx3_grid_effect_group *v=g->slots[i];
  e=ssx3_replay_frame_read(f,b,12);if(e)return g->failure=e;
  memcpy(&v->emitter.remaining,b,4);memcpy(&v->emitter.curve.elapsed,b+4,4);v->emitter.enabled=b[8];
  ssx3_particle_curve_calculate_bounds(&v->emitter.curve,&v->emitter.bounds);
  e=ssx3_replay_frame_read(f,v->initial_target,16);if(e)return g->failure=e;
  e=ssx3_replay_frame_read(f,&v->initial_bounds,32);if(e)return g->failure=e;
  for(uint32_t j=0;j<count;j++){
   e=ssx3_replay_frame_read(f,b,4);if(e)return g->failure=e;uint32_t handle=effect_read32(b);
   v->entries[v->count++].handle=handle;
  }
 }g->snapshot_stage=2;return 0;
}
int ssx3_grid_effect_groups_snapshot_finish(struct ssx3_grid_effect_groups *g)
{
 if(!g||!g->constructed)return EINVAL;if(g->failure)return g->failure;if(g->snapshot_stage!=2)return EINVAL;
 g->snapshot_stage=3;
 for(unsigned i=0;i<4;i++){
  struct ssx3_grid_effect_group *v=g->slots[i];if(!v)continue;
  for(int32_t j=0;j<v->count;j++)if((uint8_t)v->entries[j].handle==0x80){
   if(!g->objects||!*g->objects||!(*g->objects)->slots)return g->failure=ENODATA;
   struct ssx3_grid_object *o=ssx3_grid_dynamic_object_find(*g->objects,v->entries[j].handle);if(!o)return g->failure=ENODATA;
   if(!ssx3_grid_object_query_retain(o))return g->failure=EBUSY;
   v->entries[j].dynamic_loan=o;
  }
 }
 g->snapshot_stage=0;return 0;
}
int ssx3_grid_effect_groups_snapshot_restore(struct ssx3_grid_effect_groups *g,struct ssx3_replay_frame *f)
{int e=ssx3_grid_effect_groups_snapshot_prepare(g,f);return e?e:ssx3_grid_effect_groups_snapshot_finish(g);}

int ssx3_grid_effect_groups_snapshot_inventory(const struct ssx3_grid_effect_groups *g,size_t *groups,size_t *objects)
{
 if(!g||!g->constructed||!groups||!objects)return EINVAL;if(g->snapshot_stage)return EBUSY;if(g->failure)return g->failure;
 *groups=*objects=0;for(unsigned i=0;i<4;i++)if(g->slots[i]){++*groups;*objects+=(size_t)g->slots[i]->count;}return 0;
}

int ssx3_grid_effect_groups_snapshot_active(const struct ssx3_grid_effect_groups *o)
{return o&&o->snapshot_stage;}
