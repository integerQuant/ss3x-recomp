#include "grid/actors/draw_history.h"
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_grid_draw_history {
 struct ssx3_grid_draw_time time;
 uint64_t steps[3];
 size_t parts;
 unsigned available,latest;
 float matrices[][16];
};

void ssx3_grid_draw_release(struct ssx3_grid_draw_history **slot)
{
 if(slot){free(*slot);*slot=NULL;}
}

static double dot(const float *a,const float *b)
{
 return (double)a[0]*b[0]+(double)a[1]*b[1]+(double)a[2]*b[2];
}

static void sample_transform(float out[16],const float a[16],const float b[16],float alpha)
{
 memcpy(out,a,16*sizeof(float));
 if(!alpha||!memcmp(a,b,16*sizeof(float)))return;
 for(unsigned j=12;j<15;j++)out[j]=(float)(a[j]+((double)b[j]-a[j])*alpha);
 if(!memcmp(a,b,12*sizeof(float)))return;
 float axes[3][4];
 for(unsigned i=0;i<3;i++){
  const float *x=a+4*i,*y=b+4*i;
  double xx=dot(x,x),yy=dot(y,y);
  if(!(xx>0&&yy>0))return;
  for(unsigned k=0;k<i;k++){
   if(fabs(dot(x,a+4*k))>0.001*sqrt(xx*dot(a+4*k,a+4*k))||
      fabs(dot(y,b+4*k))>0.001*sqrt(yy*dot(b+4*k,b+4*k)))return;
  }
  for(unsigned j=0;j<3;j++)axes[i][j]=(float)(x[j]+((double)y[j]-x[j])*alpha);
  for(unsigned k=0;k<i;k++){
   double along=dot(axes[i],axes[k])/dot(axes[k],axes[k]);
   for(unsigned j=0;j<3;j++)axes[i][j]-=(float)(along*axes[k][j]);
  }
  double length=dot(axes[i],axes[i]);
  if(!(length>1e-12*xx))return;
  double scale=((1.0-alpha)*sqrt(xx)+alpha*sqrt(yy))/sqrt(length);
  for(unsigned j=0;j<3;j++)axes[i][j]=(float)(axes[i][j]*scale);
  axes[i][3]=x[3];
 }
 memcpy(out,axes,sizeof axes);
}

int ssx3_grid_draw_sample(struct ssx3_grid_draw_history **slot,const struct ssx3_grid_draw_time *time,
 const float (*live)[16],size_t count,const float (**out)[16])
{
 if(!slot||!live||!count||!out)return EINVAL;
 *out=live;
 if(!time){
  ssx3_grid_draw_release(slot);
  return 0;
 }
 unsigned max_delay=time->rate==90?2:1;
 if((time->rate!=60&&time->rate!=90)||!time->delay||time->delay>max_delay||time->delay>time->step||
    !isfinite(time->alpha)||time->alpha<0||time->alpha>1)return EINVAL;
 struct ssx3_grid_draw_history *h=*slot;
 if(!h||h->parts!=count){
  if(count>(SIZE_MAX-sizeof *h)/(4*sizeof *live))return EOVERFLOW;
  h=calloc(1,sizeof *h+4*count*sizeof *live);if(!h)return ENOMEM;
  ssx3_grid_draw_release(slot);*slot=h;h->parts=count;
 }
 if(h->time.owner!=time->owner||h->time.epoch!=time->epoch||h->time.rate!=time->rate||
    time->step<h->time.step||time->step-h->time.step>max_delay)h->available=0;
 if(!h->available||time->step!=h->time.step){
  h->latest=(h->latest+1)%3;
  h->steps[h->latest]=time->step;
  memcpy(h->matrices+h->latest*count,live,count*sizeof *live);
  if(h->available<3)++h->available;
 }
 h->time=*time;
 uint64_t target=time->step-time->delay;
 unsigned i=(h->latest+4-h->available)%3;
 while(i!=h->latest&&h->steps[(i+1)%3]<=target)i=(i+1)%3;
 const float (*a)[16]=(const float (*)[16])(h->matrices+i*count);
 if(h->steps[i]>target||i==h->latest){*out=a;return 0;}
 unsigned next=(i+1)%3;
 const float (*b)[16]=(const float (*)[16])(h->matrices+next*count);
 float alpha=((float)(target-h->steps[i])+time->alpha)/(float)(h->steps[next]-h->steps[i]);
 if(alpha==0||alpha==1){*out=alpha==0?a:b;return 0;}
 float (*result)[16]=h->matrices+3*count;
 for(size_t j=0;j<count;j++)sample_transform(result[j],a[j],b[j],alpha);
 *out=(const float (*)[16])result;return 0;
}
