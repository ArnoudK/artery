// Takes sound from a ring that the program's thread keeps filled, on a thread that is never late, to
// PulseAudio or PipeWire, to ALSA, or to a file at the pace of a real device.
#define _GNU_SOURCE
#include "window.h"
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

// Frames, each a left and a right sample. The ring holds more than a second of them.
enum { RATE = 48000, RING = 65536, SOFT = RATE / 200, FRAME = 8 };

static float ring[RING * 2];
static atomic_uint_fast64_t filled, played;
static atomic_uint enough = RATE / 20, dry_spells, state;
// Set when a device begins, so that it begins softly.
static atomic_bool begins;
// Set while the program rests and is not late.
static atomic_bool resting;
enum { SILENT, OPENING, PLAYING, BROKEN };

// What the ring's end sounds like is made here. When it runs dry the last sample dies away and
// what follows rises, so a stall is a pause and never a click.
static void pull(float *out, size_t frames) {
    static float last[2], rise = 0;
    static bool dry = true;
    if (atomic_exchange(&begins, false)) {
        dry = true;
        rise = last[0] = last[1] = 0;
    }
    uint64_t at = atomic_load_explicit(&played, memory_order_relaxed), end = atomic_load_explicit(&filled, memory_order_acquire);
    if (dry && end - at >= atomic_load_explicit(&enough, memory_order_relaxed)) dry = false;
    for (size_t i = 0; i < frames; i++) {
        float now[2] = {0, 0};
        if (!dry && at == end) {
            dry = true;
            rise = 0;
            if (!atomic_load(&resting)) atomic_fetch_add_explicit(&dry_spells, 1, memory_order_relaxed);
        }
        if (!dry) {
            now[0] = ring[at % RING * 2];
            now[1] = ring[at % RING * 2 + 1];
            at++;
            if (rise < 1) rise += 1.0f / SOFT;
        }
        for (int side = 0; side < 2; side++) {
            // At full strength the ring passes through untouched.
            if (dry) last[side] *= 0.98f;
            else if (rise >= 1) last[side] = now[side];
            else last[side] = last[side] * 0.98f + (now[side] * rise - last[side] * 0.98f) * rise;
            out[i * 2 + side] = last[side];
        }
    }
    atomic_store_explicit(&played, at, memory_order_release);
}

typedef struct { int format; uint32_t rate; uint8_t channels; } Spec;
typedef struct { uint32_t maxlength, tlength, prebuf, minreq, fragsize; } Buffering;

static struct {
    void *loop, *context, *stream;
    void *(*loop_new)(void), *(*get_api)(void *), *(*context_new)(void *, const char *), *(*stream_new)(void *, const char *, const Spec *, const void *);
    int (*start)(void *), (*context_state)(void *), (*stream_state)(void *);
    void (*stop)(void *), (*loop_free)(void *), (*lock)(void *), (*unlock)(void *);
    void (*on_context)(void *, void (*)(void *, void *), void *), (*on_stream)(void *, void (*)(void *, void *), void *);
    void (*on_write)(void *, void (*)(void *, size_t, void *), void *);
    int (*context_connect)(void *, const char *, int, const void *), (*stream_connect)(void *, const char *, const Buffering *, int, const void *, void *);
    int (*begin_write)(void *, void **, size_t *), (*write)(void *, const void *, size_t, void *, int64_t, int), (*get_latency)(void *, uint64_t *, int *);
    void (*context_disconnect)(void *), (*context_unref)(void *), (*stream_unref)(void *);
} pulse;

static pthread_t thread;
static atomic_bool threaded, stopping;
static int file = -1;
static char program[128];

static void on_write(void *stream, size_t n, void *data) {
    (void)data;
    while (n >= FRAME) {
        void *out;
        size_t some = n;
        if (pulse.begin_write(stream, &out, &some) < 0 || !out) return;
        if (some > n) some = n;
        some -= some % FRAME;
        pull(out, some / FRAME);
        pulse.write(stream, out, some, NULL, 0, 0);
        n -= some;
    }
}

static void on_stream(void *stream, void *data) {
    (void)data;
    int s = pulse.stream_state(stream);
    if (s == 2) atomic_store(&state, PLAYING);
    if (s >= 3) atomic_store(&state, BROKEN);
}

static void on_context(void *context, void *data) {
    (void)data;
    int s = pulse.context_state(context);
    if (s >= 5) atomic_store(&state, BROKEN);
    if (s != 4) return;
    static const Spec spec = {5, RATE, 2};
    static const Buffering buffering = {0xFFFFFFFFu, 1024 * FRAME, 0xFFFFFFFFu, 256 * FRAME, 0xFFFFFFFFu};
    pulse.stream = pulse.stream_new(context, "game", &spec, NULL);
    pulse.on_stream(pulse.stream, on_stream, NULL);
    pulse.on_write(pulse.stream, on_write, NULL);
    // Interpolated and automatic timing, and the whole way to the speakers within the length asked for.
    pulse.stream_connect(pulse.stream, NULL, &buffering, 0x0002 | 0x0008 | 0x2000, NULL, NULL);
}

static bool open_pulse(void) {
    if (!pulse.loop_new) {
        void *l = library("libpulse.so.0");
        bool ok = l != NULL;
        void *new = symbol(l, "pa_threaded_mainloop_new", &ok);
        pulse.get_api = symbol(l, "pa_threaded_mainloop_get_api", &ok);
        pulse.start = symbol(l, "pa_threaded_mainloop_start", &ok);
        pulse.stop = symbol(l, "pa_threaded_mainloop_stop", &ok);
        pulse.loop_free = symbol(l, "pa_threaded_mainloop_free", &ok);
        pulse.lock = symbol(l, "pa_threaded_mainloop_lock", &ok);
        pulse.unlock = symbol(l, "pa_threaded_mainloop_unlock", &ok);
        pulse.context_new = symbol(l, "pa_context_new", &ok);
        pulse.context_state = symbol(l, "pa_context_get_state", &ok);
        pulse.on_context = symbol(l, "pa_context_set_state_callback", &ok);
        pulse.context_connect = symbol(l, "pa_context_connect", &ok);
        pulse.context_disconnect = symbol(l, "pa_context_disconnect", &ok);
        pulse.context_unref = symbol(l, "pa_context_unref", &ok);
        pulse.stream_new = symbol(l, "pa_stream_new", &ok);
        pulse.stream_state = symbol(l, "pa_stream_get_state", &ok);
        pulse.on_stream = symbol(l, "pa_stream_set_state_callback", &ok);
        pulse.on_write = symbol(l, "pa_stream_set_write_callback", &ok);
        pulse.stream_connect = symbol(l, "pa_stream_connect_playback", &ok);
        pulse.stream_unref = symbol(l, "pa_stream_unref", &ok);
        pulse.begin_write = symbol(l, "pa_stream_begin_write", &ok);
        pulse.write = symbol(l, "pa_stream_write", &ok);
        pulse.get_latency = symbol(l, "pa_stream_get_latency", &ok);
        if (!ok) return false;
        pulse.loop_new = new;
    }
    pulse.loop = pulse.loop_new();
    pulse.context = pulse.context_new(pulse.get_api(pulse.loop), program);
    pulse.on_context(pulse.context, on_context, NULL);
    // Does not start a server of its own.
    return pulse.context_connect(pulse.context, NULL, 1, NULL) >= 0 && pulse.start(pulse.loop) >= 0;
}

static struct {
    void *device;
    int (*open)(void **, const char *, int, int), (*set_params)(void *, int, int, unsigned, unsigned, int, unsigned), (*recover)(void *, int, int);
    long (*writei)(void *, const void *, unsigned long);
    int (*close)(void *);
} alsa;

static void *play_alsa(void *data) {
    (void)data;
    float part[256 * 2];
    while (!atomic_load(&stopping)) {
        pull(part, 256);
        for (long at = 0; at < 256;) {
            long went = alsa.writei(alsa.device, part + at * 2, (unsigned long)(256 - at));
            if (went < 0 && (went = alsa.recover(alsa.device, (int)went, 1)) < 0) {
                atomic_store(&state, BROKEN);
                return NULL;
            }
            at += went;
        }
    }
    return NULL;
}

static bool open_alsa(void) {
    void *l = library("libasound.so.2");
    bool ok = l != NULL;
    alsa.open = symbol(l, "snd_pcm_open", &ok);
    alsa.set_params = symbol(l, "snd_pcm_set_params", &ok);
    alsa.recover = symbol(l, "snd_pcm_recover", &ok);
    alsa.writei = symbol(l, "snd_pcm_writei", &ok);
    alsa.close = symbol(l, "snd_pcm_close", &ok);
    if (!ok || alsa.open(&alsa.device, "default", 0, 0) < 0) return false;
    // Floats, left and right in turn, resampled where the device wants another rate.
    if (alsa.set_params(alsa.device, 14, 3, 2, RATE, 1, 20000) < 0) {
        alsa.close(alsa.device);
        alsa.device = NULL;
        return false;
    }
    return true;
}

static void put_header(uint32_t bytes) {
    // A WAV file of floats: its first 9 words, 2 bytes of nothing, and 5 words.
    uint8_t all[58] = {0};
    memcpy(all, (uint32_t[]){0x46464952, 50 + bytes, 0x45564157, 0x20746D66, 18, 0x00020003, RATE, RATE * FRAME, 0x00200008}, 36);
    memcpy(all + 38, (uint32_t[]){0x74636166, 4, bytes / FRAME, 0x61746164, bytes}, 20);
    if (pwrite(file, all, sizeof all, 0) != sizeof all) atomic_store(&state, BROKEN);
}

static void *play_file(void *data) {
    (void)data;
    struct timespec next;
    clock_gettime(CLOCK_MONOTONIC, &next);
    float part[256 * 2];
    uint32_t bytes = 0;
    while (!atomic_load(&stopping)) {
        pull(part, 256);
        if (pwrite(file, part, sizeof part, 58 + (off_t)bytes) == sizeof part) bytes += sizeof part;
        next.tv_nsec += 256 * 1000000000LL / RATE;
        if (next.tv_nsec >= 1000000000) { next.tv_nsec -= 1000000000; next.tv_sec++; }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
    }
    put_header(bytes);
    close(file);
    file = -1;
    return NULL;
}

void artery_sound_close(void) {
    atomic_store(&stopping, true);
    if (atomic_load(&threaded)) pthread_join(thread, NULL);
    atomic_store(&threaded, false);
    if (alsa.device) alsa.close(alsa.device);
    alsa.device = NULL;
    if (pulse.loop) {
        pulse.stop(pulse.loop);
        if (pulse.stream) pulse.stream_unref(pulse.stream);
        pulse.context_disconnect(pulse.context);
        pulse.context_unref(pulse.context);
        pulse.loop_free(pulse.loop);
        pulse.loop = pulse.context = pulse.stream = NULL;
    }
    atomic_store(&state, SILENT);
}

// Opens the speakers for the program `name`, or a WAV file at `path` when that is not empty. With
// `how` 0 it asks the sound server, and with 1 ALSA. See `artery_sound_state` for how it goes.
uint32_t artery_sound_open(const uint8_t *name, size_t name_len, const uint8_t *path, size_t path_len, uint32_t how) {
    char where[4096];
    artery_sound_close();
    snprintf(program, sizeof program, "%.*s", (int)name_len, (const char *)name);
    snprintf(where, sizeof where, "%.*s", (int)path_len, (const char *)path);
    atomic_store(&stopping, false);
    atomic_store(&state, OPENING);
    atomic_store(&begins, true);
    if (path_len == 0 && how == 0) {
        if (open_pulse()) return 1;
        atomic_store(&state, BROKEN);
        return 0;
    }
    if (path_len ? (file = open(where, O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0644)) < 0 : !open_alsa()) {
        atomic_store(&state, BROKEN);
        return 0;
    }
    atomic_store(&state, PLAYING);
    atomic_store(&threaded, pthread_create(&thread, NULL, path_len ? play_file : play_alsa, NULL) == 0);
    return atomic_load(&threaded);
}

// Tells how the sound is: 0 silent, 1 opening, 2 playing, 3 broken; the frames in the ring; how often
// it ran dry; and the microseconds from the ring to the speakers.
void artery_sound_state(uint32_t out[4]) {
    uint64_t late = 0;
    int before = 0;
    out[0] = atomic_load(&state);
    out[1] = (uint32_t)(atomic_load(&filled) - atomic_load(&played));
    out[2] = atomic_load(&dry_spells);
    out[3] = 0;
    if (!pulse.loop) return;
    pulse.lock(pulse.loop);
    if (out[0] == PLAYING && pulse.get_latency(pulse.stream, &late, &before) >= 0 && !before) out[3] = (uint32_t)late;
    pulse.unlock(pulse.loop);
}

// Puts samples, left and right in turn, in the ring. `most` is how many frames it should hold before
// it plays again after running dry. No samples mean that none come for a while.
void artery_sound_fill(const float *samples, size_t n, uint32_t most) {
    atomic_store(&resting, n == 0);
    if (n == 0) return;
    uint64_t at = atomic_load_explicit(&filled, memory_order_relaxed), room = RING - (at - atomic_load_explicit(&played, memory_order_acquire));
    size_t frames = n / 2 < room ? n / 2 : room;
    for (size_t i = 0; i < frames; i++, at++) memcpy(&ring[at % RING * 2], samples + i * 2, FRAME);
    atomic_store_explicit(&enough, most, memory_order_relaxed);
    atomic_store_explicit(&filled, at, memory_order_release);
}
