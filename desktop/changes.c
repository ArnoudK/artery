// Tells a program which watched files changed, through inotify.
//
// A watched path is watched by its folder, so that a file may be deleted, replaced or written
// again under a new inode and still be seen. Each request is reported once until it is taken.
#define _GNU_SOURCE
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <unistd.h>

typedef struct { uint32_t request; int wd; char *name; } Watch;

static int changes_fd = -1;
static Watch *watches;
static size_t watches_len, watches_room;
static uint32_t *changed;
static size_t changed_len, changed_room, changed_at;

static void remember(uint32_t request) {
    for (size_t i = changed_at; i < changed_len; i++) if (changed[i] == request) return;
    if (changed_len == changed_room) {
        changed_room = changed_room ? changed_room * 2 : 16;
        changed = realloc(changed, changed_room * sizeof *changed);
        if (!changed) abort();
    }
    changed[changed_len++] = request;
}

int32_t artery_changes_open(void) {
    if (changes_fd < 0) changes_fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    return changes_fd;
}

uint32_t artery_changes_add(uint32_t request, const uint8_t *path, size_t len) {
    if (artery_changes_open() < 0) return 0;
    if (len == 0) return 0;
    for (size_t i = 0; i < watches_len; i++) if (watches[i].request == request) return 1;
    char *full = malloc(len + 1);
    if (!full) abort();
    memcpy(full, path, len);
    full[len] = 0;
    char *slash = strrchr(full, '/');
    const char *folder = ".";
    char *name = full;
    if (slash) {
        if (slash == full) folder = "/";
        else { *slash = 0; folder = full; }
        name = slash + 1;
    }
    int wd = inotify_add_watch(changes_fd, folder, IN_MODIFY | IN_ATTRIB | IN_CLOSE_WRITE | IN_MOVED_TO | IN_MOVED_FROM
        | IN_DELETE | IN_CREATE | IN_DELETE_SELF | IN_MOVE_SELF);
    if (wd < 0) { free(full); return 0; }
    if (watches_len == watches_room) {
        watches_room = watches_room ? watches_room * 2 : 16;
        watches = realloc(watches, watches_room * sizeof *watches);
        if (!watches) abort();
    }
    char *kept = strdup(name);
    if (!kept) abort();
    free(full);
    watches[watches_len++] = (Watch){.request = request, .wd = wd, .name = kept};
    return 1;
}

static void read_events(void) {
    static uint8_t buffer[16384];
    for (;;) {
        ssize_t got = read(changes_fd, buffer, sizeof buffer);
        if (got <= 0) {
            if (got < 0 && errno == EINTR) continue;
            break;
        }
        for (ssize_t at = 0; at < got;) {
            struct inotify_event *e = (struct inotify_event *)(buffer + at);
            at += (ssize_t)sizeof *e + (ssize_t)e->len;
            if (e->mask & IN_Q_OVERFLOW) {
                for (size_t i = 0; i < watches_len; i++) remember(watches[i].request);
                continue;
            }
            // Without a name it is the folder itself that moved or went away.
            for (size_t i = 0; i < watches_len; i++) {
                if (watches[i].wd != e->wd) continue;
                if (e->len == 0 || strcmp(watches[i].name, e->name) == 0) remember(watches[i].request);
            }
        }
    }
}

uint32_t artery_changes_take(uint32_t *out, uint32_t most) {
    if (changes_fd < 0) return 0;
    read_events();
    size_t left = changed_len - changed_at;
    size_t n = left < most ? left : most;
    if (n) memcpy(out, changed + changed_at, n * sizeof *out);
    changed_at += n;
    if (changed_at == changed_len) {
        changed_len = changed_at = 0;
    } else if (changed_at > 64) {
        memmove(changed, changed + changed_at, (changed_len - changed_at) * sizeof *changed);
        changed_len -= changed_at;
        changed_at = 0;
    }
    return (uint32_t)n;
}

void artery_changes_close(void) {
    if (changes_fd >= 0) close(changes_fd);
    changes_fd = -1;
    for (size_t i = 0; i < watches_len; i++) free(watches[i].name);
    free(watches);
    watches = NULL;
    watches_len = watches_room = 0;
    free(changed);
    changed = NULL;
    changed_len = changed_room = changed_at = 0;
}
