#include "platform/common/menu_input.h"
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_host_menu_input {
 struct ssx3_host_menu_input **owner;
 pthread_mutex_t mutex;
 struct ssx3_host_menu_input_geometry geometry;
 struct ssx3_host_menu_input_event events[64];
 uint64_t generation,consumer;
 unsigned head,count,configured;
};
int ssx3_host_menu_input_create(struct ssx3_host_menu_input **out)
{
 if(!out||*out)return EINVAL;struct ssx3_host_menu_input *s=calloc(1,sizeof *s);if(!s)return ENOMEM;
 int e=pthread_mutex_init(&s->mutex,NULL);if(e){free(s);return e;}s->owner=out;s->generation=1;*out=s;return 0;
}
int ssx3_host_menu_input_destroy(struct ssx3_host_menu_input **out)
{
 if(!out||!*out||(*out)->owner!=out)return EINVAL;struct ssx3_host_menu_input *s=*out;
 int e=pthread_mutex_destroy(&s->mutex);if(e)return e;free(s);*out=NULL;return 0;
}
int ssx3_host_menu_input_configure(struct ssx3_host_menu_input *s,const struct ssx3_host_menu_input_geometry *g)
{
 if(!s||!g)return EINVAL;int e=pthread_mutex_lock(&s->mutex);if(e)return e;
 const struct ssx3_host_menu_input_geometry *a=&s->geometry;
 if(!s->configured||a->window_id!=g->window_id||a->window_width!=g->window_width||a->window_height!=g->window_height||a->drawable_width!=g->drawable_width||a->drawable_height!=g->drawable_height||a->source_width!=g->source_width||a->source_height!=g->source_height||a->focused!=g->focused||a->blocked!=g->blocked){
  if(s->generation==UINT64_MAX){pthread_mutex_unlock(&s->mutex);return EOVERFLOW;}
  s->geometry=*g;s->configured=1;s->head=s->count=0;++s->generation;
 }
 return pthread_mutex_unlock(&s->mutex);
}
int ssx3_host_menu_input_push(struct ssx3_host_menu_input *s,const struct ssx3_host_menu_input_event *event)
{
 if(!s||!event||event->kind<SSX3_MENU_UP||event->kind>SSX3_MENU_SCROLL)return EINVAL;
 int e=pthread_mutex_lock(&s->mutex);if(e)return e;
 if(!s->consumer||!s->configured||!s->geometry.focused||s->geometry.blocked){pthread_mutex_unlock(&s->mutex);return ECANCELED;}
 if(event->generation&&event->generation!=s->generation){pthread_mutex_unlock(&s->mutex);return ESTALE;}
 if(event->kind==SSX3_MENU_POINTER&&s->count){unsigned last=(s->head+s->count-1)%64;
  if(s->events[last].kind==SSX3_MENU_POINTER){s->events[last]=*event;s->events[last].generation=s->generation;s->events[last].geometry=s->geometry;return pthread_mutex_unlock(&s->mutex);}}
 if(s->count==64){pthread_mutex_unlock(&s->mutex);return EAGAIN;}
 unsigned i=(s->head+s->count)%64;s->events[i]=*event;s->events[i].generation=s->generation;s->events[i].geometry=s->geometry;++s->count;
 return pthread_mutex_unlock(&s->mutex);
}
int ssx3_host_menu_input_read(struct ssx3_host_menu_input *s,uint64_t consumer,struct ssx3_host_menu_input_event *out,unsigned *available)
{
 if(!s||!consumer||!out||!available)return EINVAL;int e=pthread_mutex_lock(&s->mutex);if(e)return e;*available=0;
 if(s->consumer!=consumer){if(s->generation==UINT64_MAX){pthread_mutex_unlock(&s->mutex);return EOVERFLOW;}s->consumer=consumer;s->head=s->count=0;++s->generation;}
 else if(s->count){*out=s->events[s->head];s->head=(s->head+1)%64;--s->count;*available=1;}
 return pthread_mutex_unlock(&s->mutex);
}
int ssx3_host_menu_input_reset(struct ssx3_host_menu_input *s)
{
 if(!s)return EINVAL;int e=pthread_mutex_lock(&s->mutex);if(e)return e;if(s->generation==UINT64_MAX){pthread_mutex_unlock(&s->mutex);return EOVERFLOW;}s->head=s->count=0;s->consumer=0;++s->generation;return pthread_mutex_unlock(&s->mutex);
}
int ssx3_host_menu_input_active(struct ssx3_host_menu_input *s,unsigned *active,uint64_t *generation)
{
 if(!s||!active||!generation)return EINVAL;int e=pthread_mutex_lock(&s->mutex);if(e)return e;
 *active=s->consumer!=0;*generation=s->generation;return pthread_mutex_unlock(&s->mutex);
}
int ssx3_host_menu_input_map(const struct ssx3_host_menu_input_event *e,int32_t x,int32_t y,float *out_x,float *out_y)
{
 if(!e||!out_x||!out_y)return EINVAL;const struct ssx3_host_menu_input_geometry *g=&e->geometry;
 if(!g->focused||g->blocked||!g->window_width||!g->window_height||!g->drawable_width||!g->drawable_height||!g->source_width||!g->source_height||x<0||y<0||(uint32_t)x>=g->window_width||(uint32_t)y>=g->window_height)return ERANGE;
 double dw=g->drawable_width,dh=g->drawable_height,sw=g->source_width,sh=g->source_height;
 uint32_t fw,fh;if((uint64_t)g->drawable_width*g->source_height<=(uint64_t)g->drawable_height*g->source_width){fw=g->drawable_width;fh=(uint32_t)((uint64_t)g->drawable_width*g->source_height/g->source_width);}
 else{fh=g->drawable_height;fw=(uint32_t)((uint64_t)g->drawable_height*g->source_width/g->source_height);}
 if(!fw||!fh)return ERANGE;
 double px=(double)x*dw/g->window_width,py=(double)y*dh/g->window_height;
 double left=(g->drawable_width-fw)/2u,top=(g->drawable_height-fh)/2u;
 if(px<left||px>=left+fw||py<top||py>=top+fh)return ERANGE;
 *out_x=(float)(320.0+((px-left)/fw-0.5)*(480.0*sw/sh));*out_y=(float)((py-top)*480.0/fh);return 0;
}
