/* The producer is the live native35-created singleton, and its own 1D77D0
 * writer supplies the bytes consumed by 1D7A10. */
static int player_hidden_path_restore_probe(struct player_speech_fixture *f)
{
 struct ssx3_grid_world *w=&f->world.parent.grid.world;
 struct ssx3_grid_hidden_paths **slot=&f->game.process->hidden_paths,*old=*slot;
 struct ssx3_grid_actor_process *actors=&f->game.actor_registry->actors;
 struct ssx3_grid_actor_counters *c=&f->game.process->actor_counters;
 if(!old||old->actor.process!=actors)return ENODATA;
 /* Produce a real hole before an occupied slot through native35, rather
  * than editing a serialized handle array to manufacture this case. */
 uint32_t first_handle=UINT32_MAX;struct ssx3_grid_path *first_path=NULL;
 for(unsigned i=0;i<128;i++)if(old->entries[i].path){first_handle=old->entries[i].handle;first_path=old->entries[i].path;break;}
 struct ssx3_world_resource_collection *collection=w->categories[8];uint32_t second_handle=UINT32_MAX;
 if(!first_path||!collection||!collection->slots[8])return ENODATA;
 for(size_t i=0;i<collection->count[8];i++){
  struct ssx3_grid_path *candidate=collection->slots[8][i].object;
  if(candidate&&candidate!=first_path&&candidate->ready&&candidate->count&&candidate->nodes&&candidate->nodes->registered&&!candidate->hidden_borrowers){second_handle=((uint32_t)i<<8)|8u;break;}
 }
 if(second_handle==UINT32_MAX)return ENODATA;
 int setup=category_probe_native35(&f->world_scripts,second_handle,0);if(setup)return setup;
 setup=category_probe_native35(&f->world_scripts,first_handle,1);if(setup)return setup;
 size_t index=128;for(size_t i=0;i<128;i++)if(old->entries[i].path){index=i;break;}
 if(index==128||index==0||old->entries[0].path)return ENODATA;
 struct ssx3_grid_path *path=old->entries[index].path;uint32_t handle=old->entries[index].handle;
 uint32_t id=old->actor.source_id,next=c->next_id,count=c->class_count[18];
 unsigned char bytes[520],again[520];size_t written=0,consumed=0,rewritten=0;
 int e=ssx3_grid_hidden_paths_write_stream(old,bytes,sizeof bytes,&written);
 if(e||written!=sizeof bytes)return e?e:EIO;
 e=ssx3_grid_hidden_paths_close(old);if(e)return e;
 if(*slot||!path->nodes->registered||!category_probe_contains(w->spatial_owner,&path->nodes->spatial)||
    path->hidden_borrowers||c->class_count[18]+1!=count||c->next_id!=next)return EIO;
 e=ssx3_grid_hidden_paths_restore_stream(slot,actors,w,1,bytes,written,&consumed);if(e)return e;
 if(consumed!=written||!*slot||(*slot)->actor.source_id!=id||(*slot)->entries[index].path!=path||
    (*slot)->entries[index].handle!=handle||path->nodes->registered||
    category_probe_contains(w->spatial_owner,&path->nodes->spatial)||path->hidden_borrowers!=1||
    c->class_count[18]!=count||c->next_id!=next)return EIO;
 e=ssx3_grid_hidden_paths_write_stream(*slot,again,sizeof again,&rewritten);
 if(e||rewritten!=written||memcmp(bytes,again,written))return e?e:EIO;
 fprintf(stderr,"PLAYER_HIDDEN_PATH_RESTORE_PASS native35_writer_restore_real_path_actor_counter_registry\n");
 return 0;
}
