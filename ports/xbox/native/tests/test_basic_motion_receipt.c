#include "native_grid_basic_owner.h"
#include "native_grid_actor_timing.h"
#include "native_replay_timing.h"
#include <stdlib.h>
#include "native_renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <string.h>

static int world_timing_ranges(struct ssx3_grid_basic_actor *wrap)
{
 struct ssx3_grid_basic_timing basic={0};
 if(ssx3_grid_basic_timing_capture(wrap,&basic))return 0;
 basic.script_due=1;basic.segment_count=16;
 for(unsigned i=0;i<16;i++){basic.segments[i][0]=(float)i;basic.segments[i][1]=(float)i+0.5f;}
 float c4[]={-0.0f,-0.25f},c14[]={-0.25f,0.5f,-1.0f},deform[15]={0},floating[12]={0},spring[12]={0};
 deform[14]=-7.5f;floating[7]=1.5f;spring[0]=2.0f;
 struct ssx3_grid_actor_timing rows[]={
  {.bucket=1,.source_class=1,.source_id=0,.basic=&basic},
  {.bucket=1,.source_class=4,.source_id=1,.controller=2,.pose_dirty=1,.motion_rate=90,.values=c4},
  {.bucket=1,.source_class=14,.source_id=2,.contact_rate=90,.values=c14},
  {.bucket=1,.source_class=5,.source_id=3,.contact_rate=90,.nodes=3,.values=deform},
  {.bucket=1,.source_class=20,.source_id=4,.contact_rate=90,.nodes=3,.values=floating},
  {.bucket=1,.source_class=21,.source_id=5,.contact_rate=90,.nodes=3,.values=spring},
  {.bucket=8,.source_class=6,.source_id=0,.has_object=1,.object=42}
 };
 struct ssx3_replay_timing_step step={.epoch=3,.step=17,.world_step=21,.paused_ns=827,.legacy_tick=UINT32_MAX,.roster=1};
 struct ssx3_grid_timing_image image={.epoch=3,.step=17,.world_step=21,.paused_ns=827,.legacy_tick=UINT32_MAX,.roster=1,
  .next_id=6,.next_class6_id=1,.count=sizeof rows/sizeof *rows,.actors=rows},decoded={0};
 void *bytes=NULL,*round=NULL;size_t size=0,n=0;int ok=0;
 rows[3].contact_rate=0;
 if(ssx3_grid_timing_encode(&image,&step,&bytes,&size)!=EILSEQ||bytes)goto done;
 rows[3].contact_rate=90;rows[5].nodes=2;
 if(ssx3_grid_timing_encode(&image,&step,&bytes,&size)!=EILSEQ||bytes)goto done;
 rows[5].nodes=3;rows[2].source_id=1;
 if(ssx3_grid_timing_encode(&image,&step,&bytes,&size)!=EEXIST||bytes)goto done;
 rows[2].source_id=2;basic.receipt_count=18;
 if(ssx3_grid_timing_encode(&image,&step,&bytes,&size)!=EILSEQ||bytes)goto done;
 basic.receipt_count=2;
 if(ssx3_grid_timing_encode(&image,&step,&bytes,&size))goto done;
 ++step.world_step;
 if(ssx3_grid_timing_decode(bytes,size,&step,&decoded)!=ESTALE||decoded.actors)goto done;
 --step.world_step;
 if(ssx3_grid_timing_decode(bytes,size-1,&step,&decoded)!=EILSEQ||decoded.actors)goto done;
 if(ssx3_grid_timing_decode(bytes,size,&step,&decoded)||decoded.count!=image.count||
    decoded.actors[3].values[14]!=-7.5f||decoded.actors[4].values[7]!=1.5f||decoded.actors[5].values[0]!=2.0f)goto done;
 if(ssx3_grid_timing_encode(&decoded,&step,&round,&n)||n!=size||memcmp(round,bytes,n))goto done;
 struct ssx3_grid_basic_actor restored={0};
 restored.physics_receipt_borrowed=1;
 if(ssx3_grid_basic_timing_restore(&restored,decoded.actors[0].basic)!=EBUSY||restored.physics_started)goto done;
 restored.physics_receipt_borrowed=0;
 if(ssx3_grid_basic_timing_restore(&restored,decoded.actors[0].basic)||!restored.physics_script_due||
    !restored.physics_step_seen||restored.physics_segment_count!=16||restored.physics_segments[15][1]!=15.5f||
    !ssx3_grid_basic_crossed(&restored,0.2f)||!ssx3_grid_basic_crossed(&restored,1.0f)||
    ssx3_grid_basic_crossed(&restored,0.5f))goto done;
 ok=1;
done:
 free(bytes);free(round);ssx3_grid_timing_close(&decoded);return ok;
}

int ssx3_test_basic_motion_receipt(void)
{
 if(!ssx3_native_numeric_thread_init())return 0;
 struct ssx3_grid_basic_actor a={0};a.physics_segments_active=1;a.physics_receipt_count=2;
 a.physics_receipt[0][0]=1.0f;a.physics_receipt[0][1]=2.0f;
 a.physics_receipt[1][0]=2.0f;a.physics_receipt[1][1]=4.0f;
 if(!ssx3_grid_basic_crossed(&a,1.5f)||!ssx3_grid_basic_crossed(&a,2.5f)||ssx3_grid_basic_crossed(&a,4.0f))return 0;
 float first=0,last=0;int present=0;
 if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||!present||first!=1.0f||last!=4.0f)return 0;
 a.physics_receipt[0][0]=4.0f;a.physics_receipt[0][1]=2.0f;
 a.physics_receipt[1][0]=2.0f;a.physics_receipt[1][1]=1.0f;
 if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||!present||first!=4.0f||last!=1.0f||!ssx3_grid_basic_crossed(&a,1.5f)||ssx3_grid_basic_crossed(&a,4.0f))return 0;
 struct ssx3_grid_basic_actor saved=a;
 a.physics_receipt[1][0]=0.5f;a.physics_receipt[1][1]=0.1f;if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)!=ENOTSUP)return 0;
 a=saved;a.physics_receipt[1][1]=3.0f;if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||!present||first!=2.0f||last!=4.0f)return 0;
 a=saved;a.physics_receipt_count=18;if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)!=ERANGE)return 0;
 a=saved;a.physics_receipt_count=0;if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||present)return 0;
 a.physics_receipt_count=1;a.physics_receipt[0][0]=3.0f;a.physics_receipt[0][1]=3.0f;
 if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||!present||first!=3.0f||last!=3.0f||ssx3_grid_basic_crossed(&a,3.0f))return 0;
 a.physics_receipt_count=1;a.physics_receipt[0][0]=0.9f;a.physics_receipt[0][1]=1.1f;
 if(!ssx3_grid_basic_crossed(&a,1.05f)||ssx3_grid_basic_crossed(&a,1.1f))return 0;
 a.physics_receipt[0][0]=1.0f;a.physics_receipt[0][1]=1.2f;
 if(!ssx3_grid_basic_crossed(&a,1.1f)||ssx3_grid_basic_crossed(&a,1.2f))return 0;
 a.physics_receipt_count=2;a.physics_receipt[0][0]=0.8f;a.physics_receipt[0][1]=1.1f;
 a.physics_receipt[1][0]=0.1f;a.physics_receipt[1][1]=0.3f;
 if(!ssx3_grid_basic_crossed(&a,0.2f)||!ssx3_grid_basic_crossed(&a,1.0f)||ssx3_grid_basic_crossed(&a,0.5f)||ssx3_grid_basic_receipt_native(&a,&first,&last,&present)!=ENOTSUP)return 0;
 a.physics_started=a.physics_endpoint_armed=a.physics_step_seen=1;
 struct ssx3_grid_basic_actor wrap=a;
 if(!world_timing_ranges(&wrap))return 0;
 if(ssx3_grid_basic_handback(&a,0)||memcmp(&a,&wrap,sizeof a))return 0;
 if(ssx3_grid_basic_handback(&a,1)||a.physics_started||a.physics_endpoint_armed||a.physics_step_seen||
    !a.physics_segments_active||a.physics_receipt_count!=2||!ssx3_grid_basic_crossed(&a,0.2f)||
    !ssx3_grid_basic_crossed(&a,1.0f)||ssx3_grid_basic_crossed(&a,0.5f))return 0;
 if(ssx3_grid_basic_handback(&a,1)||!ssx3_grid_basic_crossed(&a,1.0f))return 0;
 a.physics_receipt_borrowed=1;if(ssx3_grid_basic_handback(&a,1)!=EBUSY)return 0;
 a=wrap;a.physics_segment_count=1;if(ssx3_grid_basic_handback(&a,1)!=EBUSY)return 0;
 a=wrap;a.physics_receipt[1][1]=INFINITY;if(ssx3_grid_basic_handback(&a,1)!=ENOTSUP||!a.physics_started)return 0;
 a=wrap;
 a.physics_receipt[1][0]=1.0f;a.physics_receipt[1][1]=0.7f;
 if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||!present||first!=1.1f||last!=0.7f||!ssx3_grid_basic_crossed(&a,0.75f))return 0;
 struct ssx3_grid_basic_actor reflection=a;
 if(ssx3_grid_basic_handback(&reflection,1)||reflection.physics_segments_active||reflection.physics_receipt_count||
    reflection.base.previous_30!=1.1f||reflection.base.previous_34!=0.7f)return 0;
 a.physics_receipt[1][0]=a.physics_receipt[1][1]=1.0f;if(ssx3_grid_basic_receipt_native(&a,&first,&last,&present)!=ENOTSUP)return 0;
 if(ssx3_grid_basic_handback(&a,1)||!a.physics_segments_active||a.physics_receipt_count!=2||!ssx3_grid_basic_crossed(&a,0.9f))return 0;
 a.physics_receipt_count=1;
 {uint32_t sentinel=UINT32_C(0x501502f9);memcpy(&a.physics_receipt[0][0],&sentinel,4);a.physics_receipt[0][1]=a.physics_receipt[0][0]+4096.0f;
  if(ssx3_grid_basic_crossed(&a,a.physics_receipt[0][0])||ssx3_grid_basic_receipt_native(&a,&first,&last,&present)||present)return 0;}
 return 1;
}
