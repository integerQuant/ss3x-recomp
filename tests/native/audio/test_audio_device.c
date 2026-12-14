#include "platform/common/thread.h"
#include "audio/device/engine.h"
#include "platform/common/audio_host.h"
#include "audio/device/output_owner.h"
#include "audio/device/thread.h"
#include "services/process/process_services.h"
#include "services/numeric/renderer_numeric.h"
#include "audio/device/sound_device.h"
#include "services/startup/startup.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

#define REQUIRE(expr) do { if (!(expr)) { fprintf(stderr, "Audio check failed at %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static void pump(struct ssx3_native_file_channel *files)
{
    int error = 0;
    REQUIRE(ssx3_native_file_pump_actor(files, &error));
}

static int observe(struct ssx3_sound_device *device, struct ssx3_native_file_channel *files)
{
    ssx3_native_audio_voice *voice = ssx3_audio_output_owner_voice(device->output);
    ssx3_native_audio_engine *engine = device->engine;
    uint64_t base = 0, generation = 0;
    int started = 0;
    for (unsigned i = 0; i < 5000; ++i) {
        pump(files);
        int finished = 0, error = 0;
        REQUIRE(!ssx3_audio_thread_status(device->thread, &finished, &error));
        if (finished || error) return error ? error : EIO;
        uint64_t epoch, origin, accepted, played, queued, read, write, current;
        uint32_t cursor;
        int result = ssx3_native_audio_engine_submission_origin(engine, &epoch, &origin);
        if (!result) result = ssx3_native_audio_engine_playback_timing(engine, &played, &queued);
        if (!result) result = ssx3_native_audio_engine_stream_positions(engine, &read, &write);
        if (!result) result = ssx3_native_audio_voice_server_read_position(voice, &cursor);
        if (!result) result = ssx3_native_audio_engine_submission_position(engine, &current, &accepted);
        if (result == SSX3_NATIVE_CURSOR_NOT_READY) continue;
        if (result) return result;
        if (current != epoch) continue;
        REQUIRE(write >= read && cursor < 2400 * 12 && cursor % 12 == 0);
#ifdef _WIN32
        REQUIRE(write >= origin && write - origin <= accepted && !(accepted % 256));
#endif
        if (!started || generation != epoch) {
            generation = epoch;
            base = played;
            started = 1;
        }
        if (played <= base || played - base < 4800 || read <= origin || !queued) continue;
        printf("Audio epoch=%" PRIu64 " accepted=%" PRIu64 " played=%" PRIu64
               " queued=%" PRIu64 " read=%" PRIu64 " write=%" PRIu64 " cursor=%u priority_error=%d\n",
               epoch, accepted, played, queued, read, write, cursor, device->priority_error);
        return 0;
    }
    return ETIMEDOUT;
}

static int exercise(struct ssx3_native_process_services *process, const ssx3_native_output_settings *settings)
{
    struct ssx3_process_exit_callbacks exits = {0};
    struct ssx3_sound_device device = {0};
    struct ssx3_native_file_channel *files = ssx3_native_process_services_files(process);
    int error = ssx3_sound_device_begin(&device, ssx3_native_process_services_callbacks(process),
                                        &exits, files, settings);
    if (error) fprintf(stderr, "Sound device open failed (%d)\n", error);
    else {
        REQUIRE(device.construction_complete && device.thread && device.exit_installed);
        error = observe(&device, files);
        if (error) fprintf(stderr, "Sound device timing failed (%d)\n", error);
    }
    for (;;) {
        int e = device.exit_installed ? ssx3_process_exit_dispatch(&exits) : ssx3_sound_device_shutdown(&device);
        if (!e) break;
        REQUIRE(e == EBUSY || e == EAGAIN);
        pump(files);
    }
    REQUIRE(!device.thread && !device.engine && !device.output && !device.buffers && !device.thread_error);
    REQUIRE(!ssx3_sound_device_dispose(&device));
    return error;
}

#ifdef _WIN32
int ssx3_host_main(int argc, char **argv)
#else
int main(int argc, char **argv)
#endif
{
    REQUIRE(argc == 2 && ssx3_host_register_main_thread() && ssx3_native_numeric_thread_init());
    char *base = NULL, *root = NULL;
    int exists = 0;
    REQUIRE(!ssx3_host_base(&base) && !ssx3_host_join(&root, base, "userdata"));
    REQUIRE(!ssx3_host_exists(root, &exists) && !exists);
    free(root);
    free(base);
    struct ssx3_startup_options options = {.path=argv[1], .portable=1};
    struct ssx3_host_install install;
    struct ssx3_installation media = {0};
    ssx3_native_output_settings audio;
    REQUIRE(!ssx3_startup_open(&options, &install, &media, &audio));
    struct ssx3_native_process_services *process = NULL;
    struct ssx3_native_file_result result = {0};
    int e = 0, retired = 0;
    REQUIRE(ssx3_native_process_services_actor_open(&process, &e));
    REQUIRE(ssx3_native_process_services_clock_open(process, &e));
    REQUIRE(ssx3_native_process_services_files_open(process, media.fs, &result));
    int error = exercise(process, &audio);
    if (!error) error = exercise(process, &audio);
    REQUIRE(ssx3_native_process_services_files_close(process, &result));
    REQUIRE(ssx3_native_process_services_clock_close(process, &e, &retired) && retired);
    REQUIRE(ssx3_native_process_services_actor_close(&process, &e) && !process);
    REQUIRE(!ssx3_startup_close(&install, &media));
    if (error) return 1;
    puts("Verified device clock, accepted ring submissions, shutdown and reopen.");
    return 0;
}
