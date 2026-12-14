#include "gameplay/views/curve.h"
#include "services/numeric/renderer_numeric.h"
/* 203DF0 stores every intermediate to F32 in this order. */
float ssx3_game_view_curve_segment_evaluate(const struct ssx3_game_view_curve_segment *s,float position)
{
 float t=ssx3_native_original_sub_f32(position,s->start);
 float square=ssx3_native_original_mul_f32(t,t);
 float linear=ssx3_native_original_mul_f32(t,s->linear);
 float cubic=ssx3_native_original_mul_f32(t,s->cubic);
 float quadratic=ssx3_native_original_mul_f32(square,s->quadratic);
 linear=ssx3_native_original_add_f32(linear,s->constant);
 cubic=ssx3_native_original_mul_f32(cubic,square);
 linear=ssx3_native_original_add_f32(linear,quadratic);
 return ssx3_native_original_add_f32(linear,cubic);
}
#include <errno.h>
#include <stdlib.h>
#include <string.h>
static float save(double v){return ssx3_native_pc24_store_extended(v);}
static double slope(float a,float b,float h)
{
 double q=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(3.0f),h);
 return ssx3_native_pc24_mul_registers(q,ssx3_native_pc24_sub_extended(b,a));
}
/* The preceding slope is loaded in the reverse register order in 203E90. */
static double previous_slope(float a,float b,float h)
{
 double dy=ssx3_native_pc24_sub_extended(b,a);
 double q=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(3.0f),h);
 return ssx3_native_pc24_mul_registers(dy,q);
}
static int coefficients(struct ssx3_game_view_curve *c)
{
 size_t n=c->points-1;float h[255],alpha[256],mu[256],z[256],quadratic[256];
 for(size_t i=0;i<n;i++)h[i]=ssx3_native_original_sub_f32(c->knots[i+1].x,c->knots[i].x);
 if(c->clamped){
  double first=ssx3_native_pc24_sub_extended(c->knots[1].y,c->knots[0].y);
  first=ssx3_native_pc24_mul_extended(first,3.0f);
  first=ssx3_native_pc24_divide_memory(first,h[0]);
  double boundary=ssx3_native_pc24_mul_pair_extended(c->first_slope,3.0f);
  alpha[0]=save(ssx3_native_pc24_sub_registers(first,boundary));
  double last=ssx3_native_pc24_sub_extended(c->knots[n].y,c->knots[n-1].y);
  last=ssx3_native_pc24_mul_extended(last,3.0f);
  last=ssx3_native_pc24_divide_memory(last,h[n-1]);
  boundary=ssx3_native_pc24_mul_pair_extended(c->last_slope,3.0f);
  alpha[n]=save(ssx3_native_pc24_sub_registers(boundary,last));
 }
 size_t i=1;
 /* The original four-at-a-time loop spills slopes reused by the next lane.
  * Its scalar tail retains both slope operations until the final store. */
 for(;i+3<n;i+=4){
  float current=save(slope(c->knots[i].y,c->knots[i+1].y,h[i]));
  double previous=previous_slope(c->knots[i-1].y,c->knots[i].y,h[i-1]);
  alpha[i]=save(ssx3_native_pc24_subtract_reverse_memory(previous,current));
  for(size_t j=1;j<4;j++){
   float next=save(slope(c->knots[i+j].y,c->knots[i+j+1].y,h[i+j]));
   alpha[i+j]=ssx3_native_original_sub_f32(next,current);current=next;
  }
 }
 for(;i<n;i++)alpha[i]=save(ssx3_native_pc24_sub_registers(
  slope(c->knots[i].y,c->knots[i+1].y,h[i]),previous_slope(c->knots[i-1].y,c->knots[i].y,h[i-1])));
 if(c->clamped){
  float first=ssx3_native_original_add_f32(h[0],h[0]);
  mu[0]=0.5f;z[0]=ssx3_native_original_div_f32(alpha[0],first);
 }else {mu[0]=0.0f;z[0]=0.0f;}
 for(i=1;i<n;i++){
  double width=ssx3_native_pc24_sub_extended(c->knots[i+1].x,c->knots[i-1].x);
  width=ssx3_native_pc24_add_registers(width,width);
  double prior=ssx3_native_pc24_mul_pair_extended(mu[i-1],h[i-1]);
  float denominator=save(ssx3_native_pc24_sub_registers(width,prior));
  mu[i]=ssx3_native_original_div_f32(h[i],denominator);
  double weighted=ssx3_native_pc24_mul_pair_extended(z[i-1],h[i-1]);
  double numerator=ssx3_native_pc24_subtract_reverse_memory(weighted,alpha[i]);
  z[i]=save(ssx3_native_pc24_divide_memory(numerator,denominator));
 }
 if(c->clamped){
  float denominator=save(ssx3_native_pc24_mul_extended(ssx3_native_pc24_sub_extended(2.0f,mu[n-1]),h[n-1]));
  double weighted=ssx3_native_pc24_mul_pair_extended(z[n-1],h[n-1]);
  double numerator=ssx3_native_pc24_subtract_reverse_memory(weighted,alpha[n]);
  z[n]=save(ssx3_native_pc24_divide_memory(numerator,denominator));quadratic[n]=z[n];
 }else quadratic[n]=0.0f;
 for(i=n;i-->0;){
  double product=ssx3_native_pc24_mul_pair_extended(mu[i],quadratic[i+1]);
  quadratic[i]=save(ssx3_native_pc24_subtract_reverse_memory(product,z[i]));
  double difference=ssx3_native_pc24_sub_extended(c->knots[i+1].y,c->knots[i].y);
  double secant=ssx3_native_pc24_divide_memory(difference,h[i]);
  double twice=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(quadratic[i]),ssx3_native_pc24_load_extended(quadratic[i]));
  twice=ssx3_native_pc24_add_memory_extended(twice,quadratic[i+1]);
  twice=ssx3_native_pc24_mul_extended(twice,h[i]);
  twice=ssx3_native_pc24_divide_memory(twice,3.0f);
  float linear=save(ssx3_native_pc24_sub_registers(secant,twice));
  double numerator=ssx3_native_pc24_sub_extended(quadratic[i+1],quadratic[i]);
  double denominator=ssx3_native_pc24_mul_pair_extended(h[i],3.0f);
  float cubic=save(ssx3_native_pc24_divide_registers(numerator,denominator));
  c->knots[i].segment=(struct ssx3_game_view_curve_segment){cubic,quadratic[i],linear,c->knots[i].y,c->knots[i].x};
 }
 c->endpoint=c->knots[n].x;c->cursor=0;c->ready=1;return 0;
}
int ssx3_game_view_curve_replace(struct ssx3_game_view_curve *c,size_t points,
 int clamped,float first_slope,float last_slope)
{
 if(!c||points<2||points>256)return EINVAL;
 free(c->knots);memset(c,0,sizeof *c);
 c->knots=malloc(points*sizeof *c->knots);if(!c->knots)return ENOMEM;
 c->points=points;c->clamped=clamped!=0;c->first_slope=first_slope;c->last_slope=last_slope;return 0;
}
int ssx3_game_view_curve_append(struct ssx3_game_view_curve *c,float x,float y)
{
 if(!c||!c->knots||c->ready||c->appended>=c->points)return EINVAL;
 c->knots[c->appended].x=x;c->knots[c->appended].y=y;
 if(++c->appended==c->points)return coefficients(c);return 0;
}
void ssx3_game_view_curve_close(struct ssx3_game_view_curve *c)
{if(c){free(c->knots);memset(c,0,sizeof *c);}}
int ssx3_game_view_curve_sample(struct ssx3_game_view_curve *c,float x,float *out)
{
 if(!c||!c->ready||!out||!c->knots||c->cursor>=c->points-1)return EINVAL;
 /* Original unordered selection cannot identify a segment and can loop.
  * The native operation refuses it rather than inventing a result. */
 size_t last=c->points-2,index=c->cursor;
 float end=index==last?c->endpoint:c->knots[index+1].x;
 enum ssx3_numeric_order start_order=ssx3_native_original_compare_f32(x,c->knots[index].x);
 if(start_order==SSX3_NUM_UNORDERED)return ENOTSUP;
 enum ssx3_numeric_order end_order=SSX3_NUM_EQUAL;
 if(start_order!=SSX3_NUM_LESS){
  end_order=ssx3_native_original_compare_f32(x,end);
  if(end_order==SSX3_NUM_UNORDERED)return ENOTSUP;
 }
 if(start_order==SSX3_NUM_LESS||end_order==SSX3_NUM_GREATER){
  if(start_order!=SSX3_NUM_LESS){
   if(index==last)return ERANGE; /* Original would read beyond its segment array. */
   if(index==last-1)index=last;
   else if(ssx3_native_original_compare_f32(x,c->knots[index+2].x)==SSX3_NUM_LESS)index++;
   else index=SIZE_MAX;
  }else if(ssx3_native_original_compare_f32(x,c->knots[1].x)==SSX3_NUM_LESS)index=0;
  else index=SIZE_MAX;
  if(index==SIZE_MAX){
   size_t low=0,high=last;
   for(;;){
    size_t mid=low+(high-low)/2;
    enum ssx3_numeric_order a=ssx3_native_original_compare_f32(x,c->knots[mid].x);
    if(a==SSX3_NUM_UNORDERED)return ENOTSUP;
    if(a==SSX3_NUM_LESS){if(mid==high)return ERANGE;high=mid;continue;}
    float next=mid==last?c->endpoint:c->knots[mid+1].x;
    enum ssx3_numeric_order b=ssx3_native_original_compare_f32(x,next);
    if(b==SSX3_NUM_UNORDERED)return ENOTSUP;
    if(b==SSX3_NUM_LESS||b==SSX3_NUM_EQUAL){index=mid;break;}
    if(mid==last)return ERANGE;low=mid+1;
   }
  }
  c->cursor=index;
 }
 *out=ssx3_game_view_curve_segment_evaluate(&c->knots[index].segment,x);return 0;
}
