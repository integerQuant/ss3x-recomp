#include "native_grid_basic_owner.h"
#include "native_renderer_numeric.h"
#include <errno.h>
#include <math.h>
#include <string.h>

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
