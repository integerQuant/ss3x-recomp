static int sky_alias_shape(const struct ssx3_course_requests *r)
{
 if(r->active_pass&&r->scan!=UINT8_MAX&&r->scan>=44&&r->scan<=48&&
    r->requested_sky!=(int32_t)r->scan&&r->state[r->scan]==1&&r->tail!=r->scan)return 1;
 if(r->active_pass&&r->previous!=UINT8_MAX&&r->previous>=44&&r->previous<=48&&
    (int32_t)r->previous!=r->requested_sky&&r->queued[r->previous]&&
    (r->state[r->previous]==1||r->state[r->previous]==2||
     r->state[r->previous]==3||r->state[r->previous]==6))return 2;
 return 0;
}

static void sky_alias_report(const struct ssx3_course_requests *r,int error)
{
 fprintf(stderr,"SKY_ALIAS_STOP error=%d shape=%d head=%u tail=%u count=%u scan=%u prev=%u requested=%d pending=%u allowed=%u pass=%u select=%u completion=%u release=%u producer=%u transition=%u\n",
  error,sky_alias_shape(r),r->head,r->tail,r->count,r->scan,r->previous,r->requested_sky,
  r->sky_pending,r->sky_allowed,r->active_pass,r->select_phase,r->completion_stage,
  r->release_pending,r->producer_pending,r->transition_state);
 for(uint8_t n=r->head;n!=UINT8_MAX;n=r->next[n])
  fprintf(stderr,"SKY_ALIAS_NODE descriptor=%u state=%u next=%u category=%d\n",
   n,r->state[n],r->next[n],r->course->section_by_name[n]);
}

static int sky_alias_probe(struct shared_fixture *shared,unsigned kind,unsigned first,unsigned second)
{
 struct player_speech_fixture *f=shared->f;struct ssx3_command_banks *banks=shared->banks;
 static const uint8_t sky_for_course[23]={44,45,46,47,48,44,47,48,44,46,48,45,46,48,44,47,48,44,45,46,47,48,49};
 if(!f||!f->game.world||f->game.course||kind<1||kind>2||first>=22||second>=22||first==second)return EINVAL;
 int e=shared_fixture_course_open(shared);
 if(e)return e;
 struct ssx3_course_requests *r=&f->game.course->requests;
 uint8_t sky=sky_for_course[first],other=sky_for_course[second];
 double deadline=active_draw_time()+60.0;
 if(r->course->section_by_name[sky]<0||r->course->section_by_name[other]<0||
    (kind==1&&sky!=other)||(kind==2&&sky==other))e=ENODATA;
 if(!e)e=shared_fixture_select(f,banks,first,0,deadline);
 while(!e&&!(r->queued[sky]&&r->state[sky]==1&&!r->active_pass&&!r->budget_pending&&!r->completion_stage&&!r->release_pending))
  e=shared_fixture_pump_requests(f,banks,deadline);
 if(!e&&kind==2)e=shared_fixture_wait_physical(f,banks,r,deadline);
 if(!e)e=shared_fixture_select(f,banks,second,0,deadline);
 if(!e&&kind==2&&(!r->queued[other]||r->state[other]!=3))e=ENODATA;
 if(!e&&kind==2)e=shared_fixture_select(f,banks,first,1,deadline);
 if(!e&&kind==2)e=ssx3_course_requests_allow_sky(r);
 if(!e&&kind==1&&(!r->queued[sky]||r->tail==sky||r->requested_sky==(int32_t)sky))e=ENODATA;
 while(!e&&!(kind==1?r->sky_self_aliases:r->sky_previous_aliases))
  e=shared_fixture_pump_requests(f,banks,deadline);
 unsigned target=kind==1?second:first;
 if(!e)e=shared_fixture_wait_ready(f,banks,target,deadline);
 if(!e)e=shared_fixture_select(f,banks,target,1,deadline);
 if(!e)e=ssx3_course_requests_allow_sky(r);
 if(!e)e=shared_fixture_wait_ready(f,banks,target,deadline);
 while(!e&&r->count)e=shared_fixture_pump_requests(f,banks,deadline);
 if(!e&&(r->producer_pending||r->completion_stage||r->release_pending))e=EIO;
 int32_t category=r->course->section_by_name[target];
 if(!e&&(category<0||r->state[target]!=2||
    f->world.parent.grid.sections.sections[category].state!=6))e=EIO;
 if(!e)e=shared_fixture_select(f,banks,22,0,deadline);
 while(!e&&r->count)e=shared_fixture_pump_requests(f,banks,deadline);
 if(!e&&(r->state[target]!=0||f->world.parent.grid.sections.sections[category].state!=0))e=EIO;
 if(e)sky_alias_report(r,e);
 if(!e)fprintf(stderr,"SKY_ALIAS_PASS kind=%u self=%u previous=%u real_ready_load_activation_release_and_queue_drain\n",kind,r->sky_self_aliases,r->sky_previous_aliases);
 if(!e)e=shared_fixture_course_close(shared);
 if(!e)e=shared_fixture_course_open(shared);
 if(!e)e=shared_fixture_course_close(shared);
 return e;
}

static int row44_sky_fixture(struct shared_fixture *s,unsigned kind)
{
 if(kind==1)return sky_alias_probe(s,1,0,5);
 if(kind==2)return sky_alias_probe(s,2,1,0);
 return EINVAL;
}
