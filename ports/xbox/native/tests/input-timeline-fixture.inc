#include "native_input_timeline.h"
#define IT_CHECK(x) do {if(!(x)){fprintf(stderr,"INPUT_TIMELINE_FAILURE line=%d: %s\n",__LINE__,#x);exit(1);}} while(0)
static void check_input_timeline(void)
{
 struct ssx3_native_input_timeline *t=NULL;struct ssx3_native_input_reader a={0},b={0};
 struct ssx3_native_input_observation in={.begin_ns=10,.end_ns=20},out={0};
 IT_CHECK(!ssx3_native_input_timeline_open(&t));
 struct ssx3_native_input_reader capacity[8]={0},extra={0};
 for(unsigned i=0;i<8;i++)IT_CHECK(!ssx3_native_input_timeline_register(t,&capacity[i]));
 IT_CHECK(ssx3_native_input_timeline_register(t,&extra)==ENOSPC);
 for(unsigned i=0;i<8;i++)IT_CHECK(!ssx3_native_input_timeline_cancel(t,capacity[i]));
 IT_CHECK(!ssx3_native_input_timeline_publish(t,&in));
 IT_CHECK(!ssx3_native_input_timeline_register(t,&a));
 IT_CHECK(ssx3_native_input_timeline_claim(t,a,UINT64_MAX,&out)==EAGAIN);
 in.state[0].digital[0]=1;in.result[0].sample_count=24;
 IT_CHECK(!ssx3_native_input_timeline_publish(t,&in));
 IT_CHECK(!ssx3_native_input_timeline_register(t,&b));
 IT_CHECK(ssx3_native_input_timeline_claim(t,a,19,&out)==EAGAIN);
 IT_CHECK(!ssx3_native_input_timeline_claim(t,a,20,&out));
 IT_CHECK(out.sequence==1&&out.begin_ns==10&&out.end_ns==20&&out.result[0].sample_count==24&&out.state[0].digital[0]==1);
 IT_CHECK(ssx3_native_input_timeline_claim(t,a,20,&out)==EBUSY);
 IT_CHECK(ssx3_native_input_timeline_ack(t,a,0)==EINVAL);
 IT_CHECK(ssx3_native_input_timeline_close(&t)==EBUSY&&t);
 IT_CHECK(!ssx3_native_input_timeline_ack(t,a,1));
 struct ssx3_native_input_observation invalid=in;invalid.end_ns=9;
 IT_CHECK(ssx3_native_input_timeline_publish(t,&invalid)==EINVAL);
 invalid.begin_ns=1;invalid.end_ns=19;IT_CHECK(ssx3_native_input_timeline_publish(t,&invalid)==ERANGE);
 in.result[0].sample_count=0;in.state[0].digital[0]=0;
 for(unsigned i=0;i<128;i++)IT_CHECK(!ssx3_native_input_timeline_publish(t,&in));
 IT_CHECK(ssx3_native_input_timeline_publish(t,&in)==ENOBUFS);
 IT_CHECK(!ssx3_native_input_timeline_claim(t,a,20,&out)&&out.sequence==2&&out.result[0].sample_count==0);
 IT_CHECK(!ssx3_native_input_timeline_ack(t,a,2));
 IT_CHECK(ssx3_native_input_timeline_publish(t,&in)==ENOBUFS);
 IT_CHECK(!ssx3_native_input_timeline_cancel(t,b));
 IT_CHECK(!ssx3_native_input_timeline_publish(t,&in));
 IT_CHECK(!ssx3_native_input_timeline_cancel(t,a));
 IT_CHECK(ssx3_native_input_timeline_claim(t,a,UINT64_MAX,&out)==EINVAL);
 IT_CHECK(!ssx3_native_input_timeline_close(&t)&&!t);
 IT_CHECK(!ssx3_native_input_timeline_open(&t));
 IT_CHECK(ssx3_native_input_timeline_claim(t,a,UINT64_MAX,&out)==EINVAL);
 IT_CHECK(!ssx3_native_input_timeline_close(&t)&&!t);
 fprintf(stderr,"NATIVE_INPUT_TIMELINE_PASS pure_component_receipts\n");
}
#undef IT_CHECK
