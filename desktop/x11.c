// Carries X11's requests, answers and events, as the bytes of its protocol, between libxcb and
// `x11.blood`, which knows what they mean.
#define _GNU_SOURCE
#include "window.h"
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/uio.h>
#include <time.h>

typedef struct { size_t count; void *ext; uint8_t opcode, isvoid; } Request;
struct setup { uint8_t status, pad; uint16_t major, minor, length; };

static struct {
    void *connection;
    void *(*connect)(const char *, int *);
    int (*has_error)(void *), (*flush)(void *), (*get_fd)(void *);
    unsigned (*send)(void *, int, struct iovec *, const Request *);
    void *(*wait_for_reply)(void *, unsigned, void **);
    void *(*poll_for_event)(void *);
    const struct setup *(*get_setup)(void *);
    uint32_t (*generate_id)(void *);
    void (*disconnect)(void *);
} x;
static uint32_t shown;
// An event that a wait has found and that is still to be taken.
static uint8_t *found;
// The cursors of the player's theme, once looked for.
static void *themes;
static void (*themes_free)(void *);
static bool themes_tried;

// Connects to the X server, if there is one, and answers which of its screens is the player's, plus 1.
uint32_t artery_x11_open(void) {
    void *l = library("libxcb.so.1");
    bool ok = l != NULL;
    x.connect = symbol(l, "xcb_connect", &ok);
    x.has_error = symbol(l, "xcb_connection_has_error", &ok);
    x.flush = symbol(l, "xcb_flush", &ok);
    x.get_fd = symbol(l, "xcb_get_file_descriptor", &ok);
    x.send = symbol(l, "xcb_send_request", &ok);
    x.wait_for_reply = symbol(l, "xcb_wait_for_reply", &ok);
    x.poll_for_event = symbol(l, "xcb_poll_for_event", &ok);
    x.get_setup = symbol(l, "xcb_get_setup", &ok);
    x.generate_id = symbol(l, "xcb_generate_id", &ok);
    x.disconnect = symbol(l, "xcb_disconnect", &ok);
    if (!ok) return 0;
    int screen = 0;
    x.connection = x.connect(NULL, &screen);
    if (!x.has_error(x.connection)) return (uint32_t)screen + 1;
    x.disconnect(x.connection);
    x.connection = NULL;
    return 0;
}

static uint32_t copy(uint8_t *out, size_t n, const void *from, size_t len) {
    if (len <= n) memcpy(out, from, len);
    return (uint32_t)len;
}

// The server's description of itself.
uint32_t artery_x11_setup(uint8_t *out, size_t n) {
    const struct setup *s = x.get_setup(x.connection);
    return copy(out, n, s, 8 + (size_t)s->length * 4);
}

uint32_t artery_x11_id(void) { return x.generate_id(x.connection); }

static unsigned send(const uint8_t *bytes, size_t n, bool answers) {
    struct iovec parts[4] = {{0}};
    parts[2] = (struct iovec){(void *)bytes, n};
    Request r = {1, NULL, bytes[0], !answers};
    return x.send(x.connection, 0, parts + 2, &r);
}

// Sends a request, whose bytes fill whole words. Its length is filled in on the way.
void artery_x11_send(const uint8_t *bytes, size_t n) { send(bytes, n, false); }

// Sends a request and waits for its answer. Gives the answer's length, 0 when the server refused,
// and nothing in `out` when it does not fit.
uint32_t artery_x11_ask(const uint8_t *bytes, size_t n, uint8_t *out, size_t room) {
    void *refused = NULL;
    uint8_t *reply = x.wait_for_reply(x.connection, send(bytes, n, true), &refused);
    free(refused);
    if (!reply) return 0;
    uint32_t words, len;
    memcpy(&words, reply + 4, 4);
    len = copy(out, room, reply, 32 + (size_t)words * 4);
    free(reply);
    return len;
}

// The next event, or 0 when there is none.
uint32_t artery_x11_event(uint8_t *out, size_t n) {
    uint8_t *e = found ? found : x.poll_for_event(x.connection);
    found = NULL;
    if (!e) return 0;
    uint32_t words = 0, len;
    if ((e[0] & 127) == 35) memcpy(&words, e + 4, 4);
    // libxcb puts a word of its own behind the first 32 bytes.
    if (words && 32 + (size_t)words * 4 <= n) memmove(e + 32, e + 36, (size_t)words * 4);
    len = copy(out, n, e, 32 + (size_t)words * 4);
    free(e);
    return len;
}

// Waits up to so many microseconds for events. Answers 0 once the connection is broken.
uint32_t artery_x11_wait(uint32_t microseconds) {
    x.flush(x.connection);
    if (!found) found = x.poll_for_event(x.connection);
    if (!found && microseconds) {
        struct pollfd fd = {x.get_fd(x.connection), POLLIN, 0};
        struct timespec most = {microseconds / 1000000, (long)(microseconds % 1000000) * 1000};
        ppoll(&fd, 1, &most, NULL);
    }
    return !x.has_error(x.connection) || window_fail("the connection to the X server broke");
}

// A cursor of the player's theme, or 0.
uint32_t artery_x11_cursor(const uint8_t *name, size_t n) {
    static uint32_t (*load)(void *, const char *);
    if (!themes_tried) {
        struct { void *data; int rem, index; } screens;
        bool ok = true;
        void *l = library("libxcb-cursor.so.0"), *l1 = library("libxcb.so.1");
        int (*new)(void *, void *, void **) = symbol(l, "xcb_cursor_context_new", &ok);
        load = symbol(l, "xcb_cursor_load_cursor", &ok);
        __typeof__(screens) (*roots)(const struct setup *) = symbol(l1, "xcb_setup_roots_iterator", &ok);
        themes_free = symbol(l, "xcb_cursor_context_free", &ok);
        themes_tried = true;
        if (ok && (screens = roots(x.get_setup(x.connection)), new(x.connection, screens.data, &themes)) < 0) themes = NULL;
    }
    char what[64];
    if (!themes || n >= sizeof what) return 0;
    memcpy(what, name, n);
    what[n] = 0;
    return load(themes, what);
}

void artery_x11_show(uint32_t window) { shown = window; }

bool x11_window(void **connection, uint32_t *window) {
    *connection = x.connection;
    *window = shown;
    return shown != 0;
}

void *x11_connection(void) { return x.connection; }

void artery_x11_close(void) {
    if (!x.connection) return;
    if (themes) themes_free(themes);
    themes = NULL;
    themes_tried = false;
    free(found);
    found = NULL;
    x.disconnect(x.connection);
    x.connection = NULL;
    shown = 0;
}
