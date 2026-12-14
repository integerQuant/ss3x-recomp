#include "host_native_window.h"
#include <errno.h>
#include "host_video_settings.h"
#include <SDL.h>
#include <startup_title_input_window.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_host_native_window {
    ssx3_host_native_window **owner;
    pthread_mutex_t lock;pthread_t thread;
    ssx3_host_frame_present *session;
    ssx3_host_window_events *events;
    struct ssx3_native_window_error error;
    uint64_t generation,minimize_requests,restore_requests;
    unsigned closing,needs_rebind;
    ssx3_input_window_parent_value input_value;
    ssx3_input_window_parent_view *input_slot;uint64_t input_lease;
};
static atomic_uint_fast64_t generations=1;
static enum ssx3_native_window_code enter(ssx3_host_native_window *p){
    if(!p)return SSX3_NATIVE_WINDOW_ARGUMENT;
    if(!pthread_equal(pthread_self(),p->thread))return SSX3_NATIVE_WINDOW_THREAD;
    return pthread_mutex_trylock(&p->lock)?SSX3_NATIVE_WINDOW_BUSY:SSX3_NATIVE_WINDOW_OK;
}
static enum ssx3_native_window_code leave(ssx3_host_native_window *p,enum ssx3_native_window_code c){
    /* MAIN return path, outside every pure source hook. The existing getter
       is a CPU-only copy; sticky terminal survives cleanup OK/helper disposal
       and later successful event paths which replace the outer error code. */
    if(p->session)(void)ssx3_host_frame_present_last_error(p->session,&p->error.inner);
    pthread_mutex_unlock(&p->lock);return c;
}
static int overlap(const void *a,size_t n,const void *b,size_t m){return m&&(uintptr_t)a<(uintptr_t)b+m&&(uintptr_t)b<(uintptr_t)a+n;}
static int destination(ssx3_host_native_window *p,const void *out,size_t n){
    return out&&n<=UINTPTR_MAX-(uintptr_t)out&&!overlap(out,n,p,sizeof *p)&&!overlap(out,n,p->owner,sizeof *p->owner);
}
static enum ssx3_native_window_code frame_error(ssx3_host_native_window *p,enum ssx3_frame_present_code c){
    memset(&p->error,0,sizeof p->error);p->error.session=c;
    p->error.code=c==SSX3_FRAME_PRESENT_OK?SSX3_NATIVE_WINDOW_OK:c==SSX3_FRAME_PRESENT_BUSY?SSX3_NATIVE_WINDOW_BUSY:
        c==SSX3_FRAME_PRESENT_DISPLAY?SSX3_NATIVE_WINDOW_DISPLAY:SSX3_NATIVE_WINDOW_SESSION;
    if(c&&p->session)(void)ssx3_host_frame_present_last_error(p->session,&p->error.inner);
    return p->error.code;
}
static enum ssx3_native_window_code event_error(ssx3_host_native_window *p,enum ssx3_window_events_code c){
    memset(&p->error,0,sizeof p->error);p->error.events=c;
    p->error.code=c==SSX3_WINDOW_EVENTS_OK?SSX3_NATIVE_WINDOW_OK:c==SSX3_WINDOW_EVENTS_BUSY?SSX3_NATIVE_WINDOW_BUSY:SSX3_NATIVE_WINDOW_EVENTS;
    if(c==SSX3_WINDOW_EVENTS_SESSION&&p->events){
        struct ssx3_window_events_state state={0};
        if(ssx3_host_window_events_get_state(p->events,&state)==SSX3_WINDOW_EVENTS_OK)
            p->error.session=state.session_error;
    }
    if(c&&p->session)(void)ssx3_host_frame_present_last_error(p->session,&p->error.inner);
    return p->error.code;
}
static enum ssx3_native_window_code active(ssx3_host_native_window *p){
    if(p->closing)return SSX3_NATIVE_WINDOW_CLOSING;
    return p->session&&p->events?SSX3_NATIVE_WINDOW_OK:SSX3_NATIVE_WINDOW_STATE;
}
static enum ssx3_native_window_code states(ssx3_host_native_window *p,struct ssx3_native_window_state *out){
    struct ssx3_native_window_state s;memset(&s,0,sizeof s);
    s.owner_generation=p->generation;s.minimize_requests=p->minimize_requests;s.restore_requests=p->restore_requests;
    s.closing=p->closing;s.needs_rebind=p->needs_rebind;
    if(p->session){enum ssx3_frame_present_code c=ssx3_host_frame_present_get_state(p->session,&s.frame);if(c)return frame_error(p,c);}
    if(p->events){enum ssx3_window_events_code c=ssx3_host_window_events_get_state(p->events,&s.events);if(c)return event_error(p,c);}
    memcpy(out,&s,sizeof s);return SSX3_NATIVE_WINDOW_OK;
}
static enum ssx3_native_window_code rebind(ssx3_host_native_window *p){
    if(!p->needs_rebind)return SSX3_NATIVE_WINDOW_OK;
    if(p->input_slot)return SSX3_NATIVE_WINDOW_BUSY;
    enum ssx3_window_events_code c=ssx3_host_window_events_rebind(p->events,&p->session);
    if(c)return event_error(p,c);
    p->needs_rebind=0;return SSX3_NATIVE_WINDOW_OK;
}
enum ssx3_native_window_code ssx3_host_native_window_cooperative_close(ssx3_host_native_window *p){
    enum ssx3_native_window_code c=enter(p);if(c)return c;
    c=active(p);if(c)return leave(p,c);
    return leave(p,event_error(p,ssx3_host_window_events_cooperative_close(p->events)));
}
enum ssx3_native_window_code ssx3_host_native_window_create(ssx3_host_native_window **out,
 const struct ssx3_native_window_options *o,struct ssx3_native_window_error *error){
    if(!out||*out||!o||o->version!=1||o->flags>SSX3_NATIVE_WINDOW_FIT_LINEAR_OPAQUE||!o->event_capacity||o->event_capacity>32)return SSX3_NATIVE_WINDOW_ARGUMENT;
    ssx3_host_native_window *p=calloc(1,sizeof *p);if(!p)return SSX3_NATIVE_WINDOW_RESOURCES;
    uint_fast64_t gen=atomic_load(&generations);
    do{if(gen==UINT64_MAX){free(p);return SSX3_NATIVE_WINDOW_RESOURCES;}}while(!atomic_compare_exchange_weak(&generations,&gen,gen+1));
    if(pthread_mutex_init(&p->lock,NULL)){free(p);return SSX3_NATIVE_WINDOW_RESOURCES;}
    p->owner=out;p->thread=pthread_self();p->generation=gen;*out=p;
    const struct ssx3_frame_present_options po={SSX3_FRAME_PRESENT_VULKAN_V1,SSX3_FRAME_PRESENT_WINDOWED|
        (o->flags==SSX3_NATIVE_WINDOW_FIT_LINEAR_OPAQUE?SSX3_FRAME_PRESENT_FIT_LINEAR_OPAQUE:o->flags==SSX3_NATIVE_WINDOW_FIT_NEAREST_OPAQUE?SSX3_FRAME_PRESENT_FIT_NEAREST_OPAQUE:0),
        o->width,o->height,o->maximum_readback_bytes,o->pacing,o->source_width,o->source_height,o->maximum_source_bytes,o->maximum_staging_bytes,o->startup_fallback_width,o->startup_fallback_height};
    enum ssx3_native_window_code c=frame_error(p,ssx3_host_frame_present_create(&p->session,&po,&p->error.inner));
    if(!c){const struct ssx3_window_events_options eo={1,0,o->event_capacity};
        c=event_error(p,ssx3_host_window_events_create(&p->events,&p->session,&eo));}
    if(c)p->closing=1;
    if(error)memcpy(error,&p->error,sizeof *error);
    return c;
}
enum ssx3_native_window_code ssx3_host_native_window_submit(ssx3_host_native_window *p,
 ssx3_gpu_gl_surface *source,const struct ssx3_frame_present_request *request,ssx3_native_window_receipt *out){
    enum ssx3_native_window_code c=enter(p);if(c)return c;
    c=active(p);if(c)return leave(p,c);
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
    c=rebind(p);if(c)return leave(p,c);
    struct ssx3_native_window_state s;c=states(p,&s);if(c)return leave(p,c);
    if(s.events.pending)return leave(p,SSX3_NATIVE_WINDOW_BUSY);
    if(s.events.close_requested)return leave(p,SSX3_NATIVE_WINDOW_STATE);
    return leave(p,frame_error(p,ssx3_host_frame_present_submit(p->session,source,request,out)));
}
enum ssx3_native_window_code ssx3_host_native_window_submit_image(ssx3_host_native_window *p,
 ssx3_host_graphics_service *service,const ssx3_graphics_job_ticket *ticket,ssx3_native_window_receipt *out){
    /* Forward original service/ticket/receipt authority. The inner session
     * alone selects the authenticated defined or first-undefined transport;
     * aliases preserve its actual pixel policy without adding a pixel view. */
    enum ssx3_native_window_code c=enter(p);if(c)return c;
    c=active(p);if(c)return leave(p,c);
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
    c=rebind(p);if(c)return leave(p,c);
    struct ssx3_native_window_state s;c=states(p,&s);if(c)return leave(p,c);
    if(s.events.pending)return leave(p,SSX3_NATIVE_WINDOW_BUSY);
    if(s.events.close_requested)return leave(p,SSX3_NATIVE_WINDOW_STATE);
    return leave(p,frame_error(p,ssx3_host_frame_present_submit_image(p->session,service,ticket,out)));
}
enum ssx3_native_window_code ssx3_host_native_window_submit_readback(ssx3_host_native_window *p,
 ssx3_host_graphics_service *service,const ssx3_graphics_job_ticket *ticket,ssx3_native_window_receipt *out){
    /* Forward original service/ticket/receipt authority. The inner session
     * alone selects the authenticated defined or first-undefined transport;
     * aliases preserve its actual pixel policy without adding a pixel view. */
    enum ssx3_native_window_code c=enter(p);if(c)return c;
    c=active(p);if(c)return leave(p,c);
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
    c=rebind(p);if(c)return leave(p,c);
    struct ssx3_native_window_state s;c=states(p,&s);if(c)return leave(p,c);
    if(s.events.pending)return leave(p,SSX3_NATIVE_WINDOW_BUSY);
    if(s.events.close_requested)return leave(p,SSX3_NATIVE_WINDOW_STATE);
    return leave(p,frame_error(p,ssx3_host_frame_present_submit_readback(p->session,service,ticket,out)));
}
enum ssx3_native_window_code ssx3_host_native_window_retry(ssx3_host_native_window *p){
    enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
    return leave(p,frame_error(p,ssx3_host_frame_present_retry(p->session)));
}
enum ssx3_native_window_code ssx3_host_native_window_discard(ssx3_host_native_window *p){
    enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
    return leave(p,frame_error(p,ssx3_host_frame_present_discard(p->session)));
}
enum ssx3_native_window_code ssx3_host_native_window_acknowledge(ssx3_host_native_window *p,ssx3_native_window_receipt *receipt){
    enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
    if(!destination(p,receipt,sizeof *receipt))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
    return leave(p,frame_error(p,ssx3_host_frame_present_acknowledge(p->session,receipt)));
}
enum ssx3_native_window_code ssx3_host_native_window_retain(ssx3_host_native_window *p,ssx3_native_window_view *view){
    enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
    if(!destination(p,view,sizeof *view))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
    return leave(p,frame_error(p,ssx3_host_frame_present_retain(p->session,view)));
}
enum ssx3_native_window_code ssx3_host_native_window_release(ssx3_host_native_window *p,ssx3_native_window_view *view){
    enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
    if(!destination(p,view,sizeof *view))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
    return leave(p,frame_error(p,ssx3_host_frame_present_release(p->session,view)));
}
enum ssx3_native_window_code ssx3_host_native_window_pause(ssx3_host_native_window *p,unsigned paused){
    enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
    if(paused>1)return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
    struct ssx3_native_window_state s;c=states(p,&s);if(c)return leave(p,c);
    if((s.events.pending&&(!s.frame.resize_pending||s.frame.resize_observed))||s.frame.active_views||s.frame.candidate||s.frame.pending_ack)return leave(p,SSX3_NATIVE_WINDOW_BUSY);
    if(s.events.close_requested&&!paused)return leave(p,SSX3_NATIVE_WINDOW_STATE);
    if(s.frame.paused==paused)return leave(p,SSX3_NATIVE_WINDOW_OK);
    if((paused?p->minimize_requests:p->restore_requests)==UINT64_MAX)return leave(p,SSX3_NATIVE_WINDOW_STATE);
    SDL_Window *w=SDL_GetWindowFromID(s.frame.window_id);if(!w)return leave(p,SSX3_NATIVE_WINDOW_STATE);
    c=frame_error(p,ssx3_host_frame_present_pause(p->session,paused));if(c)return leave(p,c);
    if(paused){SDL_MinimizeWindow(w);p->minimize_requests++;}else{SDL_RestoreWindow(w);p->restore_requests++;}
    return leave(p,SSX3_NATIVE_WINDOW_OK);
}
enum ssx3_native_window_code ssx3_host_native_window_resize(ssx3_host_native_window *p,uint32_t w,uint32_t h){
    enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
    if(p->input_slot)return leave(p,SSX3_NATIVE_WINDOW_BUSY);
    c=rebind(p);if(c)return leave(p,c);
    struct ssx3_native_window_state s;c=states(p,&s);if(c)return leave(p,c);
    if((s.events.pending&&(!s.frame.resize_pending||s.frame.resize_observed))||s.frame.active_views||s.frame.candidate||s.frame.pending_ack)return leave(p,SSX3_NATIVE_WINDOW_BUSY);
    if(s.events.close_requested)return leave(p,SSX3_NATIVE_WINDOW_STATE);
    c=frame_error(p,ssx3_host_frame_present_resize(p->session,w,h));if(c)return leave(p,c);
    p->needs_rebind=1;c=rebind(p);return leave(p,c);
}
enum ssx3_native_window_code ssx3_host_native_window_collect(ssx3_host_native_window *p){
    enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
    if(p->input_slot)return leave(p,SSX3_NATIVE_WINDOW_BUSY); /* no SDL collect/filter while borrowed */
    c=rebind(p);if(c)return leave(p,c);
    return leave(p,event_error(p,ssx3_host_window_events_collect(p->events)));
}
enum ssx3_native_window_code ssx3_host_native_window_close_pending(ssx3_host_native_window *p,unsigned *out)
{
 enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
 if(!destination(p,out,sizeof *out))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
 if(p->input_slot)return leave(p,SSX3_NATIVE_WINDOW_BUSY);
 c=rebind(p);if(c)return leave(p,c);
 return leave(p,event_error(p,ssx3_host_window_events_close_pending(p->events,out)));
}
enum ssx3_native_window_code ssx3_host_native_window_peek_event(ssx3_host_native_window *p,struct ssx3_window_event_fact *out){
    enum ssx3_native_window_code c=enter(p);if(c)return c;
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
    if(!p->events)return leave(p,SSX3_NATIVE_WINDOW_STATE);
    /* No rebind, SDK/session action or error reset: preserve BUSY diagnostics. */
    enum ssx3_window_events_code e=ssx3_host_window_events_peek(p->events,out);
    switch(e){
    case SSX3_WINDOW_EVENTS_OK:c=SSX3_NATIVE_WINDOW_OK;break;
    case SSX3_WINDOW_EVENTS_ARGUMENT:c=SSX3_NATIVE_WINDOW_ARGUMENT;break;
    case SSX3_WINDOW_EVENTS_STATE:c=SSX3_NATIVE_WINDOW_STATE;break;
    case SSX3_WINDOW_EVENTS_BUSY:c=SSX3_NATIVE_WINDOW_BUSY;break;
    case SSX3_WINDOW_EVENTS_THREAD:c=SSX3_NATIVE_WINDOW_THREAD;break;
    default:c=SSX3_NATIVE_WINDOW_EVENTS;break;
    }
    return leave(p,c);
}
enum ssx3_native_window_code ssx3_host_native_window_step(ssx3_host_native_window *p,struct ssx3_window_event_receipt *out){
    enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
    if(p->input_slot)return leave(p,SSX3_NATIVE_WINDOW_BUSY);
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
    enum ssx3_window_events_code e=ssx3_host_window_events_step(p->events,out);
    if(e){struct ssx3_native_window_state s;if(!states(p,&s)&&s.frame.window_id!=s.events.window_id)p->needs_rebind=1;}
    return leave(p,event_error(p,e));
}
enum ssx3_native_window_code ssx3_host_native_window_discard_events(ssx3_host_native_window *p){
    enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
    return leave(p,event_error(p,ssx3_host_window_events_discard(p->events)));
}
enum ssx3_native_window_code ssx3_host_native_window_get_state(ssx3_host_native_window *p,struct ssx3_native_window_state *out){
    enum ssx3_native_window_code c=enter(p);if(c)return c;
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
    c=states(p,out);return leave(p,c);
}
enum ssx3_native_window_code ssx3_host_native_window_last_error(ssx3_host_native_window *p,struct ssx3_native_window_error *out){
    enum ssx3_native_window_code c=enter(p);if(c)return c;
    if(!destination(p,out,sizeof *out))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
    memcpy(out,&p->error,sizeof *out);return leave(p,SSX3_NATIVE_WINDOW_OK);
}
enum ssx3_native_window_code ssx3_host_native_window_destroy(ssx3_host_native_window **owner){
    if(!owner||!*owner)return SSX3_NATIVE_WINDOW_ARGUMENT;
    ssx3_host_native_window *p=*owner;enum ssx3_native_window_code c=enter(p);if(c)return c;
    if(p->owner!=owner)return leave(p,SSX3_NATIVE_WINDOW_STATE);
    if(p->input_slot)return leave(p,SSX3_NATIVE_WINDOW_BUSY);
    struct ssx3_native_window_state s;c=states(p,&s);if(c)return leave(p,c);
    if(s.events.pending||s.frame.active_views||s.frame.pending_ack||s.frame.active_alarms||s.frame.active_gamma)return leave(p,SSX3_NATIVE_WINDOW_BUSY);
    p->closing=1;
    if(p->events){c=event_error(p,ssx3_host_window_events_destroy(&p->events));if(c)return leave(p,c);}
    if(p->session){c=frame_error(p,ssx3_host_frame_present_destroy(&p->session));if(c)return leave(p,c);}
    pthread_mutex_unlock(&p->lock);pthread_mutex_destroy(&p->lock);free(p);*owner=NULL;return SSX3_NATIVE_WINDOW_OK;
}

ssx3_frame_clock_outcome ssx3_host_native_window_alarm_open(ssx3_host_native_window *p,ssx3_host_clock_alarm **out){
 enum ssx3_native_window_code c=enter(p);ssx3_frame_clock_outcome r={0};
 if(c){r.code=c==SSX3_NATIVE_WINDOW_THREAD?SSX3_FRAME_CLOCK_THREAD:c==SSX3_NATIVE_WINDOW_BUSY?SSX3_FRAME_CLOCK_BUSY:SSX3_FRAME_CLOCK_ARGUMENT;return r;}
 if(p->closing||!p->session)r.code=SSX3_FRAME_CLOCK_STATE;
 else if(!destination(p,out,sizeof *out))r.code=SSX3_FRAME_CLOCK_ARGUMENT;
 else r=ssx3_host_frame_present_alarm_open(p->session,out);
 (void)leave(p,SSX3_NATIVE_WINDOW_OK);return r;
}

/* Proposed X06 typed native-window pin. MAIN serializes acquisition/release
 * with all SDK/source/borrowers; validate is cached and PURE across actors. */
static ssx3_input_window_outcome input_result(ssx3_input_window_code c,uint32_t lower){return(ssx3_input_window_outcome){.code=c,.lower_code=lower};}
static int input_validate(void *opaque,const ssx3_input_window_parent_view *v){
 ssx3_host_native_window *p=opaque;
 return p&&p->owner&&*p->owner==p&&!p->closing&&!p->needs_rebind&&p->session&&p->events&&v&&v==p->input_slot&&v->value==&p->input_value&&v->generation==p->generation&&v->lease==p->input_lease&&p->input_value.owner==p&&p->input_value.original_owner_slot==p->owner&&p->input_value.session_owner==p->session&&p->input_value.original_session_slot==&p->session&&p->input_value.event_owner==p->events&&p->input_value.original_event_slot==&p->events;
}
static ssx3_input_window_outcome input_retain(void *opaque,ssx3_input_window_parent_view *v){
 ssx3_host_native_window *p=opaque;enum ssx3_native_window_code c=enter(p);
 if(c)return input_result(c==SSX3_NATIVE_WINDOW_THREAD?SSX3_INPUT_WINDOW_THREAD:c==SSX3_NATIVE_WINDOW_BUSY?SSX3_INPUT_WINDOW_BUSY:SSX3_INPUT_WINDOW_SOURCE,c);
 if(!destination(p,v,sizeof*v)||v->value||v->generation||v->lease){leave(p,0);return input_result(SSX3_INPUT_WINDOW_ARGUMENT,0);}
 if(p->input_slot||p->input_lease==UINT64_MAX){leave(p,0);return input_result(SSX3_INPUT_WINDOW_BUSY,0);}
 c=active(p);if(!c)c=rebind(p);struct ssx3_native_window_state state={0};if(!c)c=states(p,&state);
 if(c||state.events.pending||state.needs_rebind||!state.frame.window_id||state.frame.window_id!=state.events.window_id||state.frame.owner_generation!=state.events.session_generation){leave(p,0);return input_result(SSX3_INPUT_WINDOW_SOURCE,c);}
 SDL_Window *w=SDL_GetWindowFromID(state.frame.window_id);
 if(!w||SDL_GetWindowID(w)!=state.frame.window_id){leave(p,0);return input_result(SSX3_INPUT_WINDOW_NATIVE,0);}
 p->input_value=(ssx3_input_window_parent_value){.owner=p,.original_owner_slot=p->owner,.session_owner=p->session,.original_session_slot=&p->session,.event_owner=p->events,.original_event_slot=&p->events,.sdl_window=w,.generation=p->generation,.session_generation=state.frame.owner_generation,.binding_generation=state.events.binding_generation,.window_id=state.frame.window_id};
 p->input_lease++;p->input_slot=v;*v=(ssx3_input_window_parent_view){&p->input_value,p->generation,p->input_lease};leave(p,0);return input_result(0,0);
}
static ssx3_input_window_outcome input_release(void *opaque,ssx3_input_window_parent_view *v){
 ssx3_host_native_window *p=opaque;enum ssx3_native_window_code c=enter(p);
 if(c)return input_result(c==SSX3_NATIVE_WINDOW_THREAD?SSX3_INPUT_WINDOW_THREAD:c==SSX3_NATIVE_WINDOW_BUSY?SSX3_INPUT_WINDOW_BUSY:SSX3_INPUT_WINDOW_SOURCE,c);
 if(!input_validate(p,v)){leave(p,0);return input_result(SSX3_INPUT_WINDOW_SOURCE,0);}
 memset(v,0,sizeof*v);p->input_slot=NULL;memset(&p->input_value,0,sizeof p->input_value);leave(p,0);
 ssx3_input_window_outcome r=input_result(0,0);r.consumed=1;return r;
}
ssx3_input_window_outcome ssx3_host_native_window_input_parent(ssx3_host_native_window *p,ssx3_input_window_parent_callbacks *out){
 enum ssx3_native_window_code c=enter(p);if(c)return input_result(c==SSX3_NATIVE_WINDOW_THREAD?SSX3_INPUT_WINDOW_THREAD:c==SSX3_NATIVE_WINDOW_BUSY?SSX3_INPUT_WINDOW_BUSY:SSX3_INPUT_WINDOW_SOURCE,c);
 if(!destination(p,out,sizeof*out)||active(p)){leave(p,0);return input_result(SSX3_INPUT_WINDOW_STATE,0);}
 *out=(ssx3_input_window_parent_callbacks){input_retain,input_validate,input_release,p};leave(p,0);return input_result(0,0);
}
int ssx3_host_native_window_input_borrowed(const ssx3_host_native_window *p){return p&&p->input_slot!=NULL;}

enum ssx3_native_window_code ssx3_host_native_window_gamma_install(
 ssx3_host_native_window *p,const unsigned char b[768],struct ssx3_frame_gamma_receipt *r){
 enum ssx3_native_window_code c=enter(p);if(c)return c;
 if(!destination(p,r,sizeof *r))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
 c=active(p);if(c)return leave(p,c);
 if(p->needs_rebind)return leave(p,SSX3_NATIVE_WINDOW_STATE);
 return leave(p,frame_error(p,ssx3_host_frame_present_gamma_install(p->session,b,r)));
}
int ssx3_host_native_window_gamma_current(const ssx3_host_native_window *p,
 const struct ssx3_frame_gamma_receipt *r){
 return p&&p->owner&&*p->owner==p&&p->session&&!p->needs_rebind&&
  ssx3_host_frame_present_gamma_current(p->session,r);
}
enum ssx3_native_window_code ssx3_host_native_window_gamma_release(
 ssx3_host_native_window *p,struct ssx3_frame_gamma_receipt *r){
 enum ssx3_native_window_code c=enter(p);if(c)return c;
 if(!p->session)return leave(p,SSX3_NATIVE_WINDOW_STATE);
 return leave(p,frame_error(p,ssx3_host_frame_present_gamma_release(p->session,r)));
}

enum ssx3_native_window_code ssx3_host_native_window_gamma_runtime(
 ssx3_host_native_window *p,const unsigned char b[768],unsigned apply,unsigned *matches){
 enum ssx3_native_window_code c=enter(p);if(c)return c;
 c=active(p);if(c||p->needs_rebind)return leave(p,c?c:SSX3_NATIVE_WINDOW_STATE);
 return leave(p,frame_error(p,ssx3_host_frame_present_gamma_runtime(p->session,b,apply,matches)));
}

struct ssx3_vk_context *ssx3_host_native_window_shared_context(ssx3_host_native_window *p)
{
 if(!p||!pthread_equal(p->thread,pthread_self())||p->closing||!p->session)return NULL;
 return ssx3_host_frame_present_shared_context(p->session);
}

enum ssx3_native_window_code ssx3_host_native_window_display_enable(ssx3_host_native_window *p){
 enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
 return leave(p,frame_error(p,ssx3_host_frame_present_display_enable(p->session)));
}
enum ssx3_native_window_code ssx3_host_native_window_display_pump(ssx3_host_native_window *p){
 enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
 return leave(p,frame_error(p,ssx3_host_frame_present_display_pump(p->session)));
}

enum ssx3_native_window_code ssx3_host_native_window_display_drain(ssx3_host_native_window *p){
 enum ssx3_native_window_code c=enter(p);if(c)return c;c=active(p);if(c)return leave(p,c);
 return leave(p,frame_error(p,ssx3_host_frame_present_display_drain(p->session)));
}

enum ssx3_native_window_code ssx3_host_native_window_display_stop(ssx3_host_native_window *p){
 enum ssx3_native_window_code c=enter(p);if(c)return c;if(!p->session)return leave(p,SSX3_NATIVE_WINDOW_STATE);
 return leave(p,frame_error(p,ssx3_host_frame_present_display_stop(p->session)));
}

enum ssx3_native_window_code ssx3_host_native_window_display_command_owned(ssx3_host_native_window *p,unsigned *out){
 enum ssx3_native_window_code c=enter(p);if(c)return c;if(!p->session)return leave(p,SSX3_NATIVE_WINDOW_STATE);
 if(!destination(p,out,sizeof *out))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
 return leave(p,frame_error(p,ssx3_host_frame_present_display_command_owned(p->session,out)));
}

enum ssx3_native_window_code ssx3_host_native_window_gamma_finish_stopped(ssx3_host_native_window *p,const unsigned char bytes[768],unsigned *matches){
 enum ssx3_native_window_code c=enter(p);if(c)return c;
 if(!p->session||!destination(p,matches,sizeof *matches))return leave(p,SSX3_NATIVE_WINDOW_ARGUMENT);
 return leave(p,frame_error(p,ssx3_host_frame_present_gamma_finish_stopped(p->session,bytes,matches)));
}

int ssx3_host_native_window_video_capabilities(ssx3_host_native_window *p,struct ssx3_host_video_capabilities *out)
{
 enum ssx3_native_window_code c=enter(p);
 if(c)return c==SSX3_NATIVE_WINDOW_THREAD?EPERM:c==SSX3_NATIVE_WINDOW_BUSY?EBUSY:EINVAL;
 int e=p->closing||!p->session?EBUSY:ssx3_host_frame_present_video_capabilities(p->session,out);
 pthread_mutex_unlock(&p->lock);return e;
}

int ssx3_host_native_window_video_observe(ssx3_host_native_window *p,struct ssx3_host_video_observation *out)
{
 enum ssx3_native_window_code c=enter(p);if(c)return c==SSX3_NATIVE_WINDOW_THREAD?EPERM:c==SSX3_NATIVE_WINDOW_BUSY?EAGAIN:EINVAL;
 if(!destination(p,out,sizeof *out)){pthread_mutex_unlock(&p->lock);return EINVAL;}
 int e=p->session?ssx3_host_frame_present_video_observe(p->session,out):ENODEV;
 if(!e&&(p->closing))out->closing=1;
 pthread_mutex_unlock(&p->lock);return e;
}
int ssx3_host_native_window_video_apply(ssx3_host_native_window *p,const struct ssx3_host_video_preferences *request,unsigned *restored)
{
 enum ssx3_native_window_code c=enter(p);if(c)return c==SSX3_NATIVE_WINDOW_THREAD?EPERM:c==SSX3_NATIVE_WINDOW_BUSY?EAGAIN:EINVAL;
 if(!request||!destination(p,restored,sizeof *restored)){pthread_mutex_unlock(&p->lock);return EINVAL;}
 *restored=0;
 if(p->closing||!p->session||!p->events){pthread_mutex_unlock(&p->lock);return ECANCELED;}
 if(p->input_slot){pthread_mutex_unlock(&p->lock);return EAGAIN;}
 c=rebind(p);struct ssx3_native_window_state state={0};if(!c)c=states(p,&state);
 if(c){pthread_mutex_unlock(&p->lock);return c==SSX3_NATIVE_WINDOW_BUSY?EAGAIN:EIO;}
 if((state.events.pending&&(!state.frame.resize_pending||state.frame.resize_observed))||state.frame.active_views||state.frame.candidate||state.frame.pending_ack){pthread_mutex_unlock(&p->lock);return EAGAIN;}
 if(state.events.close_requested){pthread_mutex_unlock(&p->lock);return ECANCELED;}
 int e=ssx3_host_frame_present_video_apply(p->session,request,restored);
 if(!e){p->needs_rebind=1;c=rebind(p);if(c)e=c==SSX3_NATIVE_WINDOW_BUSY?EAGAIN:EIO;}
 pthread_mutex_unlock(&p->lock);return e;
}

int ssx3_host_native_window_source_quiesce(ssx3_host_native_window *p)
{
 enum ssx3_native_window_code c=enter(p);if(c)return c==SSX3_NATIVE_WINDOW_BUSY?EAGAIN:EINVAL;
 int e=p->closing?ECANCELED:p->input_slot?EAGAIN:p->session?ssx3_host_frame_present_source_quiesce(p->session):ENODEV;
 pthread_mutex_unlock(&p->lock);return e;
}
int ssx3_host_native_window_source_extent(ssx3_host_native_window *p,uint32_t w,uint32_t h)
{return ssx3_host_native_window_source_configuration(p,w,h,1,1);}
int ssx3_host_native_window_source_configuration(ssx3_host_native_window *p,uint32_t w,uint32_t h,unsigned scale,unsigned samples)
{
 enum ssx3_native_window_code c=enter(p);if(c)return c==SSX3_NATIVE_WINDOW_BUSY?EAGAIN:EINVAL;
 int e=p->closing?ECANCELED:p->input_slot?EAGAIN:p->session?ssx3_host_frame_present_source_configuration(p->session,w,h,scale,samples):ENODEV;
 pthread_mutex_unlock(&p->lock);return e;
}
