// Carries Wayland's messages between libwayland and `wayland.blood`, which knows what they mean.
//
// Objects are numbers on Blood's side: 1 is the display, 2 the registry, and 0 none.
#define _GNU_SOURCE
#include "window.h"
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

struct wl_interface { const char *name; int version, method_count; const struct wl_message *methods; int event_count; const struct wl_message *events; };
struct wl_message { const char *name, *signature; const struct wl_interface **types; };
struct wl_array { size_t size, alloc; void *data; };
union wl_argument { int32_t i; uint32_t u; int32_t f; const char *s; void *o; uint32_t n; struct wl_array *a; int32_t h; };
typedef int (*Dispatcher)(const void *, void *, uint32_t, const struct wl_message *, union wl_argument *);

enum { MAX_INTERFACES = 48, MAX_MESSAGES = 256, MAX_ARGS = 8 };

static struct {
    void *display;
    void *(*connect)(const char *);
    void (*disconnect)(void *);
    int (*get_fd)(void *), (*flush)(void *), (*prepare_read)(void *), (*read_events)(void *), (*dispatch_pending)(void *), (*roundtrip)(void *), (*get_error)(void *);
    void (*cancel_read)(void *);
    uint32_t (*get_protocol_error)(void *, const struct wl_interface **, uint32_t *);
    void *(*marshal)(void *, uint32_t, const struct wl_interface *, uint32_t, uint32_t, union wl_argument *);
    void (*destroy)(void *);
    int (*add_dispatcher)(void *, Dispatcher, const void *, void *);
    void *(*get_user_data)(void *);
    uint32_t (*get_version)(void *);
} wl;

static struct wl_interface interfaces[MAX_INTERFACES];
static struct wl_message messages[MAX_MESSAGES];
static bool ends[MAX_MESSAGES];
static int interfaces_len, messages_len;
static char *table;
// The objects by their numbers, with their interfaces.
static struct { void *proxy; const struct wl_interface *of; } *objects;
static uint32_t objects_len;
static uint32_t shown;
static Queue events;
struct image { uint32_t width, height, hotspot_x, hotspot_y, delay; };
// The cursors of the player's theme, and the numbers of their buffers.
static void *theme;
static void (*theme_destroy)(void *);
static uint32_t theme_size;
static struct { struct image *image; uint32_t buffer; } made[32];

static const struct wl_interface *interface_named(const char *name) {
    for (int i = 0; i < interfaces_len; i++) if (!strcmp(interfaces[i].name, name)) return &interfaces[i];
    return NULL;
}

// Reads the table that `wayland_protocol.blood` describes.
static bool read_table(const char *text, size_t n) {
    static const struct wl_interface *none[MAX_ARGS], *made[MAX_MESSAGES];
    static const char *made_names[MAX_MESSAGES];
    table = strndup(text, n);
    for (char *rest = table, *line; (line = strsep(&rest, "\n"));) {
        char *name = strsep(&line, " "), *shape = strsep(&line, " ");
        if (!name[0]) continue;
        if (!shape || interfaces_len == MAX_INTERFACES || messages_len == MAX_MESSAGES) return false;
        if (name[0] != '>' && name[0] != '<') {
            interfaces[interfaces_len++] = (struct wl_interface){.name = name, .version = atoi(shape), .methods = messages + messages_len, .events = messages + messages_len};
            continue;
        }
        struct wl_interface *i = &interfaces[interfaces_len - 1];
        if (name[0] == '>') { i->method_count++; i->events++; } else i->event_count++;
        ends[messages_len] = name[1] == '!';
        made_names[messages_len] = line;
        messages[messages_len++] = (struct wl_message){name + 1 + (name[1] == '!'), shape[0] == '-' ? "" : shape, none};
    }
    // An event makes an object with its first argument, if any.
    for (int m = 0; m < messages_len; m++) {
        if (!made_names[m]) continue;
        static const struct wl_interface *types[4][MAX_ARGS];
        static int used;
        if (used == 4 || !(made[m] = interface_named(made_names[m]))) return false;
        types[used][0] = made[m];
        messages[m].types = types[used++];
    }
    return true;
}

static int on_event(const void *of, void *proxy, uint32_t opcode, const struct wl_message *message, union wl_argument *args);

static uint32_t keep(void *proxy, const struct wl_interface *of) {
    uint32_t at = 1;
    while (at < objects_len && objects[at].proxy) at++;
    if (at >= objects_len) {
        uint32_t len = objects_len ? objects_len * 2 : 64;
        objects = realloc(objects, len * sizeof *objects);
        if (!objects) abort();
        memset(objects + objects_len, 0, (len - objects_len) * sizeof *objects);
        objects_len = len;
    }
    objects[at].proxy = proxy;
    objects[at].of = of;
    if (at != 1) wl.add_dispatcher(proxy, on_event, of, (void *)(uintptr_t)at);
    return at;
}

// Puts an event down as its place in the table, its object, the count of words, and those.
static int on_event(const void *of, void *proxy, uint32_t opcode, const struct wl_message *message, union wl_argument *args) {
    (void)of;
    uint32_t at = (uint32_t)(uintptr_t)wl.get_user_data(proxy);
    queue_put(&events, (uint32_t)(message - messages));
    queue_put(&events, at);
    size_t count = events.len;
    queue_put(&events, 0);
    int i = 0;
    for (const char *c = message->signature; *c; c++) {
        if (*c == '?' || (*c >= '0' && *c <= '9')) continue;
        union wl_argument a = args[i++];
        switch (*c) {
        case 's': queue_put_bytes(&events, a.s ? a.s : "", a.s ? strlen(a.s) : 0); break;
        case 'a': queue_put_bytes(&events, a.a->data, a.a->size); break;
        case 'o': queue_put(&events, a.o ? (uint32_t)(uintptr_t)wl.get_user_data(a.o) : 0); break;
        case 'n': queue_put(&events, a.o ? keep(a.o, message->types[0]) : 0); break;
        default: queue_put(&events, a.u); break;
        }
    }
    events.words[count] = (uint32_t)(events.len - count - 1);
    (void)opcode;
    if (ends[message - messages]) {
        objects[at].proxy = NULL;
        wl.destroy(proxy);
    }
    return 0;
}

static bool load(void) {
    void *l = library("libwayland-client.so.0");
    bool ok = l != NULL;
    wl.connect = symbol(l, "wl_display_connect", &ok);
    wl.disconnect = symbol(l, "wl_display_disconnect", &ok);
    wl.get_fd = symbol(l, "wl_display_get_fd", &ok);
    wl.flush = symbol(l, "wl_display_flush", &ok);
    wl.prepare_read = symbol(l, "wl_display_prepare_read", &ok);
    wl.read_events = symbol(l, "wl_display_read_events", &ok);
    wl.cancel_read = symbol(l, "wl_display_cancel_read", &ok);
    wl.dispatch_pending = symbol(l, "wl_display_dispatch_pending", &ok);
    wl.roundtrip = symbol(l, "wl_display_roundtrip", &ok);
    wl.get_error = symbol(l, "wl_display_get_error", &ok);
    wl.get_protocol_error = symbol(l, "wl_display_get_protocol_error", &ok);
    wl.marshal = symbol(l, "wl_proxy_marshal_array_flags", &ok);
    wl.destroy = symbol(l, "wl_proxy_destroy", &ok);
    wl.add_dispatcher = symbol(l, "wl_proxy_add_dispatcher", &ok);
    wl.get_user_data = symbol(l, "wl_proxy_get_user_data", &ok);
    wl.get_version = symbol(l, "wl_proxy_get_version", &ok);
    return ok;
}

// Connects to the compositor, if there is one, and asks for its registry.
uint32_t artery_wayland_open(const uint8_t *text, size_t n) {
    if (!load() || !(wl.display = wl.connect(NULL))) return 0;
    if (!read_table((const char *)text, n)) return window_fail("the table of Wayland's messages is wrong");
    keep(wl.display, NULL);
    union wl_argument args[1] = {{0}};
    keep(wl.marshal(wl.display, 1, interface_named("wl_registry"), 1, 0, args), interface_named("wl_registry"));
    return 1;
}

// Sends `name` to an object, with a word for each argument but text and new objects. Answers the
// object it makes, of the interface `made`, or 0.
uint32_t artery_wayland_call(uint32_t object, const uint8_t *name, size_t name_len, const uint32_t *words, size_t words_len,
    const uint8_t *text, size_t text_len, const uint8_t *made, size_t made_len) {
    if (object >= objects_len || !objects[object].proxy || !objects[object].of) return window_fail("Wayland's object %u is gone", object);
    const struct wl_interface *of = objects[object].of, *makes = NULL;
    char what[64], kind[64], *said = strndup((const char *)text, text_len);
    snprintf(what, sizeof what, "%.*s", (int)name_len, (const char *)name);
    snprintf(kind, sizeof kind, "%.*s", (int)made_len, (const char *)made);
    int opcode = 0;
    while (opcode < of->method_count && strcmp(of->methods[opcode].name, what)) opcode++;
    if (opcode == of->method_count || (kind[0] && !(makes = interface_named(kind)))) {
        free(said);
        return window_fail("Wayland's %s has no %s", of->name, what);
    }
    void *proxy = objects[object].proxy;
    uint32_t version = wl.get_version(proxy);
    const char *signature = of->methods[opcode].signature;
    if (*signature >= '0' && *signature <= '9' && version < (uint32_t)(*signature - '0')) {
        free(said);
        return 0;
    }
    union wl_argument args[MAX_ARGS] = {{0}};
    size_t used = 0;
    int i = 0;
    for (const char *c = signature; *c; c++) {
        if (*c == '?' || (*c >= '0' && *c <= '9')) continue;
        if (*c == 's') args[i++].s = said;
        else if (*c == 'n') args[i++].o = NULL;
        else {
            uint32_t word = used < words_len ? words[used] : 0;
            used++;
            if (*c == 'o') args[i++].o = word < objects_len ? objects[word].proxy : NULL;
            else args[i++].u = word;
        }
    }
    bool last = ends[of->methods + opcode - messages];
    // The registry makes objects of the version asked for, everything else of its own.
    if (object == 2 && makes) version = words[1];
    void *it = wl.marshal(proxy, (uint32_t)opcode, makes, version, last ? 1 : 0, args);
    free(said);
    if (last) objects[object].proxy = NULL;
    return it && makes ? keep(it, makes) : 0;
}

uint32_t artery_wayland_events(uint32_t *out, size_t room) { return queue_take(&events, out, room); }

static uint32_t broken(void) {
    const struct wl_interface *of = NULL;
    uint32_t id = 0;
    if (wl.get_error(wl.display) == EPROTO) {
        uint32_t code = wl.get_protocol_error(wl.display, &of, &id);
        return window_fail("the compositor ended the connection: %s has error %u", of ? of->name : "an object", code);
    }
    return window_fail("the connection to the compositor broke: %s", strerror(wl.get_error(wl.display)));
}

// Waits up to so many microseconds for messages. Answers 0 once the connection is broken.
uint32_t artery_wayland_wait(uint32_t microseconds) {
    while (wl.prepare_read(wl.display) != 0) if (wl.dispatch_pending(wl.display) < 0) return broken();
    // What is here already needs no waiting for.
    if (events.len) microseconds = 0;
    bool writes = wl.flush(wl.display) < 0 && errno == EAGAIN;
    struct pollfd fd = {wl.get_fd(wl.display), (short)(POLLIN | (writes ? POLLOUT : 0)), 0};
    struct timespec most = {microseconds / 1000000, (long)(microseconds % 1000000) * 1000};
    int ready = ppoll(&fd, 1, &most, NULL);
    if (ready > 0 && fd.revents & (POLLIN | POLLHUP | POLLERR)) wl.read_events(wl.display);
    else wl.cancel_read(wl.display);
    if (wl.dispatch_pending(wl.display) < 0 || wl.get_error(wl.display)) return broken();
    return 1;
}

// Waits until the compositor has answered everything sent so far.
uint32_t artery_wayland_settle(void) { return wl.roundtrip(wl.display) >= 0 || broken(); }

// Makes a pool of shared memory that holds `bytes`.
uint32_t artery_wayland_pool(uint32_t shm, const uint8_t *bytes, size_t n) {
    int fd = memfd_create("artery", MFD_CLOEXEC);
    size_t went = 0;
    while (fd >= 0 && went < n) {
        ssize_t some = write(fd, bytes + went, n - went);
        if (some <= 0) break;
        went += (size_t)some;
    }
    uint32_t pool = 0;
    if (went == n) {
        uint32_t words[] = {(uint32_t)fd, (uint32_t)n};
        pool = artery_wayland_call(shm, (const uint8_t *)"create_pool", 11, words, 2, NULL, 0, (const uint8_t *)"wl_shm_pool", 11);
    }
    // The message holds the file by a number of its own.
    if (fd >= 0) close(fd);
    return pool ? pool : window_fail("there is no shared memory for Wayland");
}

// Hands `surface` to the graphics.
void artery_wayland_show(uint32_t surface) { shown = surface; }

bool wayland_window(void **display, void **surface) {
    if (!wl.display || !shown) return false;
    *display = wl.display;
    *surface = objects[shown].proxy;
    return true;
}

void artery_wayland_close(void) {
    if (!wl.display) return;
    // The theme's buffers are its own to end.
    for (int i = 0; i < 32; i++) if (made[i].image) objects[made[i].buffer].proxy = NULL;
    if (theme) theme_destroy(theme);
    theme = NULL;
    theme_size = 0;
    memset(made, 0, sizeof made);
    for (uint32_t i = 2; i < objects_len; i++) if (objects[i].proxy) wl.destroy(objects[i].proxy);
    wl.disconnect(wl.display);
    wl.display = NULL;
    free(objects);
    objects = NULL;
    objects_len = 0;
    shown = 0;
    free(table);
    table = NULL;
    memset(interfaces, 0, sizeof interfaces);
    interfaces_len = messages_len = 0;
    events.len = 0;
}

// Cursors of the player's theme, for compositors that do not draw them themselves.
struct cursor { unsigned count; struct image **images; char *name; };

// Finds the cursor `name` and answers its buffer, or 0. `about` gets its size and its tip.
uint32_t artery_wayland_cursor(uint32_t shm, const uint8_t *name, size_t n, uint32_t size, uint32_t about[4]) {
    static struct cursor *(*get)(void *, const char *);
    static void *(*buffer_of)(struct image *);
    if (!theme || theme_size != size) {
        bool ok = true;
        void *l = library("libwayland-cursor.so.0");
        void *(*open)(const char *, int, void *) = symbol(l, "wl_cursor_theme_load", &ok);
        get = symbol(l, "wl_cursor_theme_get_cursor", &ok);
        buffer_of = symbol(l, "wl_cursor_image_get_buffer", &ok);
        theme_destroy = symbol(l, "wl_cursor_theme_destroy", &ok);
        if (!ok || !(theme = open(getenv("XCURSOR_THEME"), (int)size, objects[shm].proxy))) return 0;
        theme_size = size;
        memset(made, 0, sizeof made);
    }
    char what[64];
    snprintf(what, sizeof what, "%.*s", (int)n, (const char *)name);
    struct cursor *c = get(theme, what);
    if (!c) return 0;
    struct image *image = c->images[0];
    memcpy(about, image, 16);
    for (int i = 0; i < 32; i++) {
        if (made[i].image == image) return made[i].buffer;
        if (made[i].image) continue;
        void *buffer = buffer_of(image);
        if (!buffer) return 0;
        made[i].image = image;
        // The library listens to its buffers itself, so this one only needs a number.
        uint32_t at = 1;
        while (at < objects_len && objects[at].proxy) at++;
        if (at == objects_len) return 0;
        objects[at].proxy = buffer;
        objects[at].of = interface_named("wl_buffer");
        return made[i].buffer = at;
    }
    return 0;
}
