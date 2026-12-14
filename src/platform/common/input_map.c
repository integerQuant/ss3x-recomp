#include "platform/common/input_map.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct ssx3_host_input_map {
    ssx3_host_input_map_config config;
    ssx3_map_action actions[SSX3_HOST_INPUT_MAP_MAX_ACTIONS];
    ssx3_map_binding bindings[SSX3_HOST_INPUT_MAP_MAX_BINDINGS];
    uint32_t action_indices[SSX3_HOST_INPUT_MAP_MAX_BINDINGS];
    uint32_t control_indices[SSX3_HOST_INPUT_MAP_MAX_BINDINGS];
    ssx3_host_input_map_profile profile;
    ssx3_host_input_map_frame frame;
    ssx3_host_input_report last_report;
    uint64_t session, config_generation, last_packet;
    unsigned has_report, require_newer, reevaluate;
};
static ssx3_host_input_map_code diagnose(ssx3_map_diagnostic *out,
    ssx3_host_input_map_code code, uint32_t context, uint32_t index,
    uint32_t other, uint32_t action) {
    ssx3_map_diagnostic value = {code, context, index, other, action};
    if (out) *out = value;
    return code;
}
static int identity_equal(const ssx3_host_input_selection *a, const ssx3_host_input_selection *b) {
    return a->id == b->id && a->kind == b->kind;
}
static int identity_valid(const ssx3_host_input_selection *s) {
    return s->id && (s->kind == SSX3_HOST_INPUT_PHYSICAL || s->kind == SSX3_HOST_INPUT_VIRTUAL);
}
static int caps_equal(const ssx3_host_input_capabilities *a, const ssx3_host_input_capabilities *b) {
    return a->axes == b->axes && a->buttons == b->buttons && a->motors == b->motors;
}
static ssx3_host_input_map_code profile_valid(const ssx3_host_input_map_profile *p) {
    uint32_t i, j;
    if (!p || p->version != SSX3_HOST_INPUT_MAP_VERSION || p->reserved || !p->format
        || !identity_valid(&p->identity) || p->capabilities.axes > SSX3_HOST_INPUT_MAX_AXES
        || p->capabilities.buttons > 64u * SSX3_HOST_INPUT_BUTTON_WORDS
        || p->capabilities.motors > SSX3_HOST_INPUT_MAX_MOTORS) return SSX3_MAP_PROFILE;
    for (i = 0; i < SSX3_HOST_INPUT_MAX_AXES; ++i) {
        if (i >= p->capabilities.axes) { if (p->axis_codes[i]) return SSX3_MAP_PROFILE; continue; }
        if (p->axis_codes[i] < 0) return SSX3_MAP_PROFILE;
        for (j = 0; j < i; ++j) if (p->axis_codes[i] == p->axis_codes[j]) return SSX3_MAP_PROFILE;
    }
    for (i = 0; i < 64u * SSX3_HOST_INPUT_BUTTON_WORDS; ++i) {
        if (i >= p->capabilities.buttons) { if (p->button_codes[i]) return SSX3_MAP_PROFILE; continue; }
        if (p->button_codes[i] < 0) return SSX3_MAP_PROFILE;
        for (j = 0; j < i; ++j) if (p->button_codes[i] == p->button_codes[j]) return SSX3_MAP_PROFILE;
    }
    return SSX3_MAP_OK;
}
static int action_index(const ssx3_host_input_map_config *c, uint32_t id) {
    uint32_t i;
    for (i = 0; i < c->action_count; ++i) if (c->actions[i].id == id) return (int)i;
    return -1;
}
static int control_index(const ssx3_host_input_map_profile *p, const ssx3_map_binding *b) {
    uint32_t i, count = b->kind == SSX3_MAP_BUTTON ? p->capabilities.buttons : p->capabilities.axes;
    const int32_t *codes = b->kind == SSX3_MAP_BUTTON ? p->button_codes : p->axis_codes;
    for (i = 0; i < count; ++i) if (codes[i] == b->control_code) return (int)i;
    return -1;
}
static int same_control(const ssx3_map_binding *a, const ssx3_map_binding *b) {
    return (a->kind == SSX3_MAP_BUTTON) == (b->kind == SSX3_MAP_BUTTON)
        && a->control_code == b->control_code;
}
ssx3_host_input_map_code ssx3_host_input_map_profile_from_sdl(
    const ssx3_host_input_sdl_profile *source, ssx3_host_input_map_profile *out) {
    ssx3_host_input_map_profile p = {0};
    ssx3_host_input_map_code code;
    if (!source || !out) return SSX3_MAP_ARGUMENT;
    if (source->view != SSX3_HOST_INPUT_SDL_JOYSTICK
        && source->view != SSX3_HOST_INPUT_SDL_CONTROLLER) return SSX3_MAP_PROFILE;
    p.version = SSX3_HOST_INPUT_MAP_VERSION;
    p.format = source->view == SSX3_HOST_INPUT_SDL_JOYSTICK
        ? SSX3_HOST_INPUT_MAP_SDL_JOYSTICK : SSX3_HOST_INPUT_MAP_SDL_CONTROLLER;
    p.identity = source->selection;
    p.capabilities = source->capabilities;
    memcpy(p.axis_codes, source->axis_codes, sizeof(p.axis_codes));
    memcpy(p.button_codes, source->button_codes, sizeof(p.button_codes));
    code = profile_valid(&p);
    if (code == SSX3_MAP_OK) *out = p;
    return code;
}
ssx3_host_input_map_code ssx3_host_input_map_validate(const ssx3_host_input_map_config *c,
    const ssx3_host_input_map_profile *p, ssx3_map_diagnostic *diagnostic) {
    uint32_t i, j;
    if (!c) return diagnose(diagnostic, SSX3_MAP_ARGUMENT, 0, 0, 0, 0);
    if (c->version != SSX3_HOST_INPUT_MAP_VERSION || c->reserved)
        return diagnose(diagnostic, SSX3_MAP_VERSION, 0, 0, 0, 0);
    if (profile_valid(p) != SSX3_MAP_OK || c->format != p->format)
        return diagnose(diagnostic, SSX3_MAP_PROFILE, 3, 0, 0, 0);
    if (!c->action_count || c->action_count > SSX3_HOST_INPUT_MAP_MAX_ACTIONS
        || c->binding_count > SSX3_HOST_INPUT_MAP_MAX_BINDINGS || c->allow_shared_controls > 1
        || !c->actions || (c->binding_count && !c->bindings))
        return diagnose(diagnostic, SSX3_MAP_ARGUMENT, 0, 0, 0, 0);
    for (i = 0; i < c->action_count; ++i) {
        const ssx3_map_action *a = &c->actions[i];
        if (!a->id || a->kind < SSX3_MAP_DIGITAL || a->kind > SSX3_MAP_UNIPOLAR
            || (a->combine != SSX3_MAP_SUM_CLAMP && a->combine != SSX3_MAP_MAX_MAGNITUDE)
            || (a->kind == SSX3_MAP_DIGITAL
                ? (!a->press_q16 || a->press_q16 > SSX3_HOST_INPUT_MAP_ONE || a->release_q16 >= a->press_q16)
                : (a->press_q16 || a->release_q16)))
            return diagnose(diagnostic, SSX3_MAP_ARGUMENT, 1, i, i, a->id);
        for (j = 0; j < i; ++j)
            if (a->id == c->actions[j].id)
                return diagnose(diagnostic, SSX3_MAP_CONFLICT, 1, i, j, a->id);
    }
    for (i = 0; i < c->binding_count; ++i) {
        const ssx3_map_binding *b = &c->bindings[i];
        if (b->kind < SSX3_MAP_BUTTON || b->kind > SSX3_MAP_TRIGGER
            || b->invert > 1 || b->control_code < 0
            || (b->polarity != 1 && b->polarity != -1))
            return diagnose(diagnostic, SSX3_MAP_ARGUMENT, 2, i, i, b->action_id);
        if (action_index(c, b->action_id) < 0)
            return diagnose(diagnostic, SSX3_MAP_UNKNOWN_ACTION, 2, i, i, b->action_id);
        if (b->kind != SSX3_MAP_AXIS && b->polarity < 0
            && c->actions[action_index(c, b->action_id)].kind != SSX3_MAP_SIGNED)
            return diagnose(diagnostic, SSX3_MAP_ARGUMENT, 2, i, i, b->action_id);
        if (control_index(p, b) < 0)
            return diagnose(diagnostic, SSX3_MAP_UNKNOWN_CONTROL, 2, i, i, b->action_id);
        if (b->kind == SSX3_MAP_BUTTON) {
            if (b->invert || b->minimum || b->center || b->maximum || b->deadzone_q16 || b->gain_q16)
                return diagnose(diagnostic, SSX3_MAP_ARGUMENT, 2, i, i, b->action_id);
        } else if (b->minimum >= b->maximum || b->deadzone_q16 >= SSX3_HOST_INPUT_MAP_ONE
            || !b->gain_q16 || b->gain_q16 > 16u * SSX3_HOST_INPUT_MAP_ONE
            || (b->kind == SSX3_MAP_AXIS
                ? (b->center <= b->minimum || b->center >= b->maximum) : b->center != 0))
            return diagnose(diagnostic, SSX3_MAP_ARGUMENT, 2, i, i, b->action_id);
        for (j = 0; j < i; ++j)
            if (same_control(b, &c->bindings[j])
                && (!c->allow_shared_controls || b->action_id == c->bindings[j].action_id))
                return diagnose(diagnostic, SSX3_MAP_CONFLICT, 2, i, j, b->action_id);
    }
    return diagnose(diagnostic, SSX3_MAP_OK, 0, 0, 0, 0);
}
static void cache_indices(ssx3_host_input_map *m) {
    uint32_t i;
    for (i = 0; i < m->config.binding_count; ++i) {
        m->action_indices[i] = (uint32_t)action_index(&m->config, m->bindings[i].action_id);
        m->control_indices[i] = (uint32_t)control_index(&m->profile, &m->bindings[i]);
    }
}
static void copy_config(ssx3_host_input_map *m, const ssx3_host_input_map_config *c) {
    m->config = *c;
    memcpy(m->actions, c->actions, (size_t)c->action_count * sizeof(*m->actions));
    if (c->binding_count)
        memcpy(m->bindings, c->bindings, (size_t)c->binding_count * sizeof(*m->bindings));
    m->config.actions = m->actions;
    m->config.bindings = m->bindings;
    cache_indices(m);
}
static void clear_frame(ssx3_host_input_map *m, ssx3_map_phase phase,
                        ssx3_map_clear_reason reason) {
    ssx3_host_input_map_frame value = {0};
    uint32_t i;
    value.session = m->session;
    value.config_generation = m->config_generation;
    value.sequence = m->frame.sequence + 1;
    value.source_packet = m->last_packet;
    value.identity = m->profile.identity;
    value.phase = phase;
    value.clear_reason = reason;
    value.action_count = m->config.action_count;
    for (i = 0; i < value.action_count; ++i) {
        value.values[i].id = m->actions[i].id;
        value.values[i].released = m->frame.values[i].active;
    }
    m->frame = value;
}
ssx3_host_input_map_code ssx3_host_input_map_init(ssx3_host_input_map **out,
    const ssx3_host_input_map_config *c, const ssx3_host_input_map_profile *p, uint64_t session) {
    ssx3_host_input_map *m;
    ssx3_host_input_map_code code;
    if (!out || *out || !session) return SSX3_MAP_ARGUMENT;
    code = ssx3_host_input_map_validate(c, p, NULL);
    if (code != SSX3_MAP_OK) return code;
    m = calloc(1, sizeof(*m));
    if (!m) return SSX3_MAP_NO_MEMORY;
    m->profile = *p;
    m->session = session;
    m->config_generation = 1;
    copy_config(m, c);
    clear_frame(m, SSX3_MAP_ACTIVE, SSX3_MAP_NO_CLEAR);
    *out = m;
    return SSX3_MAP_OK;
}
static int report_valid(const ssx3_host_input_map *m, const ssx3_host_input_report *r) {
    uint32_t i, count;
    uint64_t mask;
    if (!r || !r->packet || !identity_equal(&r->identity, &m->profile.identity)
        || !caps_equal(&r->capabilities, &m->profile.capabilities)) return 0;
    for (i = r->capabilities.axes; i < SSX3_HOST_INPUT_MAX_AXES; ++i)
        if (r->state.axes[i]) return 0;
    for (i = 0; i < SSX3_HOST_INPUT_BUTTON_WORDS; ++i) {
        count = r->capabilities.buttons > i * 64u ? r->capabilities.buttons - i * 64u : 0;
        mask = count >= 64u ? UINT64_MAX : count ? (UINT64_C(1) << count) - 1 : 0;
        if (r->state.buttons[i] & ~mask) return 0;
    }
    return 1;
}
static int report_equal(const ssx3_host_input_report *a, const ssx3_host_input_report *b) {
    return a->packet == b->packet && identity_equal(&a->identity, &b->identity)
        && caps_equal(&a->capabilities, &b->capabilities)
        && !memcmp(a->state.axes, b->state.axes, sizeof(a->state.axes))
        && !memcmp(a->state.buttons, b->state.buttons, sizeof(a->state.buttons));
}
static int32_t binding_value(const ssx3_map_binding *b, uint32_t index,
                             const ssx3_host_input_state *state) {
    int64_t raw, value, magnitude;
    if (b->kind == SSX3_MAP_BUTTON) {
        unsigned pressed = (unsigned)((state->buttons[index / 64u] >> (index % 64u)) & 1u);
        return (int32_t)pressed * SSX3_HOST_INPUT_MAP_ONE * b->polarity;
    }
    raw = state->axes[index];
    if (raw < b->minimum) raw = b->minimum;
    if (raw > b->maximum) raw = b->maximum;
    if (b->kind == SSX3_MAP_TRIGGER)
        value = (raw - b->minimum) * SSX3_HOST_INPUT_MAP_ONE / ((int64_t)b->maximum - b->minimum);
    else if (raw >= b->center)
        value = (raw - b->center) * SSX3_HOST_INPUT_MAP_ONE / ((int64_t)b->maximum - b->center);
    else value = (raw - b->center) * SSX3_HOST_INPUT_MAP_ONE / ((int64_t)b->center - b->minimum);
    if (b->invert) value = b->kind == SSX3_MAP_TRIGGER ? SSX3_HOST_INPUT_MAP_ONE - value : -value;
    magnitude = value < 0 ? -value : value;
    if (magnitude <= b->deadzone_q16) return 0;
    magnitude = (magnitude - b->deadzone_q16) * SSX3_HOST_INPUT_MAP_ONE
                / (SSX3_HOST_INPUT_MAP_ONE - b->deadzone_q16);
    magnitude = magnitude * b->gain_q16 / SSX3_HOST_INPUT_MAP_ONE;
    if (magnitude > SSX3_HOST_INPUT_MAP_ONE) magnitude = SSX3_HOST_INPUT_MAP_ONE;
    return (int32_t)(value < 0 ? -magnitude : magnitude) * b->polarity;
}
ssx3_host_input_map_code ssx3_host_input_map_update(ssx3_host_input_map *m, uint64_t session,
    const ssx3_host_input_report *report, ssx3_host_input_map_frame *out) {
    ssx3_host_input_map_frame value = {0};
    int64_t combined[SSX3_HOST_INPUT_MAP_MAX_ACTIONS] = {0};
    uint32_t i, action;
    if (!m || !out || !report) return SSX3_MAP_ARGUMENT;
    if (session != m->session || !session) return SSX3_MAP_SESSION;
    if (m->frame.phase == SSX3_MAP_DETACHED) return SSX3_MAP_UNBOUND;
    if (m->frame.phase != SSX3_MAP_ACTIVE) return SSX3_MAP_UNFOCUSED;
    if (!report_valid(m, report)) return SSX3_MAP_PROFILE;
    if (report->packet < m->last_packet || (m->require_newer && report->packet <= m->last_packet))
        return SSX3_MAP_STALE;
    if (m->has_report && report->packet == m->last_packet) {
        if (!report_equal(report, &m->last_report)) return SSX3_MAP_STALE;
        if (!m->reevaluate) return SSX3_MAP_UNCHANGED;
    }
    if (m->frame.sequence == UINT64_MAX) return SSX3_MAP_EXHAUSTED;
    for (i = 0; i < m->config.binding_count; ++i) {
        int32_t bound = binding_value(&m->bindings[i], m->control_indices[i], &report->state);
        action = m->action_indices[i];
        if (m->actions[action].kind != SSX3_MAP_SIGNED && bound < 0) bound = 0;
        if (m->actions[action].combine == SSX3_MAP_SUM_CLAMP) combined[action] += bound;
        else {
            int64_t previous = combined[action] < 0 ? -combined[action] : combined[action];
            int64_t next = bound < 0 ? -(int64_t)bound : bound;
            if (next > previous) combined[action] = bound; /* First binding wins exact ties. */
        }
    }
    value.session = m->session;
    value.config_generation = m->config_generation;
    value.sequence = m->frame.sequence + 1;
    value.source_packet = report->packet;
    value.identity = m->profile.identity;
    value.phase = SSX3_MAP_ACTIVE;
    value.action_count = m->config.action_count;
    for (i = 0; i < value.action_count; ++i) {
        ssx3_map_value *v = &value.values[i];
        int64_t result = combined[i];
        unsigned was = m->frame.values[i].active, active;
        if (result > SSX3_HOST_INPUT_MAP_ONE) result = SSX3_HOST_INPUT_MAP_ONE;
        if (result < -SSX3_HOST_INPUT_MAP_ONE) result = -SSX3_HOST_INPUT_MAP_ONE;
        if (m->actions[i].kind != SSX3_MAP_SIGNED && result < 0) result = 0;
        if (m->actions[i].kind == SSX3_MAP_DIGITAL) {
            active = was ? result > m->actions[i].release_q16 : result >= m->actions[i].press_q16;
            result = active ? SSX3_HOST_INPUT_MAP_ONE : 0;
        } else active = result != 0;
        v->id = m->actions[i].id;
        v->value_q16 = (int32_t)result;
        v->active = active;
        v->pressed = active && !was;
        v->released = !active && was;
    }
    m->last_report = *report;
    m->last_packet = report->packet;
    m->has_report = 1;
    m->require_newer = m->reevaluate = 0;
    m->frame = value;
    *out = value;
    return SSX3_MAP_OK;
}
ssx3_host_input_map_code ssx3_host_input_map_export(
    const ssx3_host_input_map *p,ssx3_host_input_map_config *config,
    ssx3_map_action *actions,size_t ac,ssx3_map_binding *bindings,size_t bc) {
    ssx3_host_input_map_config value;
    if (!p || !config || !actions || (p->config.binding_count && !bindings))
        return SSX3_MAP_ARGUMENT;
    if (ac<p->config.action_count || bc<p->config.binding_count) return SSX3_MAP_CAPACITY;
    value=p->config;
    memcpy(actions,p->actions,value.action_count*sizeof(*actions));
    if (value.binding_count) memcpy(bindings,p->bindings,value.binding_count*sizeof(*bindings));
    value.actions=actions;value.bindings=bindings;*config=value;
    return SSX3_MAP_OK;
}
ssx3_host_input_map_code ssx3_host_input_map_read(const ssx3_host_input_map *m,
    ssx3_host_input_map_frame *out) {
    if (!m || !out) return SSX3_MAP_ARGUMENT;
    *out = m->frame;
    return SSX3_MAP_OK;
}
ssx3_host_input_map_code ssx3_host_input_map_clear(ssx3_host_input_map *m, uint64_t session,
    ssx3_map_clear_reason reason, ssx3_host_input_map_frame *out) {
    ssx3_map_phase phase;
    if (!m || !out || reason < SSX3_MAP_FOCUS_LOST || reason > SSX3_MAP_STOPPED)
        return SSX3_MAP_ARGUMENT;
    if (!session || session != m->session) return SSX3_MAP_SESSION;
    phase = reason == SSX3_MAP_DISCONNECTED || reason == SSX3_MAP_STOPPED
        ? SSX3_MAP_DETACHED : SSX3_MAP_SUSPENDED;
    if (m->frame.phase == SSX3_MAP_DETACHED && phase != SSX3_MAP_DETACHED) return SSX3_MAP_UNBOUND;
    if (m->frame.phase == phase && m->frame.clear_reason == reason) return SSX3_MAP_UNCHANGED;
    if (m->frame.sequence == UINT64_MAX) return SSX3_MAP_EXHAUSTED;
    clear_frame(m, phase, reason);
    m->require_newer = 1;
    m->reevaluate = 0;
    *out = m->frame;
    return SSX3_MAP_OK;
}
ssx3_host_input_map_code ssx3_host_input_map_resume(ssx3_host_input_map *m, uint64_t session,
    ssx3_host_input_map_frame *out) {
    if (!m || !out) return SSX3_MAP_ARGUMENT;
    if (!session || session != m->session) return SSX3_MAP_SESSION;
    if (m->frame.phase == SSX3_MAP_DETACHED) return SSX3_MAP_UNBOUND;
    if (m->frame.phase == SSX3_MAP_ACTIVE) return SSX3_MAP_UNCHANGED;
    if (m->frame.sequence == UINT64_MAX) return SSX3_MAP_EXHAUSTED;
    clear_frame(m, SSX3_MAP_ACTIVE, SSX3_MAP_NO_CLEAR);
    *out = m->frame;
    return SSX3_MAP_OK;
}
ssx3_host_input_map_code ssx3_host_input_map_bind(ssx3_host_input_map *m,
    const ssx3_host_input_map_profile *p, uint64_t session, ssx3_host_input_map_frame *out) {
    ssx3_host_input_map_code code;
    if (!m || !out || !session) return SSX3_MAP_ARGUMENT;
    if (session <= m->session) return SSX3_MAP_SESSION;
    code = ssx3_host_input_map_validate(&m->config, p, NULL);
    if (code != SSX3_MAP_OK) return code;
    if (m->frame.sequence == UINT64_MAX) return SSX3_MAP_EXHAUSTED;
    m->profile = *p;
    m->session = session;
    m->last_packet = 0;
    m->has_report = m->require_newer = m->reevaluate = 0;
    cache_indices(m);
    clear_frame(m, SSX3_MAP_ACTIVE, SSX3_MAP_REBOUND);
    *out = m->frame;
    return SSX3_MAP_OK;
}
ssx3_host_input_map_code ssx3_host_input_map_replace(ssx3_host_input_map *m,
    const ssx3_host_input_map_config *c, ssx3_host_input_map_frame *out,
    ssx3_map_diagnostic *diagnostic) {
    ssx3_host_input_map_code code;
    uint32_t i;
    if (!m || !out || !c) return diagnose(diagnostic, SSX3_MAP_ARGUMENT, 0, 0, 0, 0);
    code = ssx3_host_input_map_validate(c, &m->profile, diagnostic);
    if (code != SSX3_MAP_OK) return code;
    if (c->action_count != m->config.action_count)
        return diagnose(diagnostic, SSX3_MAP_ARGUMENT, 1, 0, 0, 0);
    for (i = 0; i < c->action_count; ++i)
        if (c->actions[i].id != m->actions[i].id || c->actions[i].kind != m->actions[i].kind)
            return diagnose(diagnostic, SSX3_MAP_ARGUMENT, 1, i, i, c->actions[i].id);
    if (m->config_generation == UINT64_MAX || m->frame.sequence == UINT64_MAX)
        return diagnose(diagnostic, SSX3_MAP_EXHAUSTED, 0, 0, 0, 0);
    copy_config(m, c);
    ++m->config_generation;
    clear_frame(m, m->frame.phase, SSX3_MAP_REMAPPED);
    m->reevaluate = m->has_report && !m->require_newer;
    *out = m->frame;
    return SSX3_MAP_OK;
}
ssx3_host_input_map_code ssx3_host_input_map_host_failure(ssx3_host_input_map *m,
    uint64_t session, ssx3_host_input_code code, ssx3_host_input_map_frame *out) {
    ssx3_map_clear_reason reason;
    switch (code) {
        case SSX3_HOST_INPUT_UNFOCUSED: reason = SSX3_MAP_FOCUS_LOST; break;
        case SSX3_HOST_INPUT_DISCONNECTED:
        case SSX3_HOST_INPUT_RETIRING:
        case SSX3_HOST_INPUT_INVALID: reason = SSX3_MAP_DISCONNECTED; break;
        case SSX3_HOST_INPUT_STOPPED: reason = SSX3_MAP_STOPPED; break;
        case SSX3_HOST_INPUT_UNAVAILABLE:
        case SSX3_HOST_INPUT_BACKEND_ERROR:
        case SSX3_HOST_INPUT_NOT_READY: reason = SSX3_MAP_MISSING; break;
        case SSX3_HOST_INPUT_BUSY:
            if (!m || !out) return SSX3_MAP_ARGUMENT;
            return !session || session != m->session ? SSX3_MAP_SESSION : SSX3_MAP_UNCHANGED;
        default: return SSX3_MAP_ARGUMENT;
    }
    return ssx3_host_input_map_clear(m, session, reason, out);
}
ssx3_host_input_map_code ssx3_host_input_map_destroy(ssx3_host_input_map **out) {
    if (!out) return SSX3_MAP_ARGUMENT;
    free(*out);
    *out = NULL;
    return SSX3_MAP_OK;
}
