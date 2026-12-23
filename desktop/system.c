// What the desktop's C files share, pipes for the clipboard, and reports of crashes.
#define _GNU_SOURCE
#include "window.h"
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

void queue_put(Queue *q, uint32_t word) {
    if (q->len == q->room) {
        size_t room = q->room ? q->room * 2 : 256;
        uint32_t *words = realloc(q->words, room * 4);
        if (!words) abort();
        q->words = words;
        q->room = room;
    }
    q->words[q->len++] = word;
}

void queue_put_bytes(Queue *q, const void *bytes, size_t n) {
    queue_put(q, (uint32_t)n);
    for (size_t at = 0; at < n; at += 4) {
        uint32_t word = 0;
        memcpy(&word, (const char *)bytes + at, n - at < 4 ? n - at : 4);
        queue_put(q, word);
    }
}

uint32_t queue_take(Queue *q, uint32_t *out, size_t room) {
    size_t n = 0;
    while (n < q->len && n + 3 + q->words[n + 2] <= room) n += 3 + q->words[n + 2];
    memcpy(out, q->words, n * 4);
    memmove(q->words, q->words + n, (q->len - n) * 4);
    q->len -= n;
    return (uint32_t)n;
}

void *library(const char *name) { return dlopen(name, RTLD_NOW | RTLD_LOCAL); }

void *symbol(void *from, const char *name, bool *ok) {
    void *it = from ? dlsym(from, name) : NULL;
    if (!it) *ok = false;
    return it;
}

static char window_error[512];

bool window_fail(const char *format, ...) {
    va_list list;
    va_start(list, format);
    if (!window_error[0]) vsnprintf(window_error, sizeof window_error, format, list);
    va_end(list);
    return false;
}

uint32_t artery_window_error(uint8_t *out, size_t n) {
    size_t len = strlen(window_error);
    if (len > n) len = n;
    memcpy(out, window_error, len);
    window_error[0] = 0;
    return (uint32_t)len;
}

WGPUSurface window_surface(WGPUInstance instance) {
    WGPUSurfaceDescriptor d = WGPU_SURFACE_DESCRIPTOR_INIT;
    WGPUSurfaceSourceWaylandSurface wayland = WGPU_SURFACE_SOURCE_WAYLAND_SURFACE_INIT;
    WGPUSurfaceSourceXCBWindow x11 = WGPU_SURFACE_SOURCE_XCB_WINDOW_INIT;
    if (wayland_window(&wayland.display, &wayland.surface)) d.nextInChain = &wayland.chain;
    else if (x11_window(&x11.connection, &x11.window)) d.nextInChain = &x11.chain;
    else return NULL;
    return wgpuInstanceCreateSurface(instance, &d);
}

// Makes a pipe whose two ends never wait. Answers the reading end, and puts the other in `end`.
int32_t artery_pipe(uint32_t *end) {
    int ends[2];
    if (pipe2(ends, O_CLOEXEC | O_NONBLOCK) != 0) return -1;
    *end = (uint32_t)ends[1];
    return ends[0];
}

// How many bytes came, 0 at the end, -1 when there are none yet and -2 when none will come.
int32_t artery_fd_read(int32_t fd, uint8_t *out, size_t n) {
    ssize_t got = read(fd, out, n);
    return got >= 0 ? (int32_t)got : errno == EAGAIN || errno == EINTR ? -1 : -2;
}

int32_t artery_fd_write(int32_t fd, const uint8_t *bytes, size_t n) {
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
    ssize_t went = write(fd, bytes, n);
    return went >= 0 ? (int32_t)went : errno == EAGAIN || errno == EINTR ? -1 : -2;
}

void artery_fd_close(int32_t fd) { close(fd); }

// A second process that outlives this one. It passes on what this one writes to its standard error,
// and when this one ends without `artery_unwatch`, keeps the last of it in a file.
static int watched = -1;
void artery_unwatch(void);

static void watch(int lines, int goodbye, const char *folder, const char *about) {
    static char kept[65536];
    size_t len = 0;
    bool more = true;
    for (int s = 1; s < 32; s++) signal(s, s == SIGPIPE || s == SIGINT || s == SIGHUP || s == SIGTERM ? SIG_IGN : SIG_DFL);
    prctl(PR_SET_NAME, "crash watch");
    while (more) {
        char part[4096];
        ssize_t n = read(lines, part, sizeof part);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) more = false;
        else {
            for (ssize_t at = 0, went; at < n && (went = write(2, part + at, (size_t)(n - at))) > 0;) at += went;
            if (len + (size_t)n > sizeof kept) {
                size_t drop = len + (size_t)n - sizeof kept;
                memmove(kept, kept + drop, len - drop);
                len -= drop;
            }
            memcpy(kept + len, part, (size_t)n);
            len += (size_t)n;
        }
    }
    char word;
    if (read(goodbye, &word, 1) == 1) return;
    char path[4096], when[32];
    time_t now = time(NULL);
    struct tm at;
    strftime(when, sizeof when, "%Y-%m-%d-%H%M%S", localtime_r(&now, &at));
    snprintf(path, sizeof path, "%s/crash-%s.txt", folder, when);
    int file = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (file < 0) return;
    dprintf(file, "%s stopped at %s.\n\n", about, when);
    if (len == 0) dprintf(file, "It said nothing.\n");
    for (size_t done = 0; done < len;) {
        ssize_t went = write(file, kept + done, len - done);
        if (went <= 0) break;
        done += (size_t)went;
    }
    close(file);
    dprintf(2, "%s stopped. The reason is kept in %s\n", about, path);
}

static void on_fault(int s) {
    dprintf(2, "killed by signal %d (%s)\n", s, strsignal(s));
    // Its own way of ending comes after this, since the handler was for one time only.
    raise(s);
}

// Set when the system asks for an end. Asked again, the program ends without closing anything.
static volatile sig_atomic_t stopping = 0;

static void on_stop(int s) {
    if (stopping) {
        artery_unwatch();
        signal(s, SIG_DFL);
        raise(s);
    }
    stopping = 1;
}

uint32_t artery_stopping(void) { return (uint32_t)stopping; }

// Watches this process from now on. Call it before there are threads. `folder` must exist.
uint32_t artery_watch(const uint8_t *folder, size_t folder_len, const uint8_t *about, size_t about_len) {
    char where[4096], name[256];
    snprintf(where, sizeof where, "%.*s", (int)folder_len, (const char *)folder);
    snprintf(name, sizeof name, "%.*s", (int)about_len, (const char *)about);
    signal(SIGPIPE, SIG_IGN);
    for (int i = 0; i < 3; i++) sigaction((int[]){SIGINT, SIGTERM, SIGHUP}[i], &(struct sigaction){.sa_handler = on_stop}, NULL);
    int lines[2], goodbye[2];
    if (pipe2(lines, O_CLOEXEC) != 0) return 0;
    if (pipe2(goodbye, O_CLOEXEC) != 0) return 0;
    pid_t child = fork();
    if (child < 0) return 0;
    if (child == 0) {
        // A grandchild, so that nobody has to wait for it.
        if (fork() != 0) _exit(0);
        close(lines[1]);
        close(goodbye[1]);
        for (int fd = 3; fd < 256; fd++) if (fd != lines[0] && fd != goodbye[0]) close(fd);
        watch(lines[0], goodbye[0], where, name);
        _exit(0);
    }
    waitpid(child, NULL, 0);
    close(lines[0]);
    close(goodbye[0]);
    dup2(lines[1], 2);
    close(lines[1]);
    watched = goodbye[1];
    struct sigaction fault = {.sa_handler = on_fault, .sa_flags = (int)SA_RESETHAND};
    for (int i = 0; i < 5; i++) sigaction((int[]){SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT}[i], &fault, NULL);
    return 1;
}

void artery_unwatch(void) {
    if (watched >= 0 && write(watched, "", 1) == 1) close(watched);
    watched = -1;
}

// Ends at once, without waiting for threads that are stuck in the network.
void artery_exit(uint32_t code) {
    artery_unwatch();
    _exit((int)code);
}
