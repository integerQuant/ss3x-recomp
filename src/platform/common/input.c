#include "platform/common/input.h"
#include <stdatomic.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    void *device;
    uint64_t token;
    ssx3_host_input_selection selected;
    ssx3_host_input_report report;
    unsigned used, retiring, cache_valid, stop_done, drain_done;
} input_slot;

struct ssx3_host_input {
    atomic_flag guard;
    ssx3_host_input_callbacks callbacks;
    input_slot *slots;
    uint32_t capacity, focused;
    uint64_t next_token;
    /* Last focus-withdrawal cleanup succeeded; authorized background work
     * separately dirties each slot and must be retired on close. */
    unsigned focus_clean;
    ssx3_host_input_phase phase;
    ssx3_host_input_code last_cleanup_error;
};

static int enter(ssx3_host_input *m) {
    return !atomic_flag_test_and_set_explicit(&m->guard, memory_order_acquire);
}
static ssx3_host_input_code leave(ssx3_host_input *m, ssx3_host_input_code code) {
    atomic_flag_clear_explicit(&m->guard, memory_order_release);
    return code;
}
static int selection_valid(const ssx3_host_input_selection *s) {
    return s && s->id && (s->kind == SSX3_HOST_INPUT_PHYSICAL
                         || s->kind == SSX3_HOST_INPUT_VIRTUAL);
}
static int same_identity(const ssx3_host_input_selection *a,
                         const ssx3_host_input_selection *b) {
    return a->kind == b->kind && a->id == b->id;
}
static input_slot *lookup(ssx3_host_input *m, uint64_t token) {
    uint32_t i;
    for (i = 0; i < m->capacity; ++i)
        if (m->slots[i].used && m->slots[i].token == token) return &m->slots[i];
    return NULL;
}
static ssx3_host_input_code usable(ssx3_host_input *m, input_slot *s) {
    if (m->phase != SSX3_HOST_INPUT_RUNNING) return SSX3_HOST_INPUT_STOPPED;
    if (!s) return SSX3_HOST_INPUT_INVALID;
    if (s->retiring) return SSX3_HOST_INPUT_RETIRING;
    if (!m->focused) return SSX3_HOST_INPUT_UNFOCUSED;
    return SSX3_HOST_INPUT_OK;
}
static ssx3_host_input_code quiesce(ssx3_host_input *m, input_slot *s) {
    ssx3_host_input_code result;
    if (!s->stop_done) {
        result = m->callbacks.stop_motors(m->callbacks.opaque, s->device);
        if (result != SSX3_HOST_INPUT_OK &&
            !(s->retiring && result == SSX3_HOST_INPUT_OUTPUT_LOST)) return result;
        s->stop_done = 1;
    }
    if (!s->drain_done) {
        result = m->callbacks.drain(m->callbacks.opaque, s->device);
        if (result != SSX3_HOST_INPUT_OK) return result;
        s->drain_done = 1;
    }
    return SSX3_HOST_INPUT_OK;
}
static ssx3_host_input_code retire(ssx3_host_input *m, input_slot *s) {
    ssx3_host_input_code result;
    s->retiring = 1;
    s->cache_valid = 0;
    result = quiesce(m, s);
    m->last_cleanup_error = result;
    if (result != SSX3_HOST_INPUT_OK) {
        return result;
    }
    m->callbacks.close(m->callbacks.opaque, s->device);
    memset(s, 0, sizeof(*s));
    return SSX3_HOST_INPUT_OK;
}
static ssx3_host_input_code validate_sample(ssx3_host_input *m, input_slot *s,
                                           const ssx3_host_input_sample *sample) {
    uint32_t i, count;
    uint64_t mask;
    const ssx3_host_input_capabilities *caps = &sample->capabilities;
    if (sample->present > 1 || !same_identity(&s->selected, &sample->identity))
        return SSX3_HOST_INPUT_INVALID;
    if (!sample->present) return SSX3_HOST_INPUT_DISCONNECTED;
    if (caps->axes > SSX3_HOST_INPUT_MAX_AXES
        || caps->buttons > 64u * SSX3_HOST_INPUT_BUTTON_WORDS
        || caps->motors > SSX3_HOST_INPUT_MAX_MOTORS
        || (caps->motors && !m->callbacks.rumble))
        return SSX3_HOST_INPUT_INVALID;
    for (i = caps->axes; i < SSX3_HOST_INPUT_MAX_AXES; ++i)
        if (sample->state.axes[i]) return SSX3_HOST_INPUT_INVALID;
    for (i = 0; i < SSX3_HOST_INPUT_BUTTON_WORDS; ++i) {
        count = caps->buttons > i * 64u ? caps->buttons - i * 64u : 0;
        mask = count >= 64u ? UINT64_MAX : count ? (UINT64_C(1) << count) - 1 : 0;
        if (sample->state.buttons[i] & ~mask) return SSX3_HOST_INPUT_INVALID;
    }
    return SSX3_HOST_INPUT_OK;
}
static int changed(input_slot *s, const ssx3_host_input_sample *sample) {
    const ssx3_host_input_capabilities *a = &s->report.capabilities, *b = &sample->capabilities;
    return !s->cache_valid || a->axes != b->axes || a->buttons != b->buttons
        || a->motors != b->motors
        || memcmp(s->report.state.axes, sample->state.axes, sizeof(sample->state.axes))
        || memcmp(s->report.state.buttons, sample->state.buttons, sizeof(sample->state.buttons));
}
static ssx3_host_input_code publish(input_slot *s, const ssx3_host_input_sample *sample) {
    uint64_t packet = s->report.packet;
    if (changed(s, sample)) {
        if (packet == UINT64_MAX) return SSX3_HOST_INPUT_EXHAUSTED;
        ++packet;
    }
    s->report.identity = sample->identity;
    s->report.capabilities = sample->capabilities;
    s->report.state = sample->state;
    s->report.packet = packet;
    s->cache_valid = 1;
    return SSX3_HOST_INPUT_OK;
}

ssx3_host_input_code ssx3_host_input_init(ssx3_host_input **out,
    const ssx3_host_input_config *config, const ssx3_host_input_callbacks *callbacks) {
    ssx3_host_input *m;
    ssx3_host_input_code result;
    if (!out || *out || !config || !callbacks || !config->max_devices
        || config->max_devices > SSX3_HOST_INPUT_MAX_DEVICES
        || config->initially_focused > 1 || !callbacks->initialize
        || !callbacks->shutdown || !callbacks->open || !callbacks->snapshot
        || !callbacks->stop_motors || !callbacks->drain || !callbacks->close)
        return SSX3_HOST_INPUT_INVALID;
    m = malloc(sizeof(*m));
    if (!m) return SSX3_HOST_INPUT_NO_MEMORY;
    *m = (ssx3_host_input){ .guard = ATOMIC_FLAG_INIT };
    m->slots = calloc(config->max_devices, sizeof(*m->slots));
    if (!m->slots) { free(m); return SSX3_HOST_INPUT_NO_MEMORY; }
    m->callbacks = *callbacks;
    m->capacity = config->max_devices;
    m->focused = config->initially_focused;
    m->focus_clean = 1;
    m->next_token = 1;
    m->phase = SSX3_HOST_INPUT_RUNNING;
    result = callbacks->initialize(callbacks->opaque);
    if (result != SSX3_HOST_INPUT_OK) { free(m->slots); free(m); return result; }
    *out = m;
    return SSX3_HOST_INPUT_OK;
}

static ssx3_host_input_code open_selected(ssx3_host_input *m,
    const ssx3_host_input_selection *selection, uint64_t *token, int unarmed, ssx3_host_input_retirement *retirement) {
    uint32_t i;
    input_slot *s = NULL;
    void *device = NULL;
    ssx3_host_input_sample sample = {0};
    ssx3_host_input_code result;
    if (retirement) *retirement = (ssx3_host_input_retirement){0};
    if (!m || !token || !selection_valid(selection)) return SSX3_HOST_INPUT_INVALID;
    if (!enter(m)) return SSX3_HOST_INPUT_BUSY;
    if (m->phase != SSX3_HOST_INPUT_RUNNING) return leave(m, SSX3_HOST_INPUT_STOPPED);
    if (!m->focused && !unarmed) return leave(m, SSX3_HOST_INPUT_UNFOCUSED);
    if (!m->focused && !m->focus_clean) return leave(m, SSX3_HOST_INPUT_NOT_READY);
    for (i = 0; i < m->capacity; ++i) {
        if (m->slots[i].used && same_identity(selection, &m->slots[i].selected))
            return leave(m, SSX3_HOST_INPUT_BUSY);
        if (!m->slots[i].used && !s) s = &m->slots[i];
    }
    if (!s || !m->next_token) return leave(m, SSX3_HOST_INPUT_EXHAUSTED);
    result = m->callbacks.open(m->callbacks.opaque, selection, &device);
    if (result != SSX3_HOST_INPUT_OK && !device) return leave(m, result);
    if (!device) return leave(m, SSX3_HOST_INPUT_INVALID);
    s->used = 1;
    s->device = device;
    s->selected = *selection;
    s->token = m->next_token;
    m->next_token = m->next_token == UINT64_MAX ? 0 : m->next_token + 1;
    /* Even a violating backend's failure-with-device cannot leak ownership. */
    /* Even before focus, establish real quiescence before publishing a token. */
    if (result == SSX3_HOST_INPUT_OK && !m->focused){result = quiesce(m, s);if(retirement){retirement->cleanup_attempted=1;retirement->cleanup=result;}}
    if (result == SSX3_HOST_INPUT_OK && m->focused) {
        result = m->callbacks.snapshot(m->callbacks.opaque, device, &sample);
        if (result == SSX3_HOST_INPUT_OK) result = validate_sample(m, s, &sample);
        if (result == SSX3_HOST_INPUT_OK) result = publish(s, &sample);
    }
    if (result != SSX3_HOST_INPUT_OK) {
        ssx3_host_input_code cleanup = retire(m, s);
        if(retirement){retirement->attempted=1;retirement->consumed=cleanup==SSX3_HOST_INPUT_OK;if(!retirement->cleanup_attempted||retirement->cleanup==SSX3_HOST_INPUT_OK)retirement->cleanup=cleanup;retirement->cleanup_attempted=1;if(!retirement->consumed)*token=s->token;}
        /* A retained, unquiesced device must prevent focus rearming. */
        if (!m->focused && cleanup != SSX3_HOST_INPUT_OK) m->focus_clean = 0;
        return leave(m, result);
    }
    *token = s->token;
    return leave(m, SSX3_HOST_INPUT_OK);
}

ssx3_host_input_code ssx3_host_input_open(ssx3_host_input *m,
    const ssx3_host_input_selection *selection, uint64_t *token) {
    return open_selected(m, selection, token, 0, NULL);
}

/* Acquire the selected device without sampling until real focus exists. */
ssx3_host_input_code ssx3_host_input_open_unarmed(ssx3_host_input *m,
    const ssx3_host_input_selection *selection, uint64_t *token) {
    return open_selected(m, selection, token, 1, NULL);
}

ssx3_host_input_code ssx3_host_input_open_unarmed_retirement(ssx3_host_input *m,const ssx3_host_input_selection *selection,uint64_t *token,ssx3_host_input_retirement *retirement){
    if(!retirement)return SSX3_HOST_INPUT_INVALID;
    return open_selected(m,selection,token,1,retirement);
}

static ssx3_host_input_code poll_actual(ssx3_host_input *m, uint64_t token,
    ssx3_host_input_report *out, int background, ssx3_host_input_retirement *retirement) {
    input_slot *s;
    ssx3_host_input_sample sample = {0};
    ssx3_host_input_code result;
    if (retirement) *retirement = (ssx3_host_input_retirement){0};
    if (!m || !token || !out) return SSX3_HOST_INPUT_INVALID;
    if (!enter(m)) return SSX3_HOST_INPUT_BUSY;
    s = lookup(m, token);
    result = usable(m, s);
    if (result == SSX3_HOST_INPUT_UNFOCUSED && background && m->focus_clean)
        result = SSX3_HOST_INPUT_OK;
    if (result != SSX3_HOST_INPUT_OK) return leave(m, result);
    int background_active=background&&!m->focused;
    if(background_active)s->stop_done=s->drain_done=0;
    result = m->callbacks.snapshot(m->callbacks.opaque, s->device, &sample);
    if (result == SSX3_HOST_INPUT_OK) result = validate_sample(m, s, &sample);
    if (result == SSX3_HOST_INPUT_OK) result = publish(s, &sample);
    if (result != SSX3_HOST_INPUT_OK) {
        s->cache_valid = 0;
        if (result == SSX3_HOST_INPUT_DISCONNECTED) {
            ssx3_host_input_code cleanup=retire(m,s);
            if(retirement){retirement->attempted=1;retirement->cleanup_attempted=1;retirement->consumed=cleanup==SSX3_HOST_INPUT_OK;retirement->cleanup=cleanup;}
            if(background_active&&cleanup!=SSX3_HOST_INPUT_OK)m->focus_clean=0;
        } else if(background_active) {
            ssx3_host_input_code cleanup=quiesce(m,s);
            if(retirement){retirement->cleanup_attempted=1;retirement->cleanup=cleanup;}
            m->last_cleanup_error=cleanup;m->focus_clean=cleanup==SSX3_HOST_INPUT_OK;
        }
        return leave(m, result);
    }
    *out = s->report;
    return leave(m, SSX3_HOST_INPUT_OK);
}

ssx3_host_input_code ssx3_host_input_poll(ssx3_host_input *m,uint64_t token,ssx3_host_input_report *out){
    return poll_actual(m,token,out,0,NULL);
}
/* Only the runtime SDL controller owner may opt into background snapshots.
 * This neither asserts focus nor enables actuators; the caller establishes
 * that SDL background events are genuinely enabled. */
ssx3_host_input_code ssx3_host_input_poll_background_controller(ssx3_host_input *m,uint64_t token,ssx3_host_input_report *out){
    return poll_actual(m,token,out,1,NULL);
}

ssx3_host_input_code ssx3_host_input_poll_retirement(ssx3_host_input *m,uint64_t token,ssx3_host_input_report *out,int background,ssx3_host_input_retirement *retirement){
    if(!retirement)return SSX3_HOST_INPUT_INVALID;
    *retirement=(ssx3_host_input_retirement){0};
    if(background!=0&&background!=1)return SSX3_HOST_INPUT_INVALID;
    return poll_actual(m,token,out,background,retirement);
}

ssx3_host_input_code ssx3_host_input_read(ssx3_host_input *m, uint64_t token,
    ssx3_host_input_report *out) {
    input_slot *s;
    ssx3_host_input_code result;
    if (!m || !token || !out) return SSX3_HOST_INPUT_INVALID;
    if (!enter(m)) return SSX3_HOST_INPUT_BUSY;
    s = lookup(m, token);
    result = usable(m, s);
    if (result == SSX3_HOST_INPUT_OK && !s->cache_valid) result = SSX3_HOST_INPUT_NOT_READY;
    if (result == SSX3_HOST_INPUT_OK) *out = s->report;
    return leave(m, result);
}
ssx3_host_input_code ssx3_host_input_get_state(ssx3_host_input *m, uint64_t token,
    ssx3_host_input_state *out, uint64_t *packet) {
    ssx3_host_input_report report;
    ssx3_host_input_code result;
    if (!out || !packet) return SSX3_HOST_INPUT_INVALID;
    result = ssx3_host_input_read(m, token, &report);
    if (result == SSX3_HOST_INPUT_OK) { *out = report.state; *packet = report.packet; }
    return result;
}
ssx3_host_input_code ssx3_host_input_get_capabilities(ssx3_host_input *m, uint64_t token,
    ssx3_host_input_capabilities *out) {
    ssx3_host_input_report report;
    ssx3_host_input_code result;
    if (!out) return SSX3_HOST_INPUT_INVALID;
    result = ssx3_host_input_read(m, token, &report);
    if (result == SSX3_HOST_INPUT_OK) *out = report.capabilities;
    return result;
}
ssx3_host_input_code ssx3_host_input_reset_motors(ssx3_host_input *m,uint64_t token){
    if(!m||!token)return SSX3_HOST_INPUT_INVALID;
    if(!enter(m))return SSX3_HOST_INPUT_BUSY;
    input_slot *s=lookup(m,token);ssx3_host_input_code result=usable(m,s);
    if(result!=SSX3_HOST_INPUT_OK)return leave(m,result);
    if(!s->cache_valid)return leave(m,SSX3_HOST_INPUT_NOT_READY);
    /* The reset itself must run both callbacks; stale clean bits do not count. */
    s->stop_done=s->drain_done=0;result=quiesce(m,s);m->last_cleanup_error=result;
    if(result!=SSX3_HOST_INPUT_OK){s->cache_valid=0;m->focused=0;m->focus_clean=0;}
    else {s->cache_valid=0;s->stop_done=s->drain_done=0;} /* require real next poll */
    return leave(m,result);
}
static ssx3_host_input_code rumble_actual(ssx3_host_input *m, uint64_t token,
    const ssx3_host_input_rumble *request, int background, ssx3_host_input_retirement *retirement) {
    input_slot *s;
    uint32_t i;
    ssx3_host_input_code result;
    if (retirement) *retirement = (ssx3_host_input_retirement){0};
    if (!m || !token || !request) return SSX3_HOST_INPUT_INVALID;
    if (!enter(m)) return SSX3_HOST_INPUT_BUSY;
    s = lookup(m, token);
    result = usable(m, s);
    if (result == SSX3_HOST_INPUT_UNFOCUSED && background && m->focus_clean)
        result = SSX3_HOST_INPUT_OK;
    if (result != SSX3_HOST_INPUT_OK) return leave(m, result);
    if (!s->cache_valid) return leave(m, SSX3_HOST_INPUT_NOT_READY);
    if (!s->report.capabilities.motors || !m->callbacks.rumble)
        return leave(m, SSX3_HOST_INPUT_UNAVAILABLE);
    for (i = s->report.capabilities.motors; i < SSX3_HOST_INPUT_MAX_MOTORS; ++i)
        if (request->motors[i]) return leave(m, SSX3_HOST_INPUT_INVALID);
    int background_active=background&&!m->focused;
    if(background_active)s->stop_done=s->drain_done=0; /* partial effects require real cleanup */
    result = m->callbacks.rumble(m->callbacks.opaque, s->device, request);
    if (result != SSX3_HOST_INPUT_OK) {
        s->cache_valid = 0;
        if (result == SSX3_HOST_INPUT_DISCONNECTED) {
            ssx3_host_input_code cleanup=retire(m,s);
            if(retirement){retirement->attempted=1;retirement->cleanup_attempted=1;retirement->consumed=cleanup==SSX3_HOST_INPUT_OK;retirement->cleanup=cleanup;}
            if(background_active&&cleanup!=SSX3_HOST_INPUT_OK)m->focus_clean=0;
        } else if(background_active) {
            ssx3_host_input_code cleanup=quiesce(m,s);
            if(retirement){retirement->cleanup_attempted=1;retirement->cleanup=cleanup;}
            m->last_cleanup_error=cleanup;m->focus_clean=cleanup==SSX3_HOST_INPUT_OK;
        }
    }
    return leave(m, result);
}

ssx3_host_input_code ssx3_host_input_set_rumble(ssx3_host_input *m,uint64_t token,const ssx3_host_input_rumble *request){
    return rumble_actual(m,token,request,0,NULL);
}
/* Runtime SDL controller owner only; this issues the real backend request.
 * Close or a subsequent focus-loss transition still quiesces the device. */
ssx3_host_input_code ssx3_host_input_rumble_background_controller(ssx3_host_input *m,uint64_t token,const ssx3_host_input_rumble *request){
    return rumble_actual(m,token,request,1,NULL);
}

ssx3_host_input_code ssx3_host_input_rumble_retirement(ssx3_host_input *m,uint64_t token,const ssx3_host_input_rumble *request,int background,ssx3_host_input_retirement *retirement){
    if(!retirement)return SSX3_HOST_INPUT_INVALID;
    *retirement=(ssx3_host_input_retirement){0};
    if(background!=0&&background!=1)return SSX3_HOST_INPUT_INVALID;
    return rumble_actual(m,token,request,background,retirement);
}
ssx3_host_input_code ssx3_host_input_set_focus(ssx3_host_input *m, uint32_t focused) {
    uint32_t i;
    ssx3_host_input_code first = SSX3_HOST_INPUT_OK, result;
    if (!m || focused > 1) return SSX3_HOST_INPUT_INVALID;
    if (!enter(m)) return SSX3_HOST_INPUT_BUSY;
    if (m->phase != SSX3_HOST_INPUT_RUNNING) return leave(m, SSX3_HOST_INPUT_STOPPED);
    if (focused) {
        if (!m->focus_clean) return leave(m, SSX3_HOST_INPUT_NOT_READY);
        if (!m->focused)
            for (i = 0; i < m->capacity; ++i)
                if (m->slots[i].used && !m->slots[i].retiring) {
                    m->slots[i].stop_done = m->slots[i].drain_done = 0;
                    m->slots[i].cache_valid = 0;
                }
        m->focused = 1;
        return leave(m, SSX3_HOST_INPUT_OK);
    }
    if (!m->focused && m->focus_clean) return leave(m, SSX3_HOST_INPUT_OK);
    m->focused = 0;
    m->focus_clean = 0;
    for (i = 0; i < m->capacity; ++i) {
        if (!m->slots[i].used) continue;
        m->slots[i].cache_valid = 0;
        result = quiesce(m, &m->slots[i]);
        if (first == SSX3_HOST_INPUT_OK && result != SSX3_HOST_INPUT_OK) first = result;
    }
    m->last_cleanup_error = first;
    if (first == SSX3_HOST_INPUT_OK) m->focus_clean = 1;
    return leave(m, first);
}
ssx3_host_input_code ssx3_host_input_close(ssx3_host_input *m, uint64_t token) {
    input_slot *s;
    ssx3_host_input_code result;
    if (!m || !token) return SSX3_HOST_INPUT_INVALID;
    if (!enter(m)) return SSX3_HOST_INPUT_BUSY;
    s = lookup(m, token);
    if (!s) return leave(m, SSX3_HOST_INPUT_INVALID);
    result = retire(m, s);
    return leave(m, result);
}
static ssx3_host_input_code stop_locked(ssx3_host_input *m) {
    uint32_t i;
    ssx3_host_input_code first = SSX3_HOST_INPUT_OK, result;
    if (m->phase == SSX3_HOST_INPUT_DRAINED || m->phase == SSX3_HOST_INPUT_CLOSED)
        return SSX3_HOST_INPUT_OK;
    m->phase = SSX3_HOST_INPUT_STOPPING;
    m->focused = 0;
    for (i = 0; i < m->capacity; ++i) {
        if (!m->slots[i].used) continue;
        result = retire(m, &m->slots[i]);
        if (first == SSX3_HOST_INPUT_OK && result != SSX3_HOST_INPUT_OK) first = result;
    }
    m->last_cleanup_error = first;
    if (first == SSX3_HOST_INPUT_OK) m->phase = SSX3_HOST_INPUT_DRAINED;
    return first;
}
ssx3_host_input_code ssx3_host_input_stop(ssx3_host_input *m) {
    ssx3_host_input_code result;
    if (!m) return SSX3_HOST_INPUT_INVALID;
    if (!enter(m)) return SSX3_HOST_INPUT_BUSY;
    result = stop_locked(m);
    return leave(m, result);
}
ssx3_host_input_code ssx3_host_input_shutdown(ssx3_host_input *m) {
    ssx3_host_input_code result;
    if (!m) return SSX3_HOST_INPUT_INVALID;
    if (!enter(m)) return SSX3_HOST_INPUT_BUSY;
    if (m->phase == SSX3_HOST_INPUT_CLOSED) return leave(m, SSX3_HOST_INPUT_OK);
    result = stop_locked(m);
    if (result != SSX3_HOST_INPUT_OK) return leave(m, result);
    result = m->callbacks.shutdown(m->callbacks.opaque);
    m->last_cleanup_error = result;
    if (result == SSX3_HOST_INPUT_OK) m->phase = SSX3_HOST_INPUT_CLOSED;
    return leave(m, result);
}
ssx3_host_input_code ssx3_host_input_get_health(ssx3_host_input *m,
    ssx3_host_input_health *out) {
    uint32_t i;
    ssx3_host_input_health value = {0};
    if (!m || !out) return SSX3_HOST_INPUT_INVALID;
    if (!enter(m)) return SSX3_HOST_INPUT_BUSY;
    value.phase = m->phase;
    value.focused = m->focused;
    value.last_cleanup_error = m->last_cleanup_error;
    for (i = 0; i < m->capacity; ++i)
        if (m->slots[i].used) {
            if (m->slots[i].retiring) ++value.retiring_devices;
            else ++value.live_devices;
        }
    *out = value;
    return leave(m, SSX3_HOST_INPUT_OK);
}
ssx3_host_input_code ssx3_host_input_destroy(ssx3_host_input **manager) {
    ssx3_host_input_code result;
    ssx3_host_input *m;
    if (!manager) return SSX3_HOST_INPUT_INVALID;
    if (!*manager) return SSX3_HOST_INPUT_OK;
    m = *manager;
    result = ssx3_host_input_shutdown(m);
    if (result != SSX3_HOST_INPUT_OK) return result;
    free(m->slots);
    free(m);
    *manager = NULL;
    return SSX3_HOST_INPUT_OK;
}
