#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <avrt.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>
#include "platform/common/audio_host.h"
#include "services/numeric/renderer_numeric.h"

enum { BLOCK = 256, RATE = 48000, START = 1, STOP, CLOSE };
struct ssx3_native_audio_host {
    SRWLOCK control, state;
    HANDLE request, reply, worker;
    LONG command, result;
    ssx3_native_audio_render render;
    ssx3_native_audio_commit commit;
    ssx3_native_audio_abort abort;
    void *owner;
    ssx3_native_audio_host_status status;
    uint64_t epoch, origin, accepted, played, queued, read, write;
    int origin_valid, sampled, closing;
};

struct output {
    IAudioClient *client;
    IAudioRenderClient *render;
    IAudioClock *clock;
    HANDLE ready;
    LPWSTR id;
    UINT32 capacity, target;
    UINT64 frequency, written, last_clock;
    int started;
};

struct notification {
    IMMNotificationClient iface;
    LONG refs;
    HANDLE changed;
};

static ULONG STDMETHODCALLTYPE retain(IMMNotificationClient *self)
{
    return InterlockedIncrement(&((struct notification *)self)->refs);
}

static ULONG STDMETHODCALLTYPE release(IMMNotificationClient *self)
{
    struct notification *n = (struct notification *)self;
    LONG refs = InterlockedDecrement(&n->refs);
    if (!refs) {
        if (n->changed) CloseHandle(n->changed);
        free(n);
    }
    return refs;
}

static HRESULT STDMETHODCALLTYPE query(IMMNotificationClient *self, REFIID id, void **out)
{
    if (!out) return E_POINTER;
    *out = NULL;
    if (!IsEqualIID(id, &IID_IUnknown) && !IsEqualIID(id, &IID_IMMNotificationClient))
        return E_NOINTERFACE;
    retain(self);
    *out = self;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE changed(IMMNotificationClient *self, EDataFlow flow, ERole role, LPCWSTR id)
{
    (void)id;
    if (flow == eRender && role == eConsole) SetEvent(((struct notification *)self)->changed);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE state_changed(IMMNotificationClient *self, LPCWSTR id, DWORD state)
{
    (void)self; (void)id; (void)state;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE device_changed(IMMNotificationClient *self, LPCWSTR id)
{
    (void)self; (void)id;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE property_changed(IMMNotificationClient *self, LPCWSTR id, const PROPERTYKEY key)
{
    (void)self; (void)id; (void)key;
    return S_OK;
}

static IMMNotificationClientVtbl callbacks = {
    query, retain, release, state_changed, device_changed, device_changed, changed, property_changed
};

static HRESULT close_output(struct output *o)
{
    HRESULT hr = o->started ? IAudioClient_Stop(o->client) : S_OK;
    if (o->clock) IAudioClock_Release(o->clock);
    if (o->render) IAudioRenderClient_Release(o->render);
    if (o->client) IAudioClient_Release(o->client);
    if (o->ready) CloseHandle(o->ready);
    CoTaskMemFree(o->id);
    *o = (struct output){0};
    return hr;
}

static HRESULT open_output(IMMDeviceEnumerator *devices, struct output *o)
{
    IMMDevice *device = NULL;
    HRESULT hr = IMMDeviceEnumerator_GetDefaultAudioEndpoint(devices, eRender, eConsole, &device);
    if (FAILED(hr)) return hr;
    LPWSTR id = NULL;
    hr = IMMDevice_GetId(device, &id);
    if (SUCCEEDED(hr) && o->id && !wcscmp(id, o->id)) {
        CoTaskMemFree(id);
        IMMDevice_Release(device);
        return S_FALSE;
    }
    if (SUCCEEDED(hr)) {
        close_output(o);
        o->id = id;
        hr = IMMDevice_Activate(device, &IID_IAudioClient, CLSCTX_ALL, NULL, (void **)&o->client);
    }
    IMMDevice_Release(device);
    if (FAILED(hr)) return hr;
    REFERENCE_TIME period;
    hr = IAudioClient_GetDevicePeriod(o->client, &period, NULL);
    if (FAILED(hr)) return hr;
    if (period <= 0 || period > 10000000) return AUDCLNT_E_INVALID_DEVICE_PERIOD;
    UINT32 quantum = (UINT32)((period * RATE + 9999999) / 10000000);
    o->target = 2 * quantum + BLOCK;
    WAVEFORMATEX pcm = {WAVE_FORMAT_PCM, 2, RATE, RATE * 4, 4, 16, 0};
    DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_NOPERSIST |
                  AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
    REFERENCE_TIME length = ((REFERENCE_TIME)o->target * 10000000 + RATE - 1) / RATE;
    hr = IAudioClient_Initialize(o->client, AUDCLNT_SHAREMODE_SHARED, flags, length, 0, &pcm, NULL);
    if (FAILED(hr)) return hr;
    hr = IAudioClient_GetBufferSize(o->client, &o->capacity);
    if (FAILED(hr)) return hr;
    if (o->capacity < quantum + BLOCK) return AUDCLNT_E_BUFFER_SIZE_ERROR;
    if (o->target > o->capacity) o->target = o->capacity;
    o->ready = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!o->ready) return HRESULT_FROM_WIN32(GetLastError());
    hr = IAudioClient_SetEventHandle(o->client, o->ready);
    if (FAILED(hr)) return hr;
    hr = IAudioClient_GetService(o->client, &IID_IAudioRenderClient, (void **)&o->render);
    if (FAILED(hr)) return hr;
    hr = IAudioClient_GetService(o->client, &IID_IAudioClock, (void **)&o->clock);
    if (FAILED(hr)) return hr;
    hr = IAudioClock_GetFrequency(o->clock, &o->frequency);
    if (FAILED(hr)) return hr;
    return o->frequency ? S_OK : E_FAIL;
}

static void invalidate(ssx3_native_audio_host *h)
{
    ++h->epoch;
    h->accepted = 0;
    h->sampled = h->origin_valid = 0;
}

static void fault(ssx3_native_audio_host *h, int error)
{
    AcquireSRWLockExclusive(&h->state);
    if (!h->status.fault) h->status.native_error = error;
    h->status.fault = 1;
    h->status.running = 0;
    invalidate(h);
    ReleaseSRWLockExclusive(&h->state);
}

static HRESULT submit(ssx3_native_audio_host *h, struct output *o)
{
    if (o->written > UINT64_MAX - BLOCK || h->status.rendered_frames > UINT64_MAX - BLOCK) return E_UNEXPECTED;
    BYTE *data = NULL;
    HRESULT hr = IAudioRenderClient_GetBuffer(o->render, BLOCK, &data);
    if (FAILED(hr)) return hr;
    size_t done = 0;
    int result = h->render(h->owner, (int16_t *)data, BLOCK, &done);
    if (done > BLOCK || (result == SSX3_NATIVE_RENDER_IDLE && done)) {
        h->abort(h->owner);
        IAudioRenderClient_ReleaseBuffer(o->render, 0, 0);
        fault(h, SSX3_NATIVE_HOST_INVALID);
        return E_FAIL;
    }
    if (done && done < BLOCK) memset(data + done * 4, 0, (BLOCK - done) * 4);
    hr = IAudioRenderClient_ReleaseBuffer(o->render, BLOCK, done ? 0 : AUDCLNT_BUFFERFLAGS_SILENT);
    if (FAILED(hr)) {
        if (done) h->abort(h->owner);
        fault(h, hr);
        return E_FAIL;
    }
    o->written += BLOCK;
    AcquireSRWLockExclusive(&h->state);
    h->accepted += BLOCK;
    if (done < BLOCK && result == SSX3_NATIVE_RENDER_OK && h->status.underflows != UINT64_MAX)
        ++h->status.underflows;
    ReleaseSRWLockExclusive(&h->state);
    int committed = done ? h->commit(h->owner, done) : 0;
    if (committed || (result != SSX3_NATIVE_RENDER_OK && result != SSX3_NATIVE_RENDER_IDLE)) {
        fault(h, committed ? committed : result);
        return E_FAIL;
    }
    if (done) {
        AcquireSRWLockExclusive(&h->state);
        h->status.rendered_frames += done;
        ReleaseSRWLockExclusive(&h->state);
    }
    return S_OK;
}

static HRESULT fill(ssx3_native_audio_host *h, struct output *o)
{
    UINT32 padding;
    HRESULT hr = IAudioClient_GetCurrentPadding(o->client, &padding);
    if (FAILED(hr)) return hr;
    if (padding > o->capacity || padding > o->written) return E_UNEXPECTED;
    if (o->started && !padding && o->written) {
        AcquireSRWLockExclusive(&h->state);
        invalidate(h);
        if (h->status.underflows != UINT64_MAX) ++h->status.underflows;
        h->origin = o->written;
        h->origin_valid = 1;
        ReleaseSRWLockExclusive(&h->state);
    }
    while (padding + BLOCK <= o->target) {
        hr = submit(h, o);
        if (FAILED(hr)) return hr;
        padding += BLOCK;
    }
    return S_OK;
}

static HRESULT sample(ssx3_native_audio_host *h, struct output *o)
{
    UINT64 clock;
    UINT32 padding;
    HRESULT hr = IAudioClock_GetPosition(o->clock, &clock, NULL);
    if (FAILED(hr)) return hr;
    if (hr != S_OK) {
        AcquireSRWLockExclusive(&h->state);
        h->sampled = 0;
        ReleaseSRWLockExclusive(&h->state);
        return S_OK;
    }
    hr = IAudioClient_GetCurrentPadding(o->client, &padding);
    if (FAILED(hr)) return hr;
    if (clock < o->last_clock || padding > o->capacity || padding > o->written) return E_UNEXPECTED;
    o->last_clock = clock;
    __uint128_t frames = (__uint128_t)clock * RATE / o->frequency;
    if (frames > UINT64_MAX) return E_UNEXPECTED;
    AcquireSRWLockExclusive(&h->state);
    h->played = (uint64_t)frames;
    h->queued = padding;
    h->write = o->written;
    h->read = o->written - padding;
    h->sampled = 1;
    ReleaseSRWLockExclusive(&h->state);
    return S_OK;
}

static HRESULT begin(ssx3_native_audio_host *h, struct output *o)
{
    AcquireSRWLockExclusive(&h->state);
    h->origin = o->written;
    h->origin_valid = 1;
    ReleaseSRWLockExclusive(&h->state);
    HRESULT hr = fill(h, o);
    if (SUCCEEDED(hr)) hr = IAudioClient_Start(o->client);
    if (FAILED(hr)) return hr;
    o->started = 1;
    AcquireSRWLockExclusive(&h->state);
    h->status.running = 1;
    ReleaseSRWLockExclusive(&h->state);
    return sample(h, o);
}

static int lost(HRESULT hr)
{
    return hr == AUDCLNT_E_DEVICE_INVALIDATED || hr == AUDCLNT_E_RESOURCES_INVALIDATED ||
           hr == AUDCLNT_E_SERVICE_NOT_RUNNING || hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

static int host_error(HRESULT hr)
{
    if (hr == E_OUTOFMEMORY) return SSX3_NATIVE_HOST_NOMEM;
    if (hr == AUDCLNT_E_UNSUPPORTED_FORMAT || hr == AUDCLNT_E_BUFFER_SIZE_ERROR ||
        hr == AUDCLNT_E_INVALID_DEVICE_PERIOD) return SSX3_NATIVE_HOST_UNSUPPORTED;
    return SSX3_NATIVE_HOST_DEVICE;
}

static int complete(ssx3_native_audio_host *h, int result)
{
    InterlockedExchange(&h->result, result);
    return SetEvent(h->reply) != 0;
}

static unsigned __stdcall output_worker(void *owner)
{
    ssx3_native_audio_host *h = owner;
    IMMDeviceEnumerator *devices = NULL;
    struct output o = {0};
    struct notification *n = NULL;
    HANDLE task = NULL;
    DWORD index = 0;
    HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    int com = SUCCEEDED(hr), registered = 0, active = 0, retry = 0;
    if (!com) goto finish;
    if (!ssx3_native_numeric_thread_init()) { hr = E_FAIL; goto finish; }
    hr = CoCreateInstance(&CLSID_MMDeviceEnumerator, NULL, CLSCTX_ALL, &IID_IMMDeviceEnumerator, (void **)&devices);
    if (FAILED(hr)) goto finish;
    n = calloc(1, sizeof *n);
    if (!n) { hr = E_OUTOFMEMORY; goto finish; }
    n->refs = 1;
    n->iface.lpVtbl = &callbacks;
    n->changed = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!n->changed) { hr = HRESULT_FROM_WIN32(GetLastError()); goto finish; }
    hr = open_output(devices, &o);
    if (FAILED(hr)) goto finish;
    hr = IMMDeviceEnumerator_RegisterEndpointNotificationCallback(devices, &n->iface);
    if (FAILED(hr)) goto finish;
    registered = 1;
    task = AvSetMmThreadCharacteristicsW(L"Audio", &index);
    if (!task) SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    if (!complete(h, SSX3_NATIVE_HOST_OK)) { hr = E_FAIL; goto finish; }
    for (;;) {
        HANDLE events[] = {h->request, n->changed, o.ready};
        DWORD wait = WaitForMultipleObjects(active && !retry ? 3 : 2, events, FALSE,
                                            retry ? 100 : active ? 2000 : INFINITE);
        if (wait == WAIT_OBJECT_0) {
            LONG command = InterlockedExchange(&h->command, 0);
            if (command == CLOSE) {
                hr = IMMDeviceEnumerator_UnregisterEndpointNotificationCallback(devices, &n->iface);
                if (FAILED(hr)) {
                    if (!complete(h, SSX3_NATIVE_HOST_DEVICE)) break;
                    continue;
                }
                registered = 0;
                break;
            }
            int result = SSX3_NATIVE_HOST_OK;
            if (command == STOP) {
                hr = o.started ? IAudioClient_Stop(o.client) : S_OK;
                if (SUCCEEDED(hr)) o.started = 0;
                active = retry = 0;
                AcquireSRWLockExclusive(&h->state);
                h->status.running = 0;
                invalidate(h);
                ReleaseSRWLockExclusive(&h->state);
            } else if (h->status.fault) {
                hr = S_OK;
                result = SSX3_NATIVE_HOST_FAULT;
            } else if (active) {
                hr = S_OK;
                result = SSX3_NATIVE_HOST_BUSY;
            } else {
                hr = open_output(devices, &o);
                if (SUCCEEDED(hr)) hr = begin(h, &o);
                active = SUCCEEDED(hr);
            }
            if (FAILED(hr)) {
                fault(h, hr);
                result = host_error(hr);
            }
            if (!complete(h, result)) { hr = E_FAIL; break; }
            continue;
        }
        if (wait == WAIT_FAILED) {
            hr = HRESULT_FROM_WIN32(GetLastError());
            fault(h, hr);
            break;
        }
        if (!active) continue;
        if (wait == WAIT_OBJECT_0 + 1 || retry) {
            hr = open_output(devices, &o);
            if (hr == S_FALSE) continue;
            if (SUCCEEDED(hr)) {
                if (!retry) {
                    AcquireSRWLockExclusive(&h->state);
                    invalidate(h);
                    ReleaseSRWLockExclusive(&h->state);
                }
                hr = begin(h, &o);
                if (SUCCEEDED(hr)) retry = 0;
            }
        } else if (wait == WAIT_TIMEOUT) {
            hr = AUDCLNT_E_DEVICE_INVALIDATED;
        } else {
            hr = fill(h, &o);
            if (SUCCEEDED(hr)) hr = sample(h, &o);
        }
        if (FAILED(hr)) {
            close_output(&o);
            if (lost(hr) && ++retry <= 30) {
                AcquireSRWLockExclusive(&h->state);
                h->status.running = 0;
                invalidate(h);
                ReleaseSRWLockExclusive(&h->state);
                continue;
            }
            fault(h, hr);
            active = retry = 0;
        }
    }
finish:
    if (task) AvRevertMmThreadCharacteristics(task);
    if (registered) {
        HRESULT unregistered = IMMDeviceEnumerator_UnregisterEndpointNotificationCallback(devices, &n->iface);
        if (FAILED(unregistered)) { hr = unregistered; n = NULL; }
    }
    if (n) release(&n->iface);
    HRESULT stopped = close_output(&o);
    if (devices) IMMDeviceEnumerator_Release(devices);
    if (com) CoUninitialize();
    if (FAILED(stopped) && !lost(stopped)) hr = stopped;
    return FAILED(hr) ? (unsigned)host_error(hr) : SSX3_NATIVE_HOST_OK;
}

static int response(ssx3_native_audio_host *h)
{
    HANDLE events[] = {h->reply, h->worker};
    DWORD wait = WaitForMultipleObjects(2, events, FALSE, INFINITE);
    if (wait == WAIT_OBJECT_0) return InterlockedCompareExchange(&h->result, 0, 0);
    DWORD code;
    if (wait == WAIT_OBJECT_0 + 1 && GetExitCodeThread(h->worker, &code) && code) return (int)code;
    return SSX3_NATIVE_HOST_DEVICE;
}

static void dispose(ssx3_native_audio_host *h)
{
    if (h->worker) CloseHandle(h->worker);
    if (h->request) CloseHandle(h->request);
    if (h->reply) CloseHandle(h->reply);
    free(h);
}

int ssx3_native_audio_host_create(ssx3_native_audio_host **out, ssx3_native_audio_render render,
                                  ssx3_native_audio_commit commit, ssx3_native_audio_abort abort, void *owner)
{
    if (!out || *out || !render || !commit || !abort || !owner) return SSX3_NATIVE_HOST_INVALID;
    ssx3_native_audio_host *h = calloc(1, sizeof *h);
    if (!h) return SSX3_NATIVE_HOST_NOMEM;
    InitializeSRWLock(&h->control);
    InitializeSRWLock(&h->state);
    h->render = render;
    h->commit = commit;
    h->abort = abort;
    h->owner = owner;
    h->request = CreateEventW(NULL, FALSE, FALSE, NULL);
    h->reply = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (h->request && h->reply)
        h->worker = (HANDLE)_beginthreadex(NULL, 0, output_worker, h, 0, NULL);
    if (!h->worker) { dispose(h); return SSX3_NATIVE_HOST_DEVICE; }
    int result = response(h);
    if (result) {
        InterlockedExchange(&h->command, CLOSE);
        SetEvent(h->request);
        WaitForSingleObject(h->worker, INFINITE);
        dispose(h);
        return result;
    }
    *out = h;
    return SSX3_NATIVE_HOST_OK;
}

static int command(ssx3_native_audio_host *h, LONG action)
{
    if (!h) return SSX3_NATIVE_HOST_INVALID;
    AcquireSRWLockExclusive(&h->control);
    int result = SSX3_NATIVE_HOST_BUSY;
    if (!h->status.closed && (!h->closing || action == CLOSE)) {
        if (action == CLOSE) h->closing = 1;
        InterlockedExchange(&h->command, action);
        if (!SetEvent(h->request)) result = SSX3_NATIVE_HOST_DEVICE;
        else if (action != CLOSE) result = response(h);
        else if (WaitForMultipleObjects(2, (HANDLE[]){h->worker, h->reply}, FALSE, INFINITE) != WAIT_OBJECT_0)
            result = SSX3_NATIVE_HOST_DEVICE;
        else {
            DWORD code;
            result = GetExitCodeThread(h->worker, &code) ? (int)code : SSX3_NATIVE_HOST_DEVICE;
            AcquireSRWLockExclusive(&h->state);
            h->status.running = 0;
            if (result && !h->status.fault) {
                h->status.native_error = result;
                h->status.fault = 1;
            } else result = SSX3_NATIVE_HOST_OK;
            h->status.closed = !result;
            invalidate(h);
            ReleaseSRWLockExclusive(&h->state);
        }
    }
    ReleaseSRWLockExclusive(&h->control);
    return result;
}

int ssx3_native_audio_host_start(ssx3_native_audio_host *h) { return command(h, START); }
int ssx3_native_audio_host_stop(ssx3_native_audio_host *h) { return command(h, STOP); }
int ssx3_native_audio_host_close(ssx3_native_audio_host *h) { return command(h, CLOSE); }

int ssx3_native_audio_host_destroy(ssx3_native_audio_host **owner)
{
    if (!owner || !*owner) return SSX3_NATIVE_HOST_INVALID;
    if (!(*owner)->status.closed) return SSX3_NATIVE_HOST_BUSY;
    dispose(*owner);
    *owner = NULL;
    return SSX3_NATIVE_HOST_OK;
}

int ssx3_native_audio_host_get_status(ssx3_native_audio_host *h, ssx3_native_audio_host_status *out)
{
    if (!h || !out) return SSX3_NATIVE_HOST_INVALID;
    AcquireSRWLockShared(&h->state);
    *out = h->status;
    ReleaseSRWLockShared(&h->state);
    return SSX3_NATIVE_HOST_OK;
}

enum reading { SUBMISSION, ORIGIN, FRESH_READ, PLAYBACK, POSITIONS };
static int read_pair(ssx3_native_audio_host *h, enum reading what, uint64_t *first, uint64_t *second)
{
    if (!h || !first || !second) return SSX3_NATIVE_HOST_INVALID;
    AcquireSRWLockShared(&h->state);
    int result = SSX3_NATIVE_HOST_OK;
    if (h->status.closed) result = SSX3_NATIVE_HOST_BUSY;
    else if (h->status.fault) result = SSX3_NATIVE_HOST_FAULT;
    else if (what == SUBMISSION) { *first = h->epoch; *second = h->accepted; }
    else if (!h->origin_valid) result = SSX3_NATIVE_CURSOR_NOT_READY;
    else if (what == ORIGIN) { *first = h->epoch; *second = h->origin; }
    else if (!h->sampled) result = SSX3_NATIVE_CURSOR_NOT_READY;
    else if (what == FRESH_READ) { *first = h->epoch; *second = h->read; }
    else if (what == PLAYBACK) { *first = h->played; *second = h->queued; }
    else { *first = h->read; *second = h->write; }
    ReleaseSRWLockShared(&h->state);
    return result;
}

int ssx3_native_audio_host_submission_position(ssx3_native_audio_host *h, uint64_t *epoch, uint64_t *frames)
{ return read_pair(h, SUBMISSION, epoch, frames); }

int ssx3_native_audio_host_accepted_frames(ssx3_native_audio_host *h, uint64_t *frames)
{
    uint64_t epoch;
    return read_pair(h, SUBMISSION, &epoch, frames);
}

int ssx3_native_audio_host_submission_origin(ssx3_native_audio_host *h, uint64_t *epoch, uint64_t *frames)
{ return read_pair(h, ORIGIN, epoch, frames); }

int ssx3_native_audio_host_fresh_read_position(ssx3_native_audio_host *h, uint64_t *epoch, uint64_t *frames)
{ return read_pair(h, FRESH_READ, epoch, frames); }

int ssx3_native_audio_host_playback_timing(ssx3_native_audio_host *h, uint64_t *frames, uint64_t *queued)
{ return read_pair(h, PLAYBACK, frames, queued); }

int ssx3_native_audio_host_playback_position(ssx3_native_audio_host *h, uint64_t *frames)
{
    uint64_t queued;
    return read_pair(h, PLAYBACK, frames, &queued);
}

int ssx3_native_audio_host_stream_positions(ssx3_native_audio_host *h, uint64_t *read, uint64_t *write)
{ return read_pair(h, POSITIONS, read, write); }
