#include "platform/common/window_events.h"
#include <SDL_vulkan.h>
#include <SDL.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#define WINDOW_KEY "ssx3.host_window_events.v1"
struct ssx3_host_window_events {
    ssx3_host_window_events **owner;
    pthread_mutex_t lock;pthread_t thread;
    ssx3_host_frame_present **session_owner,*session;
    SDL_Window *window;
    struct ssx3_window_events_options options;
    struct ssx3_window_events_state state;
    struct ssx3_window_event_fact facts[32];
    uint64_t next_sequence;
    unsigned cooperative_close;
};
static atomic_uint_fast64_t generations=1;
static enum ssx3_window_events_code enter(ssx3_host_window_events *p){
    if(!p)return SSX3_WINDOW_EVENTS_ARGUMENT;
    if(!pthread_equal(pthread_self(),p->thread))return SSX3_WINDOW_EVENTS_THREAD;
    return pthread_mutex_trylock(&p->lock)?SSX3_WINDOW_EVENTS_BUSY:SSX3_WINDOW_EVENTS_OK;
}
static enum ssx3_window_events_code leave(ssx3_host_window_events *p,enum ssx3_window_events_code r){pthread_mutex_unlock(&p->lock);return r;}
static enum ssx3_window_events_code lower(ssx3_host_window_events *p,enum ssx3_frame_present_code c){
    p->state.session_error=c;return c==SSX3_FRAME_PRESENT_BUSY?SSX3_WINDOW_EVENTS_BUSY:SSX3_WINDOW_EVENTS_SESSION;
}
static int destination(ssx3_host_window_events *p,const void *out,size_t n){
    if(!out||n>UINTPTR_MAX-(uintptr_t)out)return 0;
    uintptr_t a=(uintptr_t)out,b=(uintptr_t)p;
    if(a<b+sizeof *p&&b<a+n)return 0;
    b=(uintptr_t)p->owner;if(a<b+sizeof *p->owner&&b<a+n)return 0;
    b=(uintptr_t)p->session_owner;if(p->session_owner&&a<b+sizeof *p->session_owner&&b<a+n)return 0;
    return 1;
}
static void unmark(ssx3_host_window_events *p){
    SDL_Window *w=SDL_GetWindowFromID(p->state.window_id);
    if(w&&w==p->window&&SDL_GetWindowData(w,WINDOW_KEY)==p)SDL_SetWindowData(w,WINDOW_KEY,NULL);
}
static enum ssx3_window_events_code source(ssx3_host_window_events *p,struct ssx3_frame_present_state *out){
    if(!p->session_owner||*p->session_owner!=p->session)return SSX3_WINDOW_EVENTS_SOURCE;
    enum ssx3_frame_present_code c=ssx3_host_frame_present_get_state(p->session,out);
    if(c)return lower(p,c);
    if(out->closing||out->owner_generation!=p->state.session_generation||out->window_id!=p->state.window_id)
        return SSX3_WINDOW_EVENTS_SOURCE;
    SDL_Window *w=SDL_GetWindowFromID(out->window_id);
    if(!w||w!=p->window||SDL_GetWindowData(w,WINDOW_KEY)!=p)return SSX3_WINDOW_EVENTS_SOURCE;
    return SSX3_WINDOW_EVENTS_OK;
}
static enum ssx3_window_events_code bind(ssx3_host_window_events *p,ssx3_host_frame_present **owner){
    if(!owner||!*owner)return SSX3_WINDOW_EVENTS_ARGUMENT;
    if(p->state.binding_generation==UINT64_MAX)return SSX3_WINDOW_EVENTS_LIMIT;
    struct ssx3_frame_present_state s;enum ssx3_frame_present_code c=ssx3_host_frame_present_get_state(*owner,&s);
    if(c)return lower(p,c);
    if(s.closing||!s.owner_generation||!s.window_id)return SSX3_WINDOW_EVENTS_SOURCE;
    SDL_Window *w=SDL_GetWindowFromID(s.window_id);if(!w)return SSX3_WINDOW_EVENTS_SOURCE;
    void *old=SDL_GetWindowData(w,WINDOW_KEY);if(old&&old!=p)return SSX3_WINDOW_EVENTS_BUSY;
    SDL_SetWindowData(w,WINDOW_KEY,p);
    if(SDL_GetWindowData(w,WINDOW_KEY)!=p)return SSX3_WINDOW_EVENTS_RESOURCES;
    if(w!=p->window)unmark(p);
    p->session_owner=owner;p->session=*owner;p->window=w;p->state.session_generation=s.owner_generation;
    p->state.window_id=s.window_id;p->state.binding_generation++;p->state.close_requested=0;p->state.backpressure=0;
    p->state.session_error=SSX3_FRAME_PRESENT_OK;return SSX3_WINDOW_EVENTS_OK;
}
enum ssx3_window_events_code ssx3_host_window_events_create(ssx3_host_window_events **out,
 ssx3_host_frame_present **session,const struct ssx3_window_events_options *o){
    if(!out||*out||!o||o->version!=1||o->flags||!o->capacity||o->capacity>32)return SSX3_WINDOW_EVENTS_ARGUMENT;
    ssx3_host_window_events *p=calloc(1,sizeof *p);if(!p)return SSX3_WINDOW_EVENTS_RESOURCES;
    uint_fast64_t gen=atomic_load(&generations);
    do{if(gen==UINT64_MAX){free(p);return SSX3_WINDOW_EVENTS_LIMIT;}}while(!atomic_compare_exchange_weak(&generations,&gen,gen+1));
    if(pthread_mutex_init(&p->lock,NULL)){free(p);return SSX3_WINDOW_EVENTS_RESOURCES;}
    p->owner=out;p->thread=pthread_self();p->options=*o;p->state.owner_generation=gen;p->next_sequence=1;
    enum ssx3_window_events_code c=bind(p,session);
    if(c){unmark(p);pthread_mutex_destroy(&p->lock);free(p);return c;}
    *out=p;return SSX3_WINDOW_EVENTS_OK;
}
static enum ssx3_window_event_kind kind(const SDL_Event *e){
    if(e->type!=SDL_WINDOWEVENT)return 0;
    switch(e->window.event){
    case SDL_WINDOWEVENT_RESIZED:case SDL_WINDOWEVENT_SIZE_CHANGED:return SSX3_WINDOW_EVENT_RESIZE;
    case SDL_WINDOWEVENT_MINIMIZED:return SSX3_WINDOW_EVENT_MINIMIZE;
    case SDL_WINDOWEVENT_RESTORED:return SSX3_WINDOW_EVENT_RESTORE;
    case SDL_WINDOWEVENT_CLOSE:return SSX3_WINDOW_EVENT_CLOSE;
    default:return 0;
    }
}
/* Under SDL's immediate filter lock: bounded local scalar copies ONLY. No
 * nested SDK, getter, session action, allocation, wait or callback invocation. */
static int SDLCALL capture(void *opaque,SDL_Event *e){
    ssx3_host_window_events *p=opaque;enum ssx3_window_event_kind k=kind(e);
    if(!k||e->window.windowID!=p->state.window_id)return 1;
    if(p->state.pending==p->options.capacity){p->state.backpressure=1;return 1;}
    struct ssx3_window_event_fact *f=&p->facts[p->state.pending++];memset(f,0,sizeof *f);
    f->sequence=p->next_sequence++;f->binding_generation=p->state.binding_generation;
    f->session_generation=p->state.session_generation;f->window_id=e->window.windowID;
    f->timestamp=e->window.timestamp;f->kind=k;f->data1=e->window.data1;f->data2=e->window.data2;
    p->state.captured++;return 0;
}
struct close_observation {uint32_t window_id;unsigned found;};
static int SDLCALL observe_close(void *opaque,SDL_Event *event)
{
 struct close_observation *observation=opaque;
 if(event->type==SDL_WINDOWEVENT&&event->window.windowID==observation->window_id&&event->window.event==SDL_WINDOWEVENT_CLOSE)observation->found=1;
 return 1;
}
enum ssx3_window_events_code ssx3_host_window_events_close_pending(ssx3_host_window_events *p,unsigned *out)
{
 enum ssx3_window_events_code c=enter(p);if(c)return c;
 if(!destination(p,out,sizeof *out))return leave(p,SSX3_WINDOW_EVENTS_ARGUMENT);
 struct ssx3_frame_present_state state;c=source(p,&state);if(c)return leave(p,c);
 struct close_observation observation={.window_id=p->state.window_id,.found=p->state.close_requested};
 for(uint32_t i=0;i<p->state.pending;i++)if(p->facts[i].kind==SSX3_WINDOW_EVENT_CLOSE)observation.found=1;
 SDL_PumpEvents();c=source(p,&state);if(c)return leave(p,c);
 SDL_FilterEvents(observe_close,&observation);*out=observation.found;
 return leave(p,SSX3_WINDOW_EVENTS_OK);
}
enum ssx3_window_events_code ssx3_host_window_events_cooperative_close(ssx3_host_window_events *p){
    enum ssx3_window_events_code c=enter(p);if(c)return c;
    if(p->cooperative_close||p->state.close_requested)return leave(p,SSX3_WINDOW_EVENTS_STATE);
    p->cooperative_close=1;return leave(p,SSX3_WINDOW_EVENTS_OK);
}
enum ssx3_window_events_code ssx3_host_window_events_collect(ssx3_host_window_events *p){
    enum ssx3_window_events_code c=enter(p);if(c)return c;
    if(p->state.pending)return leave(p,SSX3_WINDOW_EVENTS_BUSY);
    if(p->state.close_requested)return leave(p,SSX3_WINDOW_EVENTS_CLOSED);
    if(p->next_sequence>UINT64_MAX-p->options.capacity||p->state.captured>UINT64_MAX-p->options.capacity)
        return leave(p,SSX3_WINDOW_EVENTS_LIMIT);
    struct ssx3_frame_present_state state;c=source(p,&state);if(c)return leave(p,c);
    SDL_PumpEvents();c=source(p,&state);if(c)return leave(p,c);
    p->state.backpressure=0;SDL_FilterEvents(capture,p);
    return leave(p,SSX3_WINDOW_EVENTS_OK);
}
/* Captured diagnostic only: inspect a blocked head without SDK/session actions,
 * removing facts or granting current window/source authority. */
enum ssx3_window_events_code ssx3_host_window_events_peek(ssx3_host_window_events *p,struct ssx3_window_event_fact *out){
    enum ssx3_window_events_code c=enter(p);if(c)return c;
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_WINDOW_EVENTS_ARGUMENT);
    if(!p->state.pending)return leave(p,SSX3_WINDOW_EVENTS_STATE);
    memcpy(out,&p->facts[0],sizeof *out);return leave(p,SSX3_WINDOW_EVENTS_OK);
}
enum ssx3_window_events_code ssx3_host_window_events_step(ssx3_host_window_events *p,struct ssx3_window_event_receipt *out){
    enum ssx3_window_events_code c=enter(p);if(c)return c;
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_WINDOW_EVENTS_ARGUMENT);
    if(!p->state.pending)return leave(p,SSX3_WINDOW_EVENTS_STATE);
    if(p->state.close_requested)return leave(p,SSX3_WINDOW_EVENTS_CLOSED);
    if(p->state.applied==UINT64_MAX||p->state.cancelled>UINT64_MAX-p->state.pending)
        return leave(p,SSX3_WINDOW_EVENTS_LIMIT);
    struct ssx3_frame_present_state state;c=source(p,&state);if(c)return leave(p,c);
    struct ssx3_window_event_receipt receipt;memset(&receipt,0,sizeof receipt);
    receipt.fact=p->facts[0];
    if(receipt.fact.binding_generation!=p->state.binding_generation||receipt.fact.session_generation!=p->state.session_generation||receipt.fact.window_id!=p->state.window_id)
        return leave(p,SSX3_WINDOW_EVENTS_SOURCE);
    enum ssx3_frame_present_code s=SSX3_FRAME_PRESENT_OK;unsigned resize=0;int actual_w=0,actual_h=0;
    if(receipt.fact.kind==SSX3_WINDOW_EVENT_RESIZE){
        if(receipt.fact.data1<=0||receipt.fact.data2<=0)return leave(p,SSX3_WINDOW_EVENTS_ARGUMENT);
        SDL_GetWindowSize(p->window,&actual_w,&actual_h);
        if(actual_w<=0||actual_h<=0||(SDL_GetWindowFlags(p->window)&SDL_WINDOW_MINIMIZED))receipt.no_operation=1;
        else {
            int dw=0,dh=0;SDL_Vulkan_GetDrawableSize(p->window,&dw,&dh);
            receipt.no_operation=!state.resize_pending&&dw>0&&dh>0&&state.width==(uint32_t)dw&&state.height==(uint32_t)dh;
            s=ssx3_host_frame_present_resize_observed(p->session,(uint32_t)actual_w,(uint32_t)actual_h);resize=1;
        }
    }else if(receipt.fact.kind==SSX3_WINDOW_EVENT_CLOSE&&p->cooperative_close){
    }else if(receipt.fact.kind==SSX3_WINDOW_EVENT_MINIMIZE||receipt.fact.kind==SSX3_WINDOW_EVENT_CLOSE){
        receipt.no_operation=state.paused;s=ssx3_host_frame_present_pause(p->session,1);
    }else if(receipt.fact.kind==SSX3_WINDOW_EVENT_RESTORE){
        receipt.no_operation=!state.paused;s=ssx3_host_frame_present_pause(p->session,0);
        if(!s){SDL_GetWindowSize(p->window,&actual_w,&actual_h);
            if(actual_w>0&&actual_h>0&&!(SDL_GetWindowFlags(p->window)&SDL_WINDOW_MINIMIZED)){
                int dw=0,dh=0;SDL_Vulkan_GetDrawableSize(p->window,&dw,&dh);
                if(state.resize_pending||dw<=0||dh<=0||state.width!=(uint32_t)dw||state.height!=(uint32_t)dh)receipt.no_operation=0;
                s=ssx3_host_frame_present_resize_observed(p->session,(uint32_t)actual_w,(uint32_t)actual_h);resize=1;
            }}
    }else return leave(p,SSX3_WINDOW_EVENTS_ARGUMENT);
    if(resize&&s==SSX3_FRAME_PRESENT_RESTORED){
        receipt.resize_reverted=1;
        SDL_GetWindowSize(p->window,&actual_w,&actual_h);s=SSX3_FRAME_PRESENT_OK;
    }
    if(s)return leave(p,lower(p,s));
    if(resize){
        int final_w=0,final_h=0;SDL_GetWindowSize(p->window,&final_w,&final_h);
        receipt.resize_superseded=final_w!=actual_w||final_h!=actual_h;
        actual_w=final_w;actual_h=final_h;
        struct ssx3_frame_present_state fresh;s=ssx3_host_frame_present_get_state(p->session,&fresh);
        if(s)return leave(p,lower(p,s));
        int drawable_w=0,drawable_h=0;SDL_Vulkan_GetDrawableSize(p->window,&drawable_w,&drawable_h);
        if(fresh.owner_generation!=p->state.session_generation||fresh.window_id!=p->state.window_id||drawable_w<=0||drawable_h<=0||
            fresh.width!=(uint32_t)drawable_w||fresh.height!=(uint32_t)drawable_h)
            return leave(p,SSX3_WINDOW_EVENTS_SOURCE);
    }
    p->state.pending--;memmove(p->facts,p->facts+1,p->state.pending*sizeof p->facts[0]);
    if(receipt.fact.kind==SSX3_WINDOW_EVENT_CLOSE)p->state.close_requested=1;
    receipt.close_requested=p->state.close_requested;receipt.resulting_window_id=p->state.window_id;
    p->state.applied++;p->state.session_error=SSX3_FRAME_PRESENT_OK;
    memcpy(out,&receipt,sizeof receipt);return leave(p,SSX3_WINDOW_EVENTS_OK);
}
enum ssx3_window_events_code ssx3_host_window_events_discard(ssx3_host_window_events *p){
    enum ssx3_window_events_code c=enter(p);if(c)return c;
    if(p->state.cancelled>UINT64_MAX-p->state.pending)return leave(p,SSX3_WINDOW_EVENTS_LIMIT);
    p->state.cancelled+=p->state.pending;p->state.pending=0;memset(p->facts,0,sizeof p->facts);
    return leave(p,SSX3_WINDOW_EVENTS_OK);
}
enum ssx3_window_events_code ssx3_host_window_events_rebind(ssx3_host_window_events *p,ssx3_host_frame_present **session){
    enum ssx3_window_events_code c=enter(p);if(c)return c;
    if(session&&*session==p->session&&session==p->session_owner){
        struct ssx3_frame_present_state state;c=source(p,&state);return leave(p,c);
    }
    if(p->state.pending)return leave(p,SSX3_WINDOW_EVENTS_BUSY);
    return leave(p,bind(p,session));
}
enum ssx3_window_events_code ssx3_host_window_events_get_state(ssx3_host_window_events *p,struct ssx3_window_events_state *out){
    enum ssx3_window_events_code c=enter(p);if(c)return c;
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_WINDOW_EVENTS_ARGUMENT);
    memcpy(out,&p->state,sizeof *out);return leave(p,SSX3_WINDOW_EVENTS_OK);
}
enum ssx3_window_events_code ssx3_host_window_events_destroy(ssx3_host_window_events **owner){
    if(!owner||!*owner)return SSX3_WINDOW_EVENTS_ARGUMENT;
    ssx3_host_window_events *p=*owner;enum ssx3_window_events_code c=enter(p);if(c)return c;
    if(p->owner!=owner)return leave(p,SSX3_WINDOW_EVENTS_SOURCE);
    if(p->state.pending)return leave(p,SSX3_WINDOW_EVENTS_BUSY);
    unmark(p);pthread_mutex_unlock(&p->lock);pthread_mutex_destroy(&p->lock);free(p);*owner=NULL;
    return SSX3_WINDOW_EVENTS_OK;
}
