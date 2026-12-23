// What the C files of this folder share.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <webgpu.h>

// Words that C gathers for Blood to take.
typedef struct { uint32_t *words; size_t len, room; } Queue;

void queue_put(Queue *q, uint32_t word);
// Its length in bytes, then the bytes, packed into words.
void queue_put_bytes(Queue *q, const void *bytes, size_t n);
// Moves out as many whole entries as fit, each a word, the count of words after the next, that
// count and those words.
uint32_t queue_take(Queue *q, uint32_t *out, size_t room);

// A function of a library that may be missing. `ok` turns false when it is.
void *library(const char *name);
void *symbol(void *library, const char *name, bool *ok);

// The first reason that something of the window went wrong, for `artery_window_error`.
bool window_fail(const char *format, ...) __attribute__((format(printf, 1, 2)));

// The surface of the window that `wayland.c` or `x11.c` has open, or NULL.
WGPUSurface window_surface(WGPUInstance instance);
bool wayland_window(void **display, void **surface);
bool x11_window(void **connection, uint32_t *window);
// The connection that keyboard layouts are read from, or NULL.
void *x11_connection(void);
