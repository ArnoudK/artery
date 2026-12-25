// Gamepads as the kernel gives them. `pads.blood` knows what their buttons and axes mean.
#define _GNU_SOURCE
#include "window.h"
#include "pads_known.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <unistd.h>

enum { KEY_WORDS = 24, ABS_WORDS = 2, AXES = 64, ABOUT_WORDS = 4 + KEY_WORDS + ABS_WORDS + 2 + AXES * 4 };

static int folder = -1;

// Whether devices came, went or changed hands since the last call. The first answers yes.
uint32_t artery_pads_changed(void) {
    if (folder < 0) {
        folder = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
        inotify_add_watch(folder, "/dev/input", IN_CREATE | IN_ATTRIB | IN_DELETE);
        return 1;
    }
    char events[4096];
    uint32_t any = 0;
    while (read(folder, events, sizeof events) > 0) any = 1;
    return any;
}

void artery_pads_close(void) {
    if (folder >= 0) close(folder);
    folder = -1;
}

int32_t artery_pad_open(const uint8_t *path, size_t n) {
    char name[256];
    snprintf(name, sizeof name, "%.*s", (int)n, (const char *)path);
    int fd = open(name, O_RDWR | O_NONBLOCK | O_CLOEXEC);
    return fd >= 0 ? fd : open(name, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
}

// What a device is: bus, vendor, product and version; bits of its keys and axes; whether it only
// measures movement; whether it shakes; and least, most, flat and present value of each axis.
uint32_t artery_pad_about(int32_t fd, uint32_t *out, size_t room) {
    struct input_id id;
    if (room < ABOUT_WORDS || ioctl(fd, EVIOCGID, &id) < 0) return 0;
    memset(out, 0, ABOUT_WORDS * 4);
    memcpy(out, (uint32_t[]){id.bustype, id.vendor, id.product, id.version}, 16);
    ioctl(fd, EVIOCGBIT(EV_KEY, KEY_WORDS * 4), out + 4);
    ioctl(fd, EVIOCGBIT(EV_ABS, ABS_WORDS * 4), out + 4 + KEY_WORDS);
    uint32_t properties = 0, shakes[4] = {0};
    ioctl(fd, EVIOCGPROP(4), &properties);
    ioctl(fd, EVIOCGBIT(EV_FF, 16), shakes);
    uint32_t *rest = out + 4 + KEY_WORDS + ABS_WORDS;
    rest[0] = properties >> INPUT_PROP_ACCELEROMETER & 1;
    rest[1] = shakes[FF_RUMBLE / 32] >> (FF_RUMBLE % 32) & 1;
    for (uint32_t a = 0; a < AXES; a++) {
        struct input_absinfo i;
        if (!(out[4 + KEY_WORDS + a / 32] >> (a % 32) & 1) || ioctl(fd, EVIOCGABS(a), &i) < 0) continue;
        memcpy(rest + 2 + a * 4, (int32_t[]){i.minimum, i.maximum, i.flat, i.value}, 16);
    }
    return ABOUT_WORDS;
}

uint32_t artery_pad_name(int32_t fd, uint8_t *out, size_t n) {
    int len = ioctl(fd, EVIOCGNAME(n), out);
    return len > 0 ? (uint32_t)strnlen((char *)out, (size_t)len) : 0;
}

// The bits of the keys that are down now.
uint32_t artery_pad_keys(int32_t fd, uint32_t out[KEY_WORDS]) { return ioctl(fd, EVIOCGKEY(KEY_WORDS * 4), out) >= 0; }

// What happened since the last call, three words each: type, code and value. Answers how many words
// they are, or -1 once the device is gone.
int32_t artery_pad_read(int32_t fd, uint32_t *out, size_t room) {
    struct input_event events[64];
    size_t n = 0;
    while (n + 3 * 64 <= room) {
        ssize_t got = read(fd, events, sizeof events);
        if (got <= 0) return got < 0 && (errno == EAGAIN || errno == EINTR) ? (int32_t)n : -1;
        for (size_t i = 0; i < (size_t)got / sizeof *events; i++, n += 3)
            memcpy(out + n, (uint32_t[]){events[i].type, events[i].code, (uint32_t)events[i].value}, 12);
    }
    return (int32_t)n;
}

// Shakes with the strengths of the heavy and the light side, from 0 to 65535. `effect` is what the
// last call for this device answered, or -1.
int32_t artery_pad_rumble(int32_t fd, int32_t effect, uint32_t heavy, uint32_t light, uint32_t milliseconds) {
    struct ff_effect e = {.type = FF_RUMBLE, .id = (int16_t)effect};
    e.u.rumble.strong_magnitude = (uint16_t)heavy;
    e.u.rumble.weak_magnitude = (uint16_t)light;
    e.replay.length = (uint16_t)(milliseconds < 65535 ? milliseconds : 65535);
    if (ioctl(fd, EVIOCSFF, &e) < 0) return -1;
    struct input_event play = {.type = EV_FF, .code = (uint16_t)e.id, .value = heavy || light};
    return write(fd, &play, sizeof play) == sizeof play ? e.id : -1;
}

// What the community knows of the device with this SDL identifier, or nothing.
uint32_t artery_pad_known(const uint8_t *guid, size_t guid_len, uint8_t *out, size_t n) {
    for (size_t i = 0; guid_len == 32 && i < sizeof PADS_KNOWN / sizeof *PADS_KNOWN; i++) {
        if (memcmp(PADS_KNOWN[i], guid, 32) != 0) continue;
        size_t len = strlen(PADS_KNOWN[i] + 33);
        if (len > n) return 0;
        memcpy(out, PADS_KNOWN[i] + 33, len);
        return (uint32_t)len;
    }
    return 0;
}
